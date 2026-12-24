#!/usr/bin/env python3
"""--road-crest-rounding must not touch the simulation.

Drives the same scripted run (stage_probe: fixed clock, seed and controls)
with the flag off and on and compares the whole state trace, tick by tick:
every field of every car (opponents too), their damage, RNG and clock. The flag-on log must show that the stage's
crests really were rounded, or the comparison would prove nothing.

    tests/road_crest_parity.py --probe build/macos/tests/stage_probe --data GAME
"""
import argparse
import concurrent.futures
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

def rally(rally_cursor, stage_cursor):
    return {"OPENCMR2_PROBE_CURSORS": f"36:{rally_cursor},37:{stage_cursor}"}


def arcade(track):  # six cars on the track at once: contacts and damage
    return {"OPENCMR2_PROBE_CURSORS": f"0:2,88:1,29:1,37:{track}", "OPENCMR2_PROBE_UNLOCK_TRACKS": "1"}


def special(country):  # two cars, the second replays its recorded run
    return {"OPENCMR2_PROBE_CURSORS": f"88:2,29:1,36:{country},37:10", "OPENCMR2_PROBE_UNLOCK_TRACKS": "1",
            "OPENCMR2_PROBE_RACE_CLOCK": "100000"}


# name: (cars, settings); cursors as in stage_lighting.py and runtime_scenarios.py
STAGES = {
    "finland 1": (1, rally(0, 0)), "finland 2": (1, rally(0, 1)), "greece 1": (1, rally(1, 0)),
    "france 1": (1, rally(2, 0)), "sweden 1": (1, rally(3, 0)),
    "arcade italy": (6, arcade(0)), "arcade greece": (6, arcade(2)), "arcade kenya": (6, arcade(6)),
    "super special greece": (2, special(1)), "super special sweden": (2, special(3)),
}


def run(probe, data, settings, options, ticks):
    with tempfile.TemporaryDirectory(prefix="opencmr2-crest-") as user:
        Path(user, "opencmr2.ini").write_text("[video]\n" + "".join(f"{k} = {v}\n" for k, v in options.items()))
        env = dict(os.environ, XDG_DATA_HOME=user, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
                   OPENCMR2_HEADLESS="1", **settings)
        trace = Path(user, "trace.jsonl")
        result = subprocess.run([probe, data, str(trace), "60", str(ticks)], env=env, capture_output=True, text=True, timeout=900)
        log = result.stdout + result.stderr
        return result.returncode, trace.read_text().splitlines() if trace.exists() else [], log


def check(probe, data, stage, ticks):
    cars, settings = STAGES[stage]
    # The probe exits 1 on any stage but Finland 1 (its own scenario check): the full trace counts.
    _, off, _ = run(probe, data, settings, {"road_crest_rounding": 0, "bank_rounding": 0}, ticks)
    if len(off) != ticks:
        return f"{stage}: flag-off run failed ({len(off)} ticks)", False
    last = json.loads(off[-1])["cars"]
    if len(last) != cars or not all(abs(car["speed"]) > 0 or car["position"] != start["position"]
                                    for car, start in zip(last, json.loads(off[0])["cars"])):
        return f"{stage}: expected {cars} cars driving, got {len(last)}", False
    for options in ({"road_crest_rounding": 1, "bank_rounding": 0}, {"road_crest_rounding": 1, "road_round": 1, "bank_rounding": 1}):
        _, on, log = run(probe, data, settings, options, ticks)
        lines = [line for line in log.splitlines() if "roads: crests:" in line and "rounded," in line]
        if len(on) != ticks:
            return f"{stage}: {options} run failed ({len(on)} ticks)", False
        if not lines:
            return f"{stage}: {options}: crests were not rounded", False
        if on != off:
            tick = next(i for i, (a, b) in enumerate(zip(off, on)) if a != b)
            return f"{stage}: {options}: state differs from tick {tick}", False
    return f"{stage}: {cars} car(s), {ticks} ticks identical; {lines[0].split('roads: crests: ')[-1].split(' ')[0]} {lines[0].split('VISUAL-ONLY ')[-1].split(' (')[0]}", True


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
