// Renders audio demos of all factory presets + a demo reel.
// g++ -O2 -std=c++17 -I../Source/engine demo_render.cpp -o demo_render && ./demo_render outdir
#include "PragEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <string>

using namespace prag;

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen(path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t)L.size(), bytes = n * 4;
    auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32((uint32_t)sr); w32((uint32_t)sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(bytes);
    for (uint32_t i = 0; i < n; ++i) { w16((uint16_t)(int16_t)(clampf(L[i], -1, 1) * 32767)); w16((uint16_t)(int16_t)(clampf(R[i], -1, 1) * 32767)); }
    std::fclose(f);
}

int main(int argc, char** argv)
{
    const int sr = 48000, block = 128;
    const double bpm = 118;
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::vector<float> reelL, reelR;
    int num = 0;
    for (const auto& p : factoryPresets())
    {
        ++num;
        float vals[NUM_PARAMS];
        for (int i = 0; i < NUM_PARAMS; ++i) vals[i] = kParams[i].def;
        for (int k = 0; k < 8; ++k) { vals[P_seqPitch1 + k] = p.pitch[(size_t)k]; vals[P_seqVel1 + k] = p.vel[(size_t)k]; }
        for (auto& kv : p.v) vals[findParam(kv.first)] = kv.second;
        const bool keys = vals[P_seqRun] < 0.5f;
        const bool slowTexture = std::string(p.category) == "Textures" && vals[P_seqClock] < 0.5f;
        if (slowTexture) vals[P_tempo] = std::max(vals[P_tempo], 0.18f);

        // 4 bars of music + tail
        const double barSec = 4 * 60.0 / bpm;
        const int playLen = (int)(barSec * 4 * sr), total = playLen + (int)(1.8 * sr);
        Engine e; e.prepare(sr); e.setTargets(vals);
        std::vector<float> L((size_t)total), R((size_t)total);
        HostInfo h; h.valid = true; h.bpm = bpm;

        // keys: chord progression (one chord per bar) + a little melody on top
        struct Ev { int at, off, note; float vel; };
        std::vector<Ev> evs;
        if (keys)
        {
            const int prog[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 60, 64, 67 }, { 55, 59, 62 } };
            const int bar = (int)(barSec * sr), beat = bar / 4;
            for (int c = 0; c < 4; ++c)
            {
                for (int k = 0; k < 3; ++k) evs.push_back({ c * bar, c * bar + bar - beat / 2, prog[c][k], 0.85f });
                evs.push_back({ c * bar + beat * 2, c * bar + beat * 3, prog[c][2] + 12, 0.7f });
                evs.push_back({ c * bar + beat * 3, c * bar + beat * 4 - beat / 4, prog[c][1] + 12, 0.6f });
            }
        }

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min(block, total - pos);
            vals[P_seqRun] = (! keys && pos < playLen) ? 1.f : 0.f;
            h.playing = pos < playLen;
            h.ppq = pos * (bpm / 60.0) / sr;
            e.setTargets(vals); e.beginBlock(h);
            for (auto& ev : evs)
            {
                if (ev.at >= pos && ev.at < pos + n) e.noteOn(ev.note, ev.vel);
                if (ev.off >= pos && ev.off < pos + n) e.noteOff(ev.note);
            }
            e.render(L.data() + pos, R.data() + pos, nullptr, nullptr, 0, n);
        }

        // gentle peak normalisation to -1 dBFS so every demo is comparable
        float peak = 1e-6f; for (int i = 0; i < total; ++i) peak = std::max(peak, std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
        const float g = std::min(0.89f / peak, 4.f);
        const int fade = sr / 2;
        for (int i = 0; i < total; ++i)
        {
            float f = g; if (i > total - fade) f *= (float)(total - i) / (float)fade;
            L[(size_t)i] *= f; R[(size_t)i] *= f;
        }
        char name[256]; std::snprintf(name, sizeof name, "%s/%03d - %s.wav", dir.c_str(), num, p.name);
        writeWav(name, L, R, sr);

        // reel: first 2 bars of each preset with short fades
        const int seg = (int)(barSec * 2 * sr), rf = sr / 20;
        for (int i = 0; i < seg; ++i)
        {
            float f = 1.f; if (i < rf) f = (float)i / rf; if (i > seg - sr / 5) f = (float)(seg - i) / (sr / 5);
            reelL.push_back(L[(size_t)i] * f); reelR.push_back(R[(size_t)i] * f);
        }
        std::printf("%02d %-22s gain %.2f\n", num, p.name, g);
    }
    writeWav(dir + "/00 - PRAG Demo Reel.wav", reelL, reelR, sr);
    return 0;
}
