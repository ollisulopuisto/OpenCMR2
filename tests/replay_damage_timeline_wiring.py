#!/usr/bin/env python3
"""Wiring of the replay damage timeline (game/ReplayDamageTimeline.h): sampled
in live races at the step where controls are recorded, closed when recording
stops, armed only at replay-viewing boundaries and applied per replayed step."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
so = (root / 'game/StageObjects.cpp').read_text()
st = (root / 'game/StageTiming.cpp').read_text()
race = (root / 'game/Race.cpp').read_text()

def body(src, signature):
    return src.split(signature + '\n{')[1].split('\n}\n')[0]

fn = body(so, 'void Replay_AdvanceLiveRecordingStreams(void)')
assert fn.index('simulationStepsRemaining <= 0u') < fn.index('ReplayDamage_RecordStep(p);') < fn.index('Replay_CanExtendControlPacketRun'), \
    'sample once per simulated step, before the step controls are encoded'
fn = body(so, 'int Replay_StopRecording(BYTE *pBuffer)')
assert fn.index('p->laneCount++;') < fn.index('ReplayDamage_FinishRecording(p);'), 'fingerprint the stream after its last lane is closed'
fn = body(so, 'int Replay_InitCarStreamState(ReplayStream *p, int unused, BYTE car)')
assert 'ReplayDamage_BeginRecording(p);' in fn, 'a live recording starts the timeline over and disarms playback'
fn = body(so, 'int Replay_SelectAndInitializeLane(ReplayStream *p, short lane, short start, BYTE car)')
assert fn.index('ReplayDamage_OnLaneInit(p, lane, start);') < fn.index('Replay_InitObjectListCarState('), \
    'the lane hook runs before the lane restores the car state (whose damage checks it gates)'
assert 'ReplayDamage_ArmForViewing' not in fn, 'the generic lane init must not arm: ghosts use it in live races'
fn = body(so, 'void Replay_PlayStreamFrame(ReplayStream *pState)')
assert fn.count('ReplayDamage_PlayStep(p);') == 2, 'every simulated playback step (lane steps and lane changes) applies its sample'
assert fn.index('if (p->frame < 0)\n            return;') < fn.index('ReplayDamage_PlayStep(p);'), 'no sample before the first played step'

fn = body(race, 'void Race_StartPlayerAndOpponentReplays(int player)')
assert fn.index('StageTiming_ResetPartDamageForReplay();') < fn.index('ReplayDamage_ArmForViewing();') < fn.index('Replay_SelectAndInitializeLane('), \
    'arm at the replay-viewing entry, after the reset and before the first lane init'
assert race.count('ReplayDamage_ArmForViewing();') == 2, 'only the two replay-viewing entries arm (found %d)' % race.count('ReplayDamage_ArmForViewing();')

fn = body(st, 'void StageTiming_FlagCarPartBreaks(Car *pCar, int param_2)')
assert 'unsigned char allowBroken = 0xff;' in fn and 'unsigned char allowDamaged = 0xff;' in fn, 'live races: no restriction'
assert fn.index('ReplayDamage_FlagAllowance(pCar, &allowBroken, &allowDamaged);') < fn.index('pRecord->partBroken[i] = 1;')
assert fn.index('(allowBroken & (1u << i)) == 0') < fn.index('pRecord->partBroken[i] = 1;')
assert fn.index('(allowDamaged & (1u << i)) == 0') < fn.rindex('pRecord->partDamaged[i] = 1;')
fn = body(st, 'void StageTiming_ApplyReplayDamageSample(Car *pCar, const ReplayDamageSample *pSample, int effects)')
assert 'StageObject_RebuildDamagePartValues(pCar);' in fn, 'a corrected grid re-derives values the way collisions do'
assert 'StageObject_SetModelSubmeshVisibility' in fn and 'Car_QueueWindowBreak' in fn
tl = (root / 'game/ReplayDamageTimeline.cpp').read_text()
assert 'fstream' not in tl and 'fopen' not in tl and 'WriteFileToDisk' not in tl, 'the timeline stays in memory; the replay file format is unchanged'
print('ok replay damage timeline wiring')
