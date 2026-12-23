#!/usr/bin/env python3
"""--road-crest-rounding must not touch the simulation.

Drives the same scripted run (stage_probe: fixed clock, seed and controls)
with the flag off and on and compares the whole state trace, tick by tick:
every car field, RNG and clock. The flag-on log must show that the stage's
crests really were rounded, or the comparison would prove nothing.

    tests/road_crest_parity.py --probe build/macos/tests/stage_probe --data GAME
"""
import argparse
import concurrent.futures
import os
import subprocess
import sys
import tempfile
from pathlib import Path

STAGES = [(0, 0), (0, 1), (1, 0), (2, 0), (3, 0)]  # rally cursor, stage cursor (as in stage_lighting.py)


def run(probe, data, stage, options, ticks):
    with tempfile.TemporaryDirectory(prefix="opencmr2-crest-") as user:
        Path(user, "opencmr2.ini").write_text("[video]\n" + "".join(f"{k} = {v}\n" for k, v in options.items()))
        env = dict(os.environ, XDG_DATA_HOME=user, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
                   OPENCMR2_HEADLESS="1", OPENCMR2_PROBE_CURSORS=f"36:{stage[0]},37:{stage[1]}")
        trace = Path(user, "trace.jsonl")
        result = subprocess.run([probe, data, str(trace), "60", str(ticks)], env=env, capture_output=True, text=True, timeout=900)
        log = result.stdout + result.stderr
        return result.returncode, trace.read_text().splitlines() if trace.exists() else [], log


def check(probe, data, stage, ticks):
    # The probe exits 1 on any stage but Finland 1 (its own scenario check): the full trace counts.
    _, off, _ = run(probe, data, stage, {}, ticks)
    if len(off) != ticks:
        return f"{stage}: flag-off run failed ({len(off)} ticks)", False
    for options in ({"road_crest_rounding": 1}, {"road_crest_rounding": 1, "road_round": 1}):
        _, on, log = run(probe, data, stage, options, ticks)
        lines = [line for line in log.splitlines() if "roads: crests:" in line and "rounded," in line]
        if len(on) != ticks:
            return f"{stage}: {options} run failed ({len(on)} ticks)", False
        if not lines:
            return f"{stage}: {options}: crests were not rounded", False
        if on != off:
            tick = next(i for i, (a, b) in enumerate(zip(off, on)) if a != b)
            return f"{stage}: {options}: state differs from tick {tick}", False
    return f"{stage}: {ticks} ticks identical; {lines[0].split('roads: crests: ')[-1].split(' ')[0]} {lines[0].split('VISUAL-ONLY ')[-1].split(' (')[0]}", True


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--probe", required=True)
    parser.add_argument("--data", required=True)
    parser.add_argument("--ticks", type=int, default=1500)
    args = parser.parse_args()
    ok = True
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for text, good in pool.map(lambda s: check(args.probe, args.data, s, args.ticks), STAGES):
            print(("ok   " if good else "FAIL ") + text)
            ok &= good
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
