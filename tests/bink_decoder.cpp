#include "bink_fixture.h"
#include "../src/video/bink_tables.h"
#include <array>
#include <chrono>

using namespace BinkTest;

// BIKi RAW_BLOCK luma with non-identity trees (including 7-bit codes).
// Every tree remaps symbol zero to 15; the other symbols follow in order.
static unsigned Luma(unsigned x, unsigned y) { return 16 + (x * 73 + y * 103) % 220; }

static std::vector<uint8_t> RawColorVideo(unsigned width, unsigned height)
{
    Writer bits;
    bits.Write(0, 32);
    constexpr unsigned lowTree = 15;
    auto writeTree = [&](unsigned tree) {
        bits.Write(tree, 4);
        bits.Write(1, 1);
        bits.Write(0, 3);
        bits.Write(15, 4);
    };
    auto symbol = [&](unsigned tree, unsigned nibble) {
        // The code tables are LSB-first, like Writer::Write.
        const unsigned index = (nibble + 1) & 15;
        bits.Write(bink_tree_bits[tree][index], bink_tree_lens[tree][index]);
    };
    for (int source = 0; source < 9; ++source) {
        if (source == 2) {
            for (unsigned hi = 0; hi < 16; ++hi)
                writeTree(1 + (hi % 15));
            writeTree(lowTree);
        } else if (source != 6 && source != 7) {
            bits.Write(0, 4);
        }
    }
    const unsigned blocks = (width + 7) / 8;
    unsigned prevHi = 0;
    for (unsigned by = 0; by < (height + 7) / 8; ++by) {
        for (int source = 0; source < 9; ++source) {
            if (by && source != 0 && source != 2) continue;  // other bundles ended on row zero
            bits.Write(source == 0 ? blocks : source == 2 ? blocks * 64 : 0, Length(width, source));
            if (source == 0) {
                bits.Write(1, 1);
                bits.Write(9, 4);  // all RAW_BLOCK
            } else if (source == 2) {
                bits.Write(0, 1);  // each color is coded individually
                for (unsigned bx = 0; bx < blocks; ++bx) {
                    for (unsigned y = 0; y < 8; ++y) {
                        for (unsigned x = 0; x < 8; ++x) {
                            const unsigned color = Luma(bx * 8 + x, by * 8 + y);
                            const unsigned hi = color >> 4;
                            symbol(1 + (prevHi % 15), hi);
                            symbol(lowTree, color & 15);
                            prevHi = hi;
                        }
                    }
                }
            }
        }
    }
    bits.Align();
    Plane(bits, (width + 1) / 2, (height + 1) / 2, 6, 128);
    Plane(bits, (width + 1) / 2, (height + 1) / 2, 6, 128);
    return bits.data;
}

static void TestRawColors()
{
    constexpr unsigned w = 33, h = 25;
    auto payload = RawColorVideo(w, h);
    auto data = Container(w, h, {payload});
    Bink::Decoder decoder;
    Bink::Frame frame;
    Check(Open(decoder, data), "open remapped color fixture");
    const bool decoded = decoder.Decode(frame);
    Check(decoded, decoder.Error().c_str());
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const auto color = (298 * (Luma(x, y) - 16) + 128) >> 8;
            const auto i = (y * w + x) * 4;
            Check(frame.bgrx[i] == color && frame.bgrx[i + 1] == color &&
                  frame.bgrx[i + 2] == color && frame.bgrx[i + 3] == 255, "remapped RAW pixel");
        }
    // Preserve a structurally valid container, but cut the luma codewords.
    payload.resize(payload.size() / 2);
    auto shortPacket = Container(w, h, {payload});
    Check(Open(decoder, shortPacket) && !decoder.Decode(frame) && frame.bgrx.empty(), "truncated color bundle");
}

