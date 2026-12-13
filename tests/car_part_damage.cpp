// Replay part-damage reset (game/CarParts.h, CarPartDamage_ClearAccumulated):
// entering a replay session must clear the appearance flags AND the derived
// damage values together. StageTiming_FlagCarPartBreaks only ever sets flags
// and re-derives them from damageValues[i+26] over the thresholds, so clearing
// flags alone re-arms end-of-race damage (a broken windshield) on the first
// replayed step. Setup/performance scales are not accumulation and must
// survive the reset.
#include "port/types.h"
#include "CarParts.h"
#include <cstdint>
#include <cstdio>
#include <random>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d %s\n",__LINE__,#x);return 1;}}while(0)
static int fixedReplayCase() {
    CarPartSet s = {};
    // Race-end accumulation: values past any threshold, flags set, biases,
    // dent grid and glass burst counters used.
    for (int i = 0; i < 34; i++) { s.damageValues[i] = 0x12000 + i; s.damageBiases[i] = 0x100 + i; }
    for (int i = 0; i < 8; i++) { s.partBroken[i] = 1; s.partDamaged[i] = 1; }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) s.damageGrid[i][j] = 7;
    s.glassCooldown = 9;
    s.glassDebrisEmitted = 3;
    // Setup/performance damage is not accumulation: it must survive.
    s.damageScales[0] = 0x4ccc;
    s.engineTorqueScale = 0x5555;
    s.frontBrakeScale = 0x6666;
    s.rearBrakeScale = 0x7777;
    s.wheelDamageDrag[0] = 8;
    s.bodyDamageDrag = 9;
    s.steeringWobble = 10;
    CarPartDamage_ClearAccumulated(&s);
    for (int i = 0; i < 34; i++) CHECK(s.damageValues[i] == 0 && s.damageBiases[i] == 0);
    for (int i = 0; i < 8; i++) CHECK(s.partBroken[i] == 0 && s.partDamaged[i] == 0);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) CHECK(s.damageGrid[i][j] == 0);
    CHECK(s.glassCooldown == 0 && s.glassDebrisEmitted == 0);
    // Flags cannot re-arm: the accrual gate damageValues[i+26] > threshold
    // (thresholds are positive) now fails for every part.
    for (int i = 0; i < 8; i++) CHECK(!(s.damageValues[i + 26] > 0));
    CHECK(s.damageScales[0] == 0x4ccc);
    CHECK(s.engineTorqueScale == 0x5555 && s.frontBrakeScale == 0x6666 && s.rearBrakeScale == 0x7777);
    CHECK(s.wheelDamageDrag[0] == 8 && s.bodyDamageDrag == 9 && s.steeringWobble == 10);
    return 0;
}

// PR #392: any end-of-race damage must be forgotten when replaying, but
// resetting appearance must not change how the car drives. Keep the original
// windshield case above as a fixed regression.
static int generatedReplayCases(std::uint32_t seed) {
    std::mt19937 rng(seed);
    // Use the engine output directly so sampling is identical across standard libraries.
    auto sample = [&rng](int bound) { return static_cast<int>(rng() % bound); };
    for (int trial = 0; trial < 128; ++trial) {
        CarPartSet endOfRace{};
        for (int& value : endOfRace.damageValues) value = sample(0x20000);
        for (int& bias : endOfRace.damageBiases) bias = sample(0x20000) - 0x10000;
        for (int& flag : endOfRace.partDamaged) flag = sample(2);
        for (int& flag : endOfRace.partBroken) flag = sample(2);
        for (auto& row : endOfRace.damageGrid)
            for (int& cell : row) cell = sample(0x10000);
        endOfRace.glassCooldown = static_cast<BYTE>(sample(256));
        endOfRace.glassDebrisEmitted = sample(2);
        // Include partially damaged performance settings across *all* slots.
        for (int& scale : endOfRace.damageScales) scale = sample(0x10001);
        for (int& drag : endOfRace.wheelDamageDrag) drag = sample(0x10000);
        endOfRace.engineTorqueScale = sample(0x10001);
        endOfRace.frontBrakeScale = sample(0x10001);
        endOfRace.rearBrakeScale = sample(0x10001);
        endOfRace.bodyDamageDrag = sample(0x10000);
        endOfRace.steeringWobble = sample(0x10000);

        auto replay = endOfRace;
        // A second reset, before any replay step, must be harmless.
        for (int resets = 1; resets <= 2; ++resets) {
            CarPartDamage_ClearAccumulated(&replay);
            auto valid = [&]() {
                for (int value : replay.damageValues) CHECK(value == 0);
                for (int bias : replay.damageBiases) CHECK(bias == 0);
                for (int flag : replay.partDamaged) CHECK(flag == 0);
                for (int flag : replay.partBroken) CHECK(flag == 0);
                for (const auto& row : replay.damageGrid)
                    for (int cell : row) CHECK(cell == 0);
                CHECK(replay.glassCooldown == 0 && replay.glassDebrisEmitted == 0);
                for (int i = 0; i < 34; ++i) CHECK(replay.damageScales[i] == endOfRace.damageScales[i]);
                for (int i = 0; i < 4; ++i) CHECK(replay.wheelDamageDrag[i] == endOfRace.wheelDamageDrag[i]);
                CHECK(replay.engineTorqueScale == endOfRace.engineTorqueScale);
                CHECK(replay.frontBrakeScale == endOfRace.frontBrakeScale);
                CHECK(replay.rearBrakeScale == endOfRace.rearBrakeScale);
                CHECK(replay.bodyDamageDrag == endOfRace.bodyDamageDrag);
                CHECK(replay.steeringWobble == endOfRace.steeringWobble);
                return 0;
            };
            if (valid()) {
                std::fprintf(stderr, "seed=%u trial=%d resets=%d\n", static_cast<unsigned>(seed), trial, resets);
                return 1;
            }
        }
    }
    return 0;
}

int main() {
    if (fixedReplayCase()) return 1;
    for (const std::uint32_t seed : {392u, 20151105u, 0xf1a25d91u, 0xc0ffeeu})
        if (generatedReplayCases(seed)) return 1;
    std::puts("car part damage replay reset: fixed case + 512 generated cases passed");
    return 0;
}
