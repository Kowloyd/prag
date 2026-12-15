// Offline test: renders every factory preset, checks for NaN/silence/clipping and measures CPU.
// g++ -O2 -std=c++17 -I../Source/engine render_test.cpp -o render_test && ./render_test [wavdir]
#include "PragEngine.h"
#include "FactoryPresets.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

using namespace prag;

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen(path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t)L.size(), dataBytes = n * 4;
    auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32((uint32_t)sr); w32((uint32_t)sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(dataBytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = (int16_t)(clampf(L[i], -1, 1) * 32767), b = (int16_t)(clampf(R[i], -1, 1) * 32767);
        w16((uint16_t)a); w16((uint16_t)b);
    }
    std::fclose(f);
}

int main(int argc, char** argv)
{
    const int sr = 48000, block = 256, seconds = 4;
    const std::string dir = argc > 1 ? argv[1] : "";
    int bad = 0; double totalCpu = 0, totalAudio = 0;
    for (const auto& p : factoryPresets())
    {
        float vals[NUM_PARAMS];
        for (int i = 0; i < NUM_PARAMS; ++i) vals[i] = kParams[i].def;
        for (int k = 0; k < 8; ++k) { vals[P_seqPitch1 + k] = p.pitch[(size_t)k]; vals[P_seqVel1 + k] = p.vel[(size_t)k]; }
        for (auto& kv : p.v)
        {
            int idx = findParam(kv.first);
            if (idx < 0) { std::printf("UNKNOWN PARAM %s in %s\n", kv.first, p.name); return 1; }
            vals[idx] = kv.second;
        }
        Engine e; e.prepare(sr); e.setTargets(vals);
        std::vector<float> L((size_t)(sr * seconds)), R(L.size());
        HostInfo h; h.valid = true; h.playing = true; h.bpm = 120; h.ppq = 0;
        const bool keys = vals[P_seqRun] < 0.5f;
        auto t0 = std::chrono::high_resolution_clock::now();
        for (int pos = 0; pos < (int)L.size(); pos += block)
        {
            const int n = std::min(block, (int)L.size() - pos);
            e.setTargets(vals);
            h.ppq = pos * (h.bpm / 60.0) / sr;
            e.beginBlock(h);
            if (keys)
            {
                const int chordAt[] = { 0, sr / 2, sr * 3 / 2, sr * 5 / 2 };
                const int chords[4][3] = { { 60, 64, 67 }, { 57, 60, 64 }, { 62, 65, 69 }, { 55, 59, 62 } };
                for (int c = 0; c < 4; ++c)
                {
                    if (chordAt[c] >= pos && chordAt[c] < pos + n) for (int k = 0; k < 3; ++k) e.noteOn(chords[c][k], 0.9f);
                    if (chordAt[c] + sr * 3 / 10 >= pos && chordAt[c] + sr * 3 / 10 < pos + n) for (int k = 0; k < 3; ++k) e.noteOff(chords[c][k]);
                }
            }
            e.render(L.data() + pos, R.data() + pos, nullptr, nullptr, 0, n);
        }
        auto t1 = std::chrono::high_resolution_clock::now();
        const double cpu = std::chrono::duration<double>(t1 - t0).count();
        totalCpu += cpu; totalAudio += seconds;
        float peak = 0; double rms = 0; bool nan = false;
        for (size_t i = 0; i < L.size(); ++i)
        {
            if (! std::isfinite(L[i]) || ! std::isfinite(R[i])) nan = true;
            peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
            rms += (double)L[i] * L[i] + (double)R[i] * R[i];
        }
        rms = std::sqrt(rms / (2.0 * (double)L.size()));
        const bool flag = nan || peak < 0.02f || peak > 1.6f;
        if (flag) ++bad;
        std::printf("%-22s %-14s peak %5.2f  rms %6.3f  cpu %5.1f%% %s\n", p.name, p.category, peak, rms, 100.0 * cpu / seconds,
                    flag ? (nan ? "<-- NaN" : "<-- CHECK LEVEL") : "");
        if (! dir.empty()) writeWav(dir + "/" + std::string(p.name) + ".wav", L, R, sr);
    }
    std::printf("\n%zu presets, %d flagged, avg cpu %.2f%% of one core\n", factoryPresets().size(), bad, 100.0 * totalCpu / totalAudio);
    return bad ? 2 : 0;
}
