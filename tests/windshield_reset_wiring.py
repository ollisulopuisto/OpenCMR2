from pathlib import Path
# The reset on a restart and at the start of a replay is run by race_fresh_start.cpp. Only here: the third place, and
# the function that must not reset.
root = Path(__file__).resolve().parents[1]
s = (root / 'game/Race.cpp').read_text()
fn = s.split('StageTiming_ResetClockAndPreviousTime();\n    Windshield_ResetAll();')
assert len(fn) == 2, 'Race.cpp must reset the windshield at the session start'
# Ghost playback starts its lane during a live session: a damage reset there would repair the player's car.
so = (root / 'game/StageObjects.cpp').read_text()
fn = so.split('int Replay_SelectAndInitializeLane(ReplayStream *p, short lane, short start, BYTE car)\n{')[1].split('\n}\n')[0]
assert 'StageTiming_ResetPartDamageForReplay' not in fn, 'generic lane init must stay live-safe (ghost playback passes it)'
print('ok windshield reset wiring')
