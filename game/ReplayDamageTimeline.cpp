// OpenCMR2: replay damage timeline glue (see ReplayDamageTimeline.h). Live
// races only sample the part table here; the samples are applied back only to
// a type 0 stream armed at a replay-viewing boundary.
#include "Car.h"
#include "CarParts.h"
#include "ReplayStream.h"
#include "ReplayDamageTimeline.h"

void StageTiming_ApplyReplayDamageSample(Car *pCar, const ReplayDamageSample *pSample, int effects);

namespace {

struct TimelineSlot {
    const ReplayStream *stream = nullptr;
    ReplayDamageTimeline timeline;
    bool armed = false;
    uint32_t playStep = 0;      // step the stream plays next (== steps played)
};

// One per replay buffer (Replay_AllocateStreamBuffer keeps at most eight).
TimelineSlot g_timelineSlots[16];

TimelineSlot *FindSlot(const ReplayStream *p)
{
    for (TimelineSlot &slot : g_timelineSlots)
        if (slot.stream == p)
            return &slot;
    return nullptr;
}

TimelineSlot *SlotFor(const ReplayStream *p)
{
    TimelineSlot *slot = FindSlot(p);
    if (slot != nullptr)
        return slot;
    for (TimelineSlot &free : g_timelineSlots) {
        if (free.stream == nullptr || (!free.timeline.recording && !free.timeline.complete)) {
            free = TimelineSlot();
            free.stream = p;
            return &free;
        }
    }
    return nullptr;
}

uint32_t StreamFingerprint(const ReplayStream *p)
{
    return ReplayDamage_Fingerprint(p->pFrames, p->pLaneSamples, p->laneCount, p->samplesPerLane);
}

}  // namespace

// A type 0 stream starts recording (Replay_InitCarStreamState): a live race is
// starting, so nothing stays armed, and this stream's timeline starts over.
void ReplayDamage_BeginRecording(ReplayStream *p)
{
    for (TimelineSlot &slot : g_timelineSlots)
        slot.armed = false;
    if (p == NULL || p->type != 0)
        return;
    TimelineSlot *slot = SlotFor(p);
    if (slot != nullptr)
        slot->timeline.Begin();
}

// Once per simulated step of a recording stream's car, before the step runs
// (Replay_AdvanceLiveRecordingStreams). Reads the part table only.
void ReplayDamage_RecordStep(ReplayStream *p)
{
    TimelineSlot *slot = FindSlot(p);
    if (slot == nullptr || !slot->timeline.recording || g_carPartSets == NULL)
        return;
    Car *pCar = Car_Get(p->car);
    if (pCar == NULL)
        return;
    slot->timeline.Record(ReplayDamage_Sample(g_carPartSets[pCar->index]));
}

// Replay_StopRecording closed the stream: fingerprint its controls.
void ReplayDamage_FinishRecording(ReplayStream *p)
{
    TimelineSlot *slot = FindSlot(p);
    if (slot != nullptr && slot->timeline.recording)
        slot->timeline.Finish(StreamFingerprint(p));
}

// Replay viewing starts: arm every stream whose buffer still holds the
// recording its timeline was taken from. Anything else re-accrues as before.
void ReplayDamage_ArmForViewing(void)
{
    for (TimelineSlot &slot : g_timelineSlots) {
        slot.armed = false;
        if (slot.stream == nullptr || slot.stream->type != 0 || slot.stream->recording != 0)
            continue;
        if (slot.timeline.Matches(StreamFingerprint(slot.stream))) {
            slot.armed = true;
            slot.playStep = 0;
        }
    }
}

// Replay_SelectAndInitializeLane, before the lane's car state is restored.
// Playback from the start replays the timeline from step 0; any other entry
// (a ghost restart at an offset) does not use it.
void ReplayDamage_OnLaneInit(ReplayStream *p, short lane, short start)
{
    TimelineSlot *slot = FindSlot(p);
    if (slot == nullptr || !slot->armed)
        return;
    if (lane == 0 && start == 0)
        slot->playStep = 0;
    else
        slot->armed = false;
}

// Once per simulated step of a playing stream's car, before the step runs
// (Replay_PlayStreamFrame): the part table takes the sample the race had at
// the start of the same step.
void ReplayDamage_PlayStep(ReplayStream *p)
{
    TimelineSlot *slot = FindSlot(p);
    if (slot == nullptr || !slot->armed || p->playing == 0)
        return;
    const ReplayDamageSample *pSample = slot->timeline.At(slot->playStep);
    Car *pCar = Car_Get(p->car);
    if (pSample != NULL && pCar != NULL)
        StageTiming_ApplyReplayDamageSample(pCar, pSample, slot->playStep != 0);
    slot->playStep++;
}

// StageTiming_FlagCarPartBreaks asks which flags the step being simulated
// may set: those the race had after it (the sample at the next step). The
// re-run then breaks glass at the recorded moment with its own shards and
// sound, and never breaks what the race did not. Returns 0 when the car is not
// driven by a timeline (live races, unarmed replays): no restriction.
int ReplayDamage_FlagAllowance(Car *pCar, unsigned char *pBroken, unsigned char *pDamaged)
{
    for (TimelineSlot &slot : g_timelineSlots) {
        if (!slot.armed || slot.stream == nullptr || slot.stream->playing == 0)
            continue;
        if (Car_Get(slot.stream->car) != pCar)
            continue;
        const ReplayDamageSample *pSample = slot.timeline.At(slot.playStep);
        if (pSample == NULL)
            return 0;
        *pBroken = pSample->broken;
        *pDamaged = pSample->damaged;
        return 1;
    }
    return 0;
}