static void BenchmarkRawColors(double budgetMs)
{
    constexpr unsigned w = 640, h = 360, frames = 12;
    auto data = Container(w, h, std::vector<std::vector<uint8_t>>(frames, RawColorVideo(w, h)));
    Bink::Decoder decoder;
    Bink::Frame frame;
    std::array<double, 7> timings;
    unsigned sum = 0;
    for (double &ms : timings) {
        Check(Open(decoder, data), "open benchmark movie");
        const auto start = std::chrono::steady_clock::now();
        for (unsigned n = 0; n < frames; ++n) {
            Check(decoder.Decode(frame), "decode benchmark frame");
            sum += frame.bgrx[n * 104 + 72];
        }
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / frames;
    }
    std::sort(timings.begin(), timings.end());
    std::printf("RAW-color BIKi %ux%u: %.3f ms/frame (sample sum %u)\n", w, h, timings[3], sum);
    Check(budgetMs <= 0 || timings[3] < budgetMs, "local RAW-color decode budget exceeded");
}

// Exercise the largest transform size (4,096 complex samples in either
// mode) at the usual 44.1 kHz stereo movie rate.
static void TestLargeAudio(bool dct, double budgetMs, bool benchmark)
{
    constexpr unsigned rate = 44100, frames = 160;
    auto audio = Audio(dct, rate), video = Video(8, 8, 6, 16);
    std::vector<uint8_t> packet(4);
    Put32(packet, 0, audio.size());
    packet.insert(packet.end(), audio.begin(), audio.end());
    packet.insert(packet.end(), video.begin(), video.end());
    auto data = Container(8, 8, std::vector<std::vector<uint8_t>>(benchmark ? frames : 2, packet),
                          0x2000 | (dct ? 0x1000 : 0), rate);
    Bink::Decoder decoder;
    Bink::Frame frame;
    Check(Open(decoder, data, 7), "open large-transform movie");
    Check(decoder.GetInfo().sampleRate == rate && decoder.GetInfo().channels == 2, "large audio format");
    for (unsigned n = 0; n < 2; ++n) {
        const bool decoded = decoder.Decode(frame);
        Check(decoded, decoder.Error().c_str());
        Check(frame.audio.size() == 3840, "large audio output size");
        auto sampleAt = [&](unsigned index, unsigned channel) {
            constexpr double pi = 3.14159265358979323846;
            if (!dct) return float((index % 2 ? 0 : 2.0) / std::sqrt(4096.0) / 32768);
            const double sign = channel ? -1 : 1;
            return float(2 * (1 + sign * std::cos(pi * (index + 0.5) / 2048)) / std::sqrt(2048.0) / 32768);
        };
        for (unsigned i = 0; i < frame.audio.size(); ++i) {
            const unsigned index = dct ? i / 2 : i, channel = dct ? i % 2 : 0;
            const unsigned length = dct ? 2048 : 4096, overlap = length / 16;
            float expected = sampleAt(index, channel);
            if (n && index < overlap) {
                const unsigned weight = dct ? i : index;
                expected = (sampleAt(length - overlap + index, channel) * (256 - weight) + expected * weight) / 256;
            }
            Check(std::abs(expected - frame.audio[i]) < 1e-9f, "large audio transform or overlap");
        }
    }
    if (!benchmark) return;
    std::array<double, 7> timings;
    float sampleSum = 0;
    for (double &ms : timings) {
        Check(Open(decoder, data, 7), "reopen audio benchmark movie");
        const auto start = std::chrono::steady_clock::now();
        for (unsigned n = 0; n < frames; ++n) {
            Check(decoder.Decode(frame), "decode audio benchmark frame");
            sampleSum += frame.audio[2 * n + (n & 1)];
        }
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / frames;
    }
    std::sort(timings.begin(), timings.end());
    std::printf("%s BIKi stereo %u Hz: %.4f ms/frame (sample sum %.9g)\n", dct ? "DCT" : "RDFT", rate, timings[3], sampleSum);
    if (dct) Check(budgetMs <= 0 || timings[3] < budgetMs, "local BIKi DCT decode budget exceeded");
}

