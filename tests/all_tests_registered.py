#!/usr/bin/env python3
"""Every test file must be run by something, or say here why not.

Until 24 December 2026 about thirty test files were run by nobody. Eleven of them check rendered pixels and had broken
unseen before; two Python suites were failing.
"""
import pathlib
import re
import subprocess

root = pathlib.Path(__file__).resolve().parents[1]
# File: why ctest does not run it.
ELSEWHERE = {
    'tests/fog_repro_local.cpp': 'a tool for looking at one bug report by eye; fog_beam_render checks the pixels',
    'tests/manual/test_macos_keychain_transport.py': 'needs a macOS keychain; credential-transport.yml runs it',
    'scripts/tests/test_release_credentials.py': 'credential-transport.yml runs it',
}
# Programs compiled so that they keep compiling, and run by hand: why.
ONLY_BUILT = {
    'monkey_probe': 'random input over the real game; needs game data',
    'road_rounding_probe': 'offline look at one owned stage; needs extracted models',
    'road_crest_probe': 'offline look at one owned stage; needs extracted models',
    'road_loader_probe': 'needs an owned road model',
    'road_runtime_probe': 'needs owned stage files',
    'metalfx_spatial_probe': 'macOS diagnostic behind OPENCMR2_METALFX_PROBE',
    'dust_plume_motion': 'prints a motion table to look at; dust_plume checks the maths',
}
cmake = re.sub(r'(?m)(^|\s)#.*$', '', (root / 'tests/CMakeLists.txt').read_text())   # a comment runs nothing
# foreach lists name render and wiring tests without their suffix
for words in re.findall(r'foreach\(render ([^)]*)\)', cmake):
    cmake += ''.join(f' {w}_render.cpp' for w in words.split())
for words in re.findall(r'foreach\(wiring ([^)]*)\)', cmake):
    cmake += ''.join(f' {w}_wiring.py' for w in words.split())
workflows = ''.join(p.read_text() for p in (root / '.github/workflows').glob('*.yml'))
listed = subprocess.run(['git', '-C', str(root), 'ls-files', '-co', '--exclude-standard', 'tests', 'tools', 'scripts'], capture_output=True, text=True)
if listed.returncode != 0:   # a source archive without git
    files = [p.relative_to(root).as_posix() for d in ('tests', 'tools', 'scripts') for p in (root / d).rglob('*') if p.is_file() and '.venv' not in p.parts]
else:
    files = listed.stdout.splitlines()
wrong = []
seen = 0
for name in files:
    path = pathlib.PurePosixPath(name)
    if 'fixtures' in path.parts:
        continue
    is_test = (path.parts[0] == 'tests' and path.suffix in ('.cpp', '.py')) or (path.suffix == '.py' and path.name.startswith('test_'))
    if not is_test:
        continue
    seen += 1
    names = [path.name]
    if path.suffix == '.py' and (root / name).with_suffix('.cpp').exists():
        names.append(path.stem + '.cpp')   # a hand driver that builds and runs the .cpp of the same name
    run = any(re.search(rf'(?<![\w-]){re.escape(n)}(?![\w-])', cmake) for n in names) or \
        (path.name.startswith('test_') and re.search(rf'unittest[^)]*(?<![\w-]){re.escape(path.stem)}(?![\w-])', cmake))
    if not run and name not in ELSEWHERE:
        wrong.append(f'{name}: nothing runs it; add it to tests/CMakeLists.txt or give the reason in ELSEWHERE')
    if run and name in ELSEWHERE:
        wrong.append(f'{name}: is run now; take it off ELSEWHERE')
for name, why in ELSEWHERE.items():
    if not (root / name).exists():
        wrong.append(f'{name}: in ELSEWHERE but gone')
    if '.yml runs it' in why and pathlib.PurePosixPath(name).name not in workflows:
        wrong.append(f'{name}: no workflow runs it')
# A program that is only compiled checks nothing: its target must be a test's command or argument.
commands = ' '.join(re.findall(r'(?s)add_test\((.*?)\)\n', re.sub(r'\$\{[^}]*\}|\$<TARGET_FILE:([^>]*)>', r' \1 ', cmake)))
for target, sources in re.findall(r'(?s)add_executable\((\S+)\s+([^)]*)\)', cmake):
    if '$' in target or re.search(rf'(?<![\w-]){re.escape(target)}(?![\w-])', commands):
        continue
    if target not in ONLY_BUILT:
        wrong.append(f'{target}: compiled but no test runs it; give the reason in ONLY_BUILT')
for target in ONLY_BUILT:
    if not re.search(rf'add_executable\({re.escape(target)}\s', cmake):
        wrong.append(f'{target}: in ONLY_BUILT but gone')
if seen < 200:
    wrong.append(f'only {seen} test files found: this check is looking in the wrong place')
print('\n'.join(wrong) if wrong else f'all {seen} test files are run')
raise SystemExit(bool(wrong))
