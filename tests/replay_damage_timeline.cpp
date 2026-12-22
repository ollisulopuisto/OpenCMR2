// Replay damage timeline (game/ReplayDamageTimeline.h): a recorded race keeps
// its per-step damage samples as a change list, and a replay whose re-run
// strays from the race is put back on the race's damage step by step.
#include "port/types.h"
#include "CarParts.h"
#include "ReplayDamageTimeline.h"
#include <cstdio>
#include <cstring>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d %s\n",__LINE__,#x);return 1;}}while(0)

static ReplayDamageSample Sample(int dent, uint8_t broken = 0, uint8_t damaged = 0)
{
    ReplayDamageSample s = {};
    s.grid[3] = dent;
    s.broken = broken;
    s.damaged = damaged;
    return s;
}

// The sample reads the part set's grid and flags as bit masks.
static int sampleReadsPartSet()
{
    CarPartSet set = {};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) set.damageGrid[i][j] = 10 * i + j;
    set.partBroken[0] = 1; set.partDamaged[0] = 1;
    set.partDamaged[5] = 1;
    ReplayDamageSample s = ReplayDamage_Sample(set);
    for (int k = 0; k < 9; k++) CHECK(s.grid[k] == 10 * (k / 3) + k % 3);
    CHECK(s.broken == 0x01 && s.damaged == 0x21);
    return 0;
}

// Only changes are stored; At() answers any step with the state in force.
static int recordsChangesOnly()
{
    ReplayDamageTimeline t;
    CHECK(t.At(0) == NULL);
    t.Begin();
    for (uint32_t step = 0; step < 100; step++) {
        int dent = step < 40 ? 0 : step < 70 ? 500 : 900;
        t.Record(Sample(dent, step >= 70 ? 1 : 0, step >= 70 ? 1 : 0));
    }
    CHECK(t.At(0) == NULL);             // not finished yet: never applied
    t.Finish(1234);
    CHECK(t.complete && t.steps == 100 && t.events.size() == 3);
    CHECK(t.events[0].step == 0 && t.events[1].step == 40 && t.events[2].step == 70);
    CHECK(t.At(0)->grid[3] == 0 && t.At(39)->grid[3] == 0);
    CHECK(t.At(40)->grid[3] == 500 && t.At(69)->grid[3] == 500 && t.At(69)->broken == 0);
    CHECK(t.At(70)->grid[3] == 900 && t.At(70)->broken == 1);
    CHECK(t.At(100000)->grid[3] == 900);   // past the end: the final state
    CHECK(t.Matches(1234) && !t.Matches(1235));
    // Recording again starts over, and is not usable until it stops.
    t.Begin();
    CHECK(!t.complete && t.At(0) == NULL && !t.Matches(1234));
    t.Drop();
    CHECK(t.events.empty() && !t.complete);
    return 0;
}

// A recording too long to trust, or with no steps, is never applied.
static int overflowFallsBack()
{
    ReplayDamageTimeline t;
    t.Begin();
    for (uint32_t i = 0; i <= ReplayDamageTimeline::kMaxEvents; i++) t.Record(Sample((int)i + 1));
    t.Finish(7);
    CHECK(t.overflow && !t.complete && !t.Matches(7) && t.At(0) == NULL);
    ReplayDamageTimeline empty;
    empty.Begin();
    empty.Finish(7);
    CHECK(!empty.complete && !empty.Matches(7));
    return 0;
}

// The fingerprint follows the recorded controls: another recording in the
// same buffer (a reload from a file, a re-record) no longer matches.
static int fingerprintFollowsControls()
{
    const int perLane = 8;
    std::vector<unsigned char> frames(perLane * 2 * 4, 0);
    short lanes[2] = {5, 3};
    for (size_t i = 0; i < frames.size(); i++) frames[i] = (unsigned char)(i * 7);
    uint32_t a = ReplayDamage_Fingerprint(frames.data(), lanes, 2, perLane);
    CHECK(a == ReplayDamage_Fingerprint(frames.data(), lanes, 2, perLane));
    frames[4 * 1 + 2] ^= 1;                                   // a used packet
    CHECK(ReplayDamage_Fingerprint(frames.data(), lanes, 2, perLane) != a);
    frames[4 * 1 + 2] ^= 1;
    frames[4 * 7] ^= 1;                                       // past lane 0's used packets
    CHECK(ReplayDamage_Fingerprint(frames.data(), lanes, 2, perLane) == a);
    lanes[1] = 4;
    CHECK(ReplayDamage_Fingerprint(frames.data(), lanes, 2, perLane) != a);
    lanes[1] = 3;
    CHECK(ReplayDamage_Fingerprint(frames.data(), lanes, 1, perLane) != a);
    CHECK(ReplayDamage_Fingerprint(NULL, lanes, 2, perLane) != a);
    return 0;
}