// V and U each vary independently on an 8x8 block grid. Both clipped
// and unclipped pixels occur, and the last odd row/column uses real chroma.
static unsigned BlockColor(unsigned plane, unsigned bx, unsigned by)
{
    return (bx * (53 + 17 * plane) + by * (61 - 13 * plane) + 37 + 71 * plane) & 255;
}

static void BlockColorPlane(Writer &bits, unsigned w, unsigned h, unsigned plane)
{
    const bool chroma = plane != 0;
    const unsigned width = chroma ? (w + 1) / 2 : w, height = chroma ? (h + 1) / 2 : h;
    const unsigned codeWidth = std::max(w >> chroma, 8u), blocks = (width + 7) / 8;
    for (int i = 0; i < 23; ++i) bits.Write(0, 4);  // identity trees, including 16 color trees
    for (unsigned by = 0; by < (height + 7) / 8; ++by) {
        for (int source = 0; source < 9; ++source) {
            if (by && source != 0 && source != 2) continue;
            const unsigned len = Length(source == 2 || source == 3 || source == 8 ? width : codeWidth, source);
            bits.Write(source == 0 || source == 2 ? blocks : 0, len);
            if (source == 0) {
                bits.Write(1, 1);
                bits.Write(6, 4);  // FILL_BLOCK
            } else if (source == 2) {
                bits.Write(0, 1);
                for (unsigned bx = 0; bx < blocks; ++bx) {
                    const auto color = BlockColor(plane, bx, by);
                    bits.Write(color >> 4, 4);
                    bits.Write(color & 15, 4);
                }
            }
        }
    }
    bits.Align();
}

static std::vector<uint8_t> BlockColorVideo(unsigned w, unsigned h)
{
    Writer bits;
    bits.Write(0, 32);
    for (unsigned plane = 0; plane < 3; ++plane) BlockColorPlane(bits, w, h, plane);  // Y, V, U
    return bits.data;
}

static void TestChroma(bool benchmark, double limitMs)
{
    Bink::Decoder decoder;
    Bink::Frame frame;
    for (auto shape : {std::array<unsigned, 2>{1, 1}, {1, 33}, {33, 1}, {16, 34}, {17, 32}, {65, 67}}) {
        const unsigned w = shape[0], h = shape[1];
        auto data = Container(w, h, {BlockColorVideo(w, h)});
        Check(Open(decoder, data), "open non-neutral chroma fixture");
        const bool decoded = decoder.Decode(frame);
        Check(decoded, decoder.Error().c_str());
        Check(frame.bgrx.size() == w * h * 4, "chroma crop size");
        for (unsigned y = 0; y < h; ++y) {
            for (unsigned x = 0; x < w; ++x) {
                const int luma = std::max(int(BlockColor(0, x / 8, y / 8)) - 16, 0);
                const int u = int(BlockColor(2, x / 16, y / 16)) - 128;
                const int v = int(BlockColor(1, x / 16, y / 16)) - 128;
                auto clip = [](int value) { return uint8_t(std::clamp(value >> 8, 0, 255)); };
                const auto i = (y * w + x) * 4;
                Check(frame.bgrx[i] == clip(298 * luma + 516 * u + 128) &&
                      frame.bgrx[i + 1] == clip(298 * luma - 100 * u - 208 * v + 128) &&
                      frame.bgrx[i + 2] == clip(298 * luma + 409 * v + 128) &&
                      frame.bgrx[i + 3] == 255, "non-neutral chroma, clipping and odd edge");
            }
        }
    }
    if (!benchmark) return;
    constexpr unsigned w = 640, h = 360, frames = 120;
    auto movie = Container(w, h, std::vector<std::vector<uint8_t>>(frames, BlockColorVideo(w, h)));
    std::array<double, 7> timings;
    unsigned sum = 0;
    for (double &ms : timings) {
        Check(Open(decoder, movie), "open chroma benchmark movie");
        const auto start = std::chrono::steady_clock::now();
        for (unsigned n = 0; n < frames; ++n) {
            Check(decoder.Decode(frame), "decode chroma benchmark frame");
            sum += frame.bgrx[(8219 * n) % frame.bgrx.size()];
        }
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / frames;
    }
    std::sort(timings.begin(), timings.end());
    std::printf("FILL-block BIKi %ux%u: %.4f ms/frame (sample sum %u)\n", w, h, timings[3], sum);
    Check(limitMs <= 0 || timings[3] < limitMs, "local BIKi chroma budget exceeded");
}


