// Exercise the real per-buffer mixer without opening an audio device.
#include "../src/audio/audio_sdl.cpp"
#include <array>
#include <chrono>
#include <cstdio>

extern "C" void Sys_Log(const char *, ...) {}

static bool CheckMix(int bits, int channels, DWORD frequency, bool loop, double start)
{
    const Sint16 words[] = {-32768, 32767, 19783, -27612, -79, 91, 23812, -20131};
    const BYTE octets[] = {0, 255, 213, 131, 122, 6, 0, 128};
    const auto data = bits == 16 ? reinterpret_cast<const BYTE *>(words) : octets;
    constexpr DWORD total = 4;
    AudioData pcm{const_cast<BYTE *>(data), total * channels * DWORD(bits / 8), frequency, bits, channels, 1};
    AudioBuffer buffer{&pcm, true, loop, start, frequency, 0.63f};
    std::array<float, 34> actual, expected;
    actual.fill(-0.125f);
    expected = actual;
    const double step = double(frequency) / s_outputRate;
    double pos = start;
    bool playing = true;
    // Straightforward reference; keeps the same arithmetic order as the original mixer.
    for (size_t i = 0; i < expected.size() / 2; ++i) {
        if (pos >= total) {
            if (!loop) {
                pos = 0;
                playing = false;
                break;
            }
            pos = fmod(pos, total);
        }
        const auto a = DWORD(pos);
        const auto b = a + 1 < total ? a + 1 : loop ? 0 : a;
        const float t = float(pos - a);
        for (int ch = 0; ch < 2; ++ch) {
            const int offset = channels == 2 ? ch : 0;
            const auto pcmSample = [&](DWORD frame) {
                const auto ix = frame * channels + offset;
                return bits == 16 ? words[ix] / 32768.0f : (octets[ix] - 128) / 128.0f;
            };
            expected[i * 2 + ch] += (pcmSample(a) * (1.0f - t) + pcmSample(b) * t) * buffer.gain;
        }
        pos += step;
    }
    // Split the request at a callback boundary.
    MixBuffer(&buffer, actual.data(), 3);
    if (buffer.playing)
        MixBuffer(&buffer, actual.data() + 6, int(actual.size() / 2) - 3);
    if (memcmp(actual.data(), expected.data(), sizeof(actual)) == 0 && pos == buffer.position && playing == buffer.playing)
        return true;
    fprintf(stderr, "PCM mismatch: %d-bit, %d channels, %u Hz, loop=%d, start=%.3f\n",
            bits, channels, unsigned(frequency), int(loop), start);
    return false;
}

// Optional local timing: pass a mono cutoff in ns per buffer-frame.
// CTest does not impose a timing target on other machines.
static bool Benchmark(double maxNs)
{
    constexpr int frames = 512, passes = 12000;
    // Use one format-agnostic entry point, as the callback does.
    void (*volatile mix)(AudioBuffer *, float *, int) = MixBuffer;
    std::array<Sint16, 2048> words;
    for (int i = 0; i < int(words.size()); ++i)
        words[i] = Sint16((i * 1873) % 65536 - 32768);
    std::array<BYTE, 2048> octets;
    for (int i = 0; i < int(octets.size()); ++i)
        octets[i] = BYTE(i * 113);
    bool withinBudget = true;
    for (int channels : {1, 2}) {
        for (int bits : {8, 16}) {
            auto *bytes = bits == 16 ? reinterpret_cast<BYTE *>(words.data()) : octets.data();
            AudioData pcm{bytes, DWORD(octets.size() * (bits / 8)), 33709, bits, channels, 1};
            std::array<double, 7> timing;
            float sum = 0;
            for (double &ns : timing) {
                AudioBuffer buffer{&pcm, true, true, 0.375, pcm.sampleRate, 0.42f};
                std::array<float, frames * 2> out;
                const auto begin = std::chrono::steady_clock::now();
                for (int i = 0; i < passes; ++i) {
                    out.fill(0);
                    mix(&buffer, out.data(), frames);
                    sum += out[(unsigned(i) * 13) % out.size()];
                }
                ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - begin).count() / (passes * frames);
            }
            std::sort(timing.begin(), timing.end());
            printf("%d-bit %d-channel: %.3f ns/buffer-frame (sum %.9g)\n", bits, channels, timing[3], sum);
            if (channels == 1 && maxNs > 0 && timing[3] > maxNs)
                withinBudget = false;
        }
    }
    return withinBudget;
}

int main(int argc, char **argv)
{
    for (int bits : {8, 16})
        for (int channels : {1, 2})
            for (DWORD frequency : {0u, 22050u, 33709u, 44100u, 269000u})
                for (bool loop : {false, true})
                    for (double start : {0., 1.125, 3.75, 4.875})
                        if (!CheckMix(bits, channels, frequency, loop, start))
                            return 1;
    // Not even one complete 16-bit stereo frame: leave the mix and cursor alone.
    std::array<Sint16, 2> partial{};
    AudioData pcm{reinterpret_cast<BYTE *>(partial.data()), 3, 44100, 16, 2, 1};
    AudioBuffer empty{&pcm, true, true, 0.25, pcm.sampleRate};
    float silent[] = {0.125f, -0.25f};
    MixBuffer(&empty, silent, 1);
    if (empty.playing || empty.position != 0.25 || silent[0] != 0.125f || silent[1] != -0.25f) {
        fputs("Partial PCM frame changed the mix or cursor\n", stderr);
        return 1;
    }
    if (argc > 1 && !Benchmark(strtod(argv[1], nullptr)))
        return 1;
    puts("PCM mix: exact stereo output and cursor parity across formats and callback boundaries");
    return 0;
}
