#ifndef OPENCMR2_REPLAY_DAMAGE_TIMELINE_H
#define OPENCMR2_REPLAY_DAMAGE_TIMELINE_H
// OpenCMR2: damage timeline of a recorded race, port-owned and in memory only.
//
// A type 0 replay stores the car's start state and its controls; viewing it
// re-runs the physics and lets the collisions re-accrue the part damage. If
// that re-run ever strays from the race (a lane boundary, a replay buffer
// restarted mid-session, anything the start snapshot does not hold), the
// replay shows different dents and glass than the race did, at different
// moments. While a race is recorded the car's accrued damage (the 3x3 dent
// grid and the eight broken/damaged glass/body flags) is sampled once per
// simulation step, at the same point where the step's controls are recorded,
// and kept as a change list. Viewing the replay sets the part table back to
// the recorded sample of the same step, so the damage the replay shows is the
// damage the race had, step for step, whatever the re-run does.
//
// Live races only read the part table here. The timeline never goes to disk
// and the replay file format is unchanged: a replay loaded from a file, or a
// buffer whose recorded controls no longer match the timeline's fingerprint,
// keeps re-accruing its damage as before.
//
// Pure so tests/replay_damage_timeline.cpp pins it without a loaded car.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

struct ReplayDamageSample {
    int grid[9];            // CarPartSet::damageGrid, row major
    uint8_t broken;         // bit i: CarPartSet::partBroken[i] != 0
    uint8_t damaged;        // bit i: CarPartSet::partDamaged[i] != 0
    bool operator==(const ReplayDamageSample &o) const {
        return broken == o.broken && damaged == o.damaged && std::memcmp(grid, o.grid, sizeof(grid)) == 0;
    }
    bool operator!=(const ReplayDamageSample &o) const { return !(*this == o); }
};

// Reads the sample out of any part set with CarPartSet's damage members.
template<class PartSet>
inline ReplayDamageSample ReplayDamage_Sample(const PartSet &set)
{
    ReplayDamageSample s;
    std::memcpy(s.grid, set.damageGrid, sizeof(s.grid));
    s.broken = 0;
    s.damaged = 0;
    for (int i = 0; i < 8; i++) {
        if (set.partBroken[i] != 0) s.broken |= (uint8_t)(1u << i);
        if (set.partDamaged[i] != 0) s.damaged |= (uint8_t)(1u << i);
    }
    return s;
}

// FNV-1a over the controls a type 0 stream holds once it has stopped: the
// lane count, each lane's packet count and its used packets. Identifies the
// recording the timeline belongs to, so a buffer reloaded from a file or
// recorded over is never paired with a stale timeline.
inline uint32_t ReplayDamage_Fingerprint(const unsigned char *frames, const short *laneSamples,
                                         int laneCount, int samplesPerLane)
{
    uint32_t h = 2166136261u;
    auto mix = [&h](const void *p, size_t n) {
        const unsigned char *b = (const unsigned char *)p;
        for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    };
    mix(&laneCount, sizeof(laneCount));
    if (frames == NULL || laneSamples == NULL || laneCount < 0 || samplesPerLane <= 0)
        return h;
    for (int lane = 0; lane < laneCount; lane++) {
        int used = laneSamples[lane];
        mix(&used, sizeof(used));
        if (used > samplesPerLane) used = samplesPerLane;
        if (used > 0) mix(frames + (size_t)lane * samplesPerLane * 4, (size_t)used * 4);
    }
    return h;
}

struct ReplayDamageTimeline {
    struct Event { uint32_t step; ReplayDamageSample sample; };
    // One race worth of changes is a few hundred events; past this the
    // recording is not trusted and the replay falls back to re-accrual.
    static const size_t kMaxEvents = 1u << 16;

    std::vector<Event> events;
    uint32_t steps = 0;         // steps recorded
    uint32_t fingerprint = 0;   // of the stream when recording stopped
    bool recording = false;
    bool complete = false;      // recording stopped with a valid change list
    bool overflow = false;

    void Begin() {
        events.clear();
        steps = 0;
        fingerprint = 0;
        recording = true;
        complete = false;
        overflow = false;
    }
    // One call per simulated step of the recorded car, before the step runs:
    // the sample is the damage the previous steps left.
    void Record(const ReplayDamageSample &s) {
        if (!recording) return;
        if (events.empty() || events.back().sample != s) {
            if (events.size() >= kMaxEvents) overflow = true;
            else events.push_back(Event{steps, s});
        }
        steps++;
    }
    void Finish(uint32_t streamFingerprint) {
        if (!recording) return;
        recording = false;
        fingerprint = streamFingerprint;
        complete = !overflow && !events.empty();
    }
    void Drop() { events.clear(); steps = 0; recording = false; complete = false; overflow = false; }
    bool Matches(uint32_t streamFingerprint) const { return complete && fingerprint == streamFingerprint; }
    // The sample in force at the start of `step`: the latest change at or
    // before it (past the recorded end, the final state).
    const ReplayDamageSample *At(uint32_t step) const {
        if (!complete || events.empty()) return NULL;
        size_t lo = 0, hi = events.size();
        while (lo < hi) {
            size_t mid = (lo + hi) / 2;
            if (events[mid].step <= step) lo = mid + 1;
            else hi = mid;
        }
        return lo == 0 ? &events[0].sample : &events[lo - 1].sample;
    }
};

// Per-slot transition the replay must make to show `want` on a part table
// that currently shows `have` (bit i of each mask = slot i).
struct ReplayDamageFlagPlan {
    uint8_t breakSlots;     // intact/damaged -> broken
    uint8_t damageSlots;    // intact -> damaged only
    uint8_t crackSlots;     // broken -> damaged only (never seen live; shown as cracked)
    uint8_t clearSlots;     // damaged/broken -> intact (stale state at the replay start)
};
inline ReplayDamageFlagPlan ReplayDamage_PlanFlags(uint8_t haveBroken, uint8_t haveDamaged,
                                                   uint8_t wantBroken, uint8_t wantDamaged)
{
    ReplayDamageFlagPlan plan = {0, 0, 0, 0};
    for (int i = 0; i < 8; i++) {
        const uint8_t bit = (uint8_t)(1u << i);
        const bool hb = (haveBroken & bit) != 0, hd = (haveDamaged & bit) != 0;
        const bool wb = (wantBroken & bit) != 0, wd = (wantDamaged & bit) != 0;
        if (wb) {
            if (!hb || !hd) plan.breakSlots |= bit;
        } else if (wd) {
            if (hb) plan.crackSlots |= bit;
            else if (!hd) plan.damageSlots |= bit;
        } else if (hb || hd) {
            plan.clearSlots |= bit;
        }
    }
    return plan;
}

#endif