// A block whose AC coefficients are all zero transforms to one value in every
// pixel. Emit INTRA blocks that carry only a DC coefficient, and a fill-block
// frame of the same size as the reference for a block that needs no transform.
static std::vector<uint8_t> IntraDcVideo(unsigned width, unsigned height, unsigned dc)
{
    Writer bits;
    bits.Write(0, 32);
    for (int source = 0; source < 9; ++source) {
        if (source == 2)
            for (int i = 0; i < 16; ++i) bits.Write(0, 4);
        if (source != 6 && source != 7) bits.Write(0, 4);
    }
    const unsigned blocks = (width + 7) / 8;
    for (unsigned by = 0; by < (height + 7) / 8; ++by) {
        for (int source = 0; source < 9; ++source) {
            if (by && source != 0 && source != 6) continue;  // other bundles ended on row zero
            if (source == 0 || source == 6) {
                bits.Write(blocks, Length(width, source));
                if (source == 0) {
                    bits.Write(1, 1);
                    bits.Write(5, 4);  // all INTRA_BLOCK
                } else {
                    bits.Write(dc, 11);
                    for (unsigned i = 1; i < blocks; i += 8) bits.Write(0, 4);  // repeat the value
                }
            } else {
                bits.Write(0, Length(width, source));
            }
        }
        for (unsigned bx = 0; bx < blocks; ++bx)
            bits.Write(0, 8);  // no coefficient passes, quantizer 0
    }
    bits.Align();
    Plane(bits, (width + 1) / 2, (height + 1) / 2, 6, 128);
    Plane(bits, (width + 1) / 2, (height + 1) / 2, 6, 128);
    return bits.data;
}

static std::vector<uint8_t> FillVideo(unsigned width, unsigned height, uint8_t color)
{
    Writer bits;
    bits.Write(0, 32);
    for (int source = 0; source < 9; ++source) {
        if (source == 2)
            for (int i = 0; i < 16; ++i) bits.Write(0, 4);
        if (source != 6 && source != 7) bits.Write(0, 4);
    }
    const unsigned blocks = (width + 7) / 8;
    for (unsigned by = 0; by < (height + 7) / 8; ++by) {
        for (int source = 0; source < 9; ++source) {
            if (by && source != 0 && source != 2) continue;
            bits.Write(source == 0 || source == 2 ? blocks : 0, Length(width, source));
            if (source == 0) {
                bits.Write(1, 1);
                bits.Write(6, 4);  // all FILL_BLOCK
            } else if (source == 2) {
                bits.Write(1, 1);
                bits.Write(color >> 4, 4);
                bits.Write(color & 15, 4);
            }
        }
    }
    bits.Align();
    Plane(bits, (width + 1) / 2, (height + 1) / 2, 6, 128);
    Plane(bits, (width + 1) / 2, (height + 1) / 2, 6, 128);
    return bits.data;
}