// Every have/want combination of one slot maps to exactly the transition the
// replay must make, and slots never mix.
static int flagPlan()
{
    for (int hb = 0; hb < 2; hb++) for (int hd = 0; hd < 2; hd++)
    for (int wb = 0; wb < 2; wb++) for (int wd = 0; wd < 2; wd++) {
        if (wb && !wd) continue;   // broken always comes with damaged
        if (hb && !hd) continue;
        const int slot = (hb * 8 + hd * 4 + wb * 2 + wd) % 8;
        const uint8_t bit = (uint8_t)(1u << slot);
        ReplayDamageFlagPlan p = ReplayDamage_PlanFlags(hb ? bit : 0, hd ? bit : 0, wb ? bit : 0, wd ? bit : 0);
        const int count = !!(p.breakSlots & bit) + !!(p.damageSlots & bit) + !!(p.crackSlots & bit) + !!(p.clearSlots & bit);
        CHECK(((p.breakSlots | p.damageSlots | p.crackSlots | p.clearSlots) & ~bit) == 0);
        if (hb == wb && hd == wd) { CHECK(count == 0); continue; }
        CHECK(count == 1);
        if (wb) CHECK(p.breakSlots & bit);
        else if (wd && hb) CHECK(p.crackSlots & bit);
        else if (wd) CHECK(p.damageSlots & bit);
        else CHECK(p.clearSlots & bit);
    }
    // The stale end state of the race on the first replayed step: all clear.
    ReplayDamageFlagPlan p = ReplayDamage_PlanFlags(0x81, 0x83, 0, 0);
    CHECK(p.clearSlots == 0x83 && p.breakSlots == 0 && p.damageSlots == 0);
    return 0;
}

// A small stand-in for the part table, accrued by "collisions" and driven back
// by the timeline the way StageTiming_ApplyReplayDamageSample drives it.
struct Table { int grid[9]; uint8_t broken, damaged; };
static void Accrue(Table &t, int dent)
{
    t.grid[3] += dent;
    if (t.grid[3] > 0x3333) { t.broken |= 1; t.damaged |= 1; }
    else if (t.grid[3] > 0x1999) t.damaged |= 1;
}
static void Apply(Table &t, const ReplayDamageSample &s)
{
    std::memcpy(t.grid, s.grid, sizeof(t.grid));
    ReplayDamageFlagPlan p = ReplayDamage_PlanFlags(t.broken, t.damaged, s.broken, s.damaged);
    t.broken = (uint8_t)((t.broken | p.breakSlots) & ~(p.crackSlots | p.clearSlots));
    t.damaged = (uint8_t)((t.damaged | p.breakSlots | p.damageSlots | p.crackSlots) & ~p.clearSlots);
}
static ReplayDamageSample Of(const Table &t)
{
    ReplayDamageSample s;
    std::memcpy(s.grid, t.grid, sizeof(s.grid));
    s.broken = t.broken; s.damaged = t.damaged;
    return s;
}

// The divergence: the race hits twice (cracking the windshield), the re-run
// misses the second hit and gets a harder third one that would break it.
// Re-accrual shows the wrong glass; the timeline shows the race's, at the
// race's steps, starting from a stale end-of-race table.
static int divergenceIsCorrected()
{
    const int steps = 60;
    std::vector<int> raceHits(steps, 0), rerunHits(steps, 0);
    raceHits[10] = 0x1000; raceHits[30] = 0x1200;
    rerunHits[10] = 0x1000; rerunHits[45] = 0x4000;

    ReplayDamageTimeline timeline;
    std::vector<ReplayDamageSample> race;
    Table live = {};
    timeline.Begin();
    for (int step = 0; step < steps; step++) {
        timeline.Record(Of(live));          // before the step runs
        race.push_back(Of(live));
        Accrue(live, raceHits[step]);
    }
    timeline.Finish(99);
    CHECK(live.damaged == 1 && live.broken == 0);

    // Re-accrual alone: diverges (red without the timeline).
    Table rerun = {};
    bool diverged = false;
    for (int step = 0; step < steps; step++) {
        diverged |= !(Of(rerun) == race[step]);
        Accrue(rerun, rerunHits[step]);
    }
    CHECK(diverged && rerun.broken == 1);

    // Timeline playback from a stale end state: equal at every step.
    CHECK(timeline.Matches(99));
    Table replay = {};
    replay.grid[3] = 0x9999; replay.broken = 0x81; replay.damaged = 0x81;
    for (int step = 0; step < steps; step++) {
        Apply(replay, *timeline.At((uint32_t)step));
        CHECK(Of(replay) == race[step]);
        Accrue(replay, rerunHits[step]);
    }
    return 0;
}

int main()
{
    if (sampleReadsPartSet() || recordsChangesOnly() || overflowFallsBack() ||
        fingerprintFollowsControls() || flagPlan() || divergenceIsCorrected())
        return 1;
    std::puts("replay damage timeline ok");
    return 0;
}
