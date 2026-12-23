# port/msvcrt.h is force-included (-include, src/CMakeLists.txt) into the game
# and defines rand -> Crt_Rand. libstdc++ (Linux GCC) has std::rand() calls in
# <bits/stl_algo.h> (random_shuffle), which <algorithm>, <regex>, <random>,
# <numeric>, <functional> (C++17 searchers) and others pull in; with the macro
# active they read std::Crt_Rand and the build breaks. macOS libc++ does not
# care, so this lint is the only local guard. It flags game/RoadRounding.h
# before #442 and game/CabinHull.h before 12d5f5c, the two Linux build breaks
# that reached main.
#
# Rule: in every game/ or src/ file a force-included translation unit reaches
# through "quoted" includes, each <header> below must sit where the rand macro
# is off, i.e. after `#undef rand` (normally `#pragma push_macro("rand")` +
# `#undef rand`, closed by `#pragma pop_macro("rand")`; see SceneryMip.h).
# Each file is checked on its own with the macro on at its top: a header
# can be included first by any unit. Usage: rand_macro_std_headers_lint.py [root]
import re
import sys
from pathlib import Path

root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]

# libstdc++ headers that reach <bits/stl_algo.h> (std::rand) in C++17.
RAND_HEADERS = {'algorithm', 'regex', 'random', 'numeric', 'functional', 'valarray',
                'execution', 'future', 'bits/stl_algo.h'}
RAND_PREFIXES = ('parallel/', 'pstl/')

# path -> reason. Keep empty unless a file truly cannot carry the guard.
ALLOW = {}


def strip_comments(text):
    # Keep line numbers: blank out comments but leave their newlines.
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def force_included_roots():
    """The game/ and src/ sources of every target compiled with -include msvcrt.h."""
    src_cm = (root / 'src/CMakeLists.txt').read_text()
    game_opts = src_cm[src_cm.index('target_compile_options(cmr2_game'):]
    game_opts = game_opts[:game_opts.index(')\n')]
    assert 'port/msvcrt.h' in game_opts, 'cmr2_game no longer force-includes msvcrt.h: revisit this lint'
    assert 'file(GLOB GAME_SOURCES CONFIGURE_DEPENDS ${GAME_DIR}/*.cpp)' in src_cm
    roots = set((root / 'game').glob('*.cpp'))
    # Other targets with the force-include (tests building game sources).
    for cm in [root / 'src/CMakeLists.txt', root / 'tests/CMakeLists.txt']:
        text = cm.read_text()
        for m in re.finditer(r'target_compile_options\((\w+)[^)]*?port/msvcrt\.h', text, re.S):
            target = m.group(1)
            exe = re.search(r'add_(?:executable|library)\(' + target + r'\b([^)]*)\)', text)
            if not exe:
                continue
            for src in exe.group(1).split():
                src = src.replace('${PROJECT_SOURCE_DIR}', str(root)).replace('${GAME_DIR}', str(root / 'game'))
                p = Path(src)
                if p.is_absolute() and p.suffix in ('.c', '.cpp') and p.exists():
                    if p.is_relative_to(root / 'game') or p.is_relative_to(root / 'src'):
                        roots.add(p)
    return roots


SEARCH = [root / 'game', root / 'src', root / 'src/port/compat']
quoted = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)


def resolve(name, includer):
    for d in [includer.parent] + SEARCH:
        p = (d / name)
        if p.is_file():
            return p.resolve()
    return None


def in_scope(p):
    rel = p.relative_to(root).as_posix()
    return (rel.startswith('game/') or rel.startswith('src/')) and '/third_party/' not in '/' + rel


def closure(roots):
    seen, todo = set(), [p.resolve() for p in roots]
    while todo:
        f = todo.pop()
        if f in seen or not in_scope(f):
            continue
        seen.add(f)
        for name in quoted.findall(strip_comments(f.read_text(errors='ignore'))):
            p = resolve(name, f)
            if p is not None:
                todo.append(p)
    return seen


directive = re.compile(r'^\s*#\s*(?:'
                       r'(?P<push>pragma\s+push_macro\s*\(\s*"rand"\s*\))|'
                       r'(?P<pop>pragma\s+pop_macro\s*\(\s*"rand"\s*\))|'
                       r'(?P<undef>undef\s+rand\b)|'
                       r'(?P<define>define\s+rand\b)|'
                       r'include\s*<(?P<sys>[^>]+)>)')


def violations(f):
    active, stack, out = True, [], []
    for n, line in enumerate(strip_comments(f.read_text(errors='ignore')).split('\n'), 1):
        m = directive.match(line)
        if not m:
            continue
        if m.group('push'):
            stack.append(active)
        elif m.group('pop'):
            if stack:
                active = stack.pop()
        elif m.group('undef'):
            active = False
        elif m.group('define'):
            active = True
        else:
            h = m.group('sys').strip()
            if active and (h in RAND_HEADERS or h.startswith(RAND_PREFIXES)):
                out.append(f'{f.relative_to(root).as_posix()}:{n}: <{h}> with the rand macro active')
    return out


files = closure(force_included_roots())
assert any(p.name == 'Game.cpp' for p in files), 'scan found no game sources'
bad = []
for f in sorted(files):
    rel = f.relative_to(root).as_posix()
    v = violations(f)
    if rel in ALLOW:
        assert v, f'{rel} is allowlisted but clean: drop it from ALLOW'
        continue
    bad += v
assert not bad, ('std headers that use std::rand included while port/msvcrt.h\'s rand macro is active '
                 '(breaks Linux GCC/libstdc++). Wrap them in #pragma push_macro("rand") / #undef rand / '
                 '#pragma pop_macro("rand") as in game/SceneryMip.h:\n' + '\n'.join(bad))
print(f'rand macro guard: {len(files)} force-included game/src files checked')