static void TestDcBlocks(bool benchmark, double unusedRatio)
{
    constexpr unsigned w = 33, h = 25, dc = 1100;
    const int transformed = int((uint32_t(dc) * uint32_t(bink_intra_quant[0][0])) >> 11);
    const auto luma = uint8_t((transformed + 0x7F) >> 8);
    const auto expected = uint8_t((298 * std::max(int(luma) - 16, 0) + 128) >> 8);
    auto data = Container(w, h, {IntraDcVideo(w, h, dc)});
    Bink::Decoder decoder;
    Bink::Frame frame;
    Check(Open(decoder, data), "open DC-only block fixture");
    const unsigned idctBefore = Bink::IdctBlockCount();
    const bool decoded = decoder.Decode(frame);
    Check(decoded, decoder.Error().c_str());
    Check(Bink::IdctBlockCount() == idctBefore, "DC-only blocks ran the inverse transform");
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const auto i = (y * w + x) * 4;
            Check(frame.bgrx[i] == expected && frame.bgrx[i + 1] == expected &&
                  frame.bgrx[i + 2] == expected && frame.bgrx[i + 3] == 255, "DC-only block pixel");
        }
    if (!benchmark) return;
    constexpr unsigned bw = 640, bh = 360, frames = 60;
    auto dcMovie = Container(bw, bh, std::vector<std::vector<uint8_t>>(frames, IntraDcVideo(bw, bh, dc)));
    auto fillMovie = Container(bw, bh, std::vector<std::vector<uint8_t>>(frames, FillVideo(bw, bh, luma)));
    std::array<double, 7> dcMs, fillMs;
    unsigned sum = 0;
    for (size_t pass = 0; pass < dcMs.size(); ++pass) {
        for (int which = 0; which < 2; ++which) {
            Bink::Decoder d;
            Bink::Frame f;
            auto &movie = which == 0 ? dcMovie : fillMovie;
            Check(Open(d, movie), "open block benchmark movie");
            const auto start = std::chrono::steady_clock::now();
            for (unsigned n = 0; n < frames; ++n) {
                Check(d.Decode(f), "decode block benchmark frame");
                sum += f.bgrx[(8219 * n) % f.bgrx.size()];
            }
            (which == 0 ? dcMs : fillMs)[pass] =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / frames;
        }
    }
    std::sort(dcMs.begin(), dcMs.end());
    std::sort(fillMs.begin(), fillMs.end());
    const double ratio = dcMs[3] / fillMs[3];
    std::printf("BIKi %ux%u: DC-only %.4f ms/frame, fill %.4f ms/frame, ratio %.2f (sample sum %u)\n", bw, bh,
                dcMs[3], fillMs[3], ratio, sum);
    (void)unusedRatio;
}

int main(int argc, char **argv) {
    TestRawColors();
    const bool dcBenchmark = argc > 1 && std::strcmp(argv[1], "--dc") == 0;
    TestDcBlocks(dcBenchmark, dcBenchmark && argc > 2 ? std::atof(argv[2]) : 1.5);
    const bool chromaBenchmark = argc > 1 && std::strcmp(argv[1], "--chroma") == 0;
    TestChroma(chromaBenchmark, chromaBenchmark && argc > 2 ? std::atof(argv[2]) : 0.0);
    const bool audioBenchmark = argc > 1 && std::strcmp(argv[1], "--audio") == 0;
    for (bool dct : {false, true})
        TestLargeAudio(dct, audioBenchmark && argc > 2 ? std::atof(argv[2]) : 0.0, audioBenchmark);
    Bink::Decoder decoder;
    Bink::Frame frame;
    auto data = Container(9, 9, {Video(9, 9, 6, 81), Video(9, 9, 0, 0), Video(9, 9, 2, 0)});
    Check(Open(decoder, data), "cannot open synthetic movie");
    Check(decoder.GetInfo().fpsNumerator == 30000 && decoder.GetInfo().fpsDenominator == 1001, "fractional fps");
    std::vector<uint8_t> previous;
    for (int i = 0; i < 3; ++i) {
        Check(decoder.Decode(frame), decoder.Error().c_str());
        Check(frame.bgrx.size() == 9 * 9 * 4, "cropping padded planes");
        for (size_t pixel = 0; pixel < 81; ++pixel) {
            Check(frame.bgrx[pixel * 4] == 76 && frame.bgrx[pixel * 4 + 1] == 76 &&
                  frame.bgrx[pixel * 4 + 2] == 76 && frame.bgrx[pixel * 4 + 3] == 255, "fill/skip/motion pixels");
        }
        if (i) Check(previous == frame.bgrx, "delta frame reference");
        previous = frame.bgrx;
    }
    Check(!decoder.Decode(frame), "must stop after final frame");
    for (bool dct : {false, true}) {
        auto audio = Audio(dct), video = Video(8, 8, 6, 16);
        std::vector<uint8_t> packet(4); Put32(packet, 0, audio.size());
        packet.insert(packet.end(), audio.begin(), audio.end()); packet.insert(packet.end(), video.begin(), video.end());
        auto sound = Container(8, 8, {packet, packet}, 0x2000 | (dct ? 0x1000 : 0));
        Check(Open(decoder, sound, 7), "open audio track by ID");
        Check(decoder.GetInfo().sampleRate == 8000 && decoder.GetInfo().channels == 2, "audio format");
        for (int i = 0; i < 2; ++i) {
            Check(decoder.Decode(frame), decoder.Error().c_str());
            Check(frame.audio.size() == 960, "stereo audio sample count");
            auto sampleAt = [&](unsigned index, unsigned channel) {
                constexpr double pi = 3.14159265358979323846;
                if (!dct) return float((index % 2 ? 0 : 2.0) / std::sqrt(1024.0) / 32768);
                double sign = channel ? -1 : 1;
                return float(2 * (1 + sign * std::cos(pi * (index + 0.5) / 512)) / std::sqrt(512.0) / 32768);
            };
            for (unsigned sample = 0; sample < frame.audio.size(); ++sample) {
                unsigned index = dct ? sample / 2 : sample, channel = dct ? sample % 2 : 0;
                float expected = sampleAt(index, channel);
                unsigned overlap = dct ? 32 : 64;
                if (i && index < overlap) {
                    unsigned weight = dct ? index * 2 + channel : index;
                    float previous = sampleAt((dct ? 512 : 1024) - overlap + index, channel);
                    expected = (previous * (64 - weight) + expected * weight) / 64;
                }
                Check(std::abs(frame.audio[sample] - expected) < 1e-9, "audio transform/interleave/overlap");
            }
        }
        Check(Open(decoder, sound, 123) && decoder.Decode(frame) && frame.audio.size() == 960, "track fallback");
        Check(Open(decoder, sound, -1) && decoder.Decode(frame) && frame.audio.empty(), "silent track");
        auto broken = sound; Put32(broken, 64, 0xffffffff); // first packet audio length
        Check(Open(decoder, broken) && !decoder.Decode(frame), "audio length bounds");
    }
    // Every truncation must fail to open or decode, never read outside the input.
    for (size_t size = 0; size < data.size(); ++size) {
        auto truncated = std::vector<uint8_t>(data.begin(), data.begin() + size);
        Check(!Open(decoder, truncated), "truncated movie accepted");
    }
    for (auto field : {4, 8, 12, 20, 24, 28, 32, 40, 44}) {
        auto corrupt = data; Put32(corrupt, field, 0xffffffff);
        Check(!Open(decoder, corrupt), "invalid header/index accepted");
    }
    auto invalidType = Container(8, 8, {Video(8, 8, 15, 0)});
    Check(Open(decoder, invalidType) && !decoder.Decode(frame), "invalid block type accepted");
    Check(frame.audio.empty() && frame.bgrx.empty(), "partial frame exposed after corruption");
    Check(!decoder.Decode(frame), "corrupt decoder resumed");
    // Deterministic mutations cover trees, bundles, bit exhaustion and coefficient lists.
    uint32_t random = 0x51f15e;
    for (unsigned i = 0; i < 2000; ++i) {
        auto mutated = data;
        random = random * 1664525 + 1013904223;
        size_t offset = 56 + random % (mutated.size() - 56);
        random = random * 1664525 + 1013904223;
        mutated[offset] ^= 1u << (random & 7);
        if (Open(decoder, mutated)) while (decoder.Decode(frame)) {}
    }
    if (argc > 1 && !audioBenchmark && !chromaBenchmark && !dcBenchmark) BenchmarkRawColors(std::atof(argv[1]));
    std::puts("Bink container, video, audio, truncation and corruption tests passed");
}
