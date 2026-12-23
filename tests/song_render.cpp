// PRAG demo song: several PRAG instances played together like tracks in a DAW project.
// g++ -O3 -march=native -std=c++17 -I../Source/engine song_render.cpp -o song_render && ./song_render out.wav
#include "PragEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

using namespace prag;

static constexpr int SR = 48000, BLOCK = 128;
static constexpr double BPM = 124.0;
static const double BAR_SEC = 4.0 * 60.0 / BPM;

struct Note { double bar; double lenBars; int note; float vel; };
struct Window { double from, to; float gain; };   // bars, gain

struct Track
{
    std::string name;
    std::unique_ptr<Engine> e;
    float vals[NUM_PARAMS];
    float gain = 1, pan = 0;          // pan -1..1 added on the stereo mix
    float duck = 0;                   // sidechain from the kick (0..1)
    std::vector<Window> windows;      // where the track is audible
    std::vector<Note> notes;          // MIDI notes (keys) or transposition (seq tracks)
    std::function<void(Track&, double bar)> automate;
    std::vector<std::pair<long long, int>> offs;
    double sumSq = 0; long long cnt = 0;
};

static void loadPreset(Track& t, const char* name)
{
    for (int i = 0; i < NUM_PARAMS; ++i) t.vals[i] = kParams[i].def;
    for (auto& p : factoryPresets())
        if (std::string(p.name) == name)
        {
            for (int k = 0; k < 8; ++k) { t.vals[P_seqPitch1 + k] = p.pitch[(size_t)k]; t.vals[P_seqVel1 + k] = p.vel[(size_t)k]; }
            for (auto& kv : p.v) t.vals[findParam(kv.first)] = kv.second;
            return;
        }
    std::printf("missing preset %s\n", name);
}
static void set(Track& t, const char* id, float v) { t.vals[findParam(id)] = v; }

static float windowGain(const Track& t, double bar)
{
    float g = 0;
    for (auto& w : t.windows)
    {
        const double fade = 0.25;   // quarter-bar fades
        if (bar < w.from - fade || bar > w.to + fade) continue;
        float f = 1;
        if (bar < w.from) f = (float)((bar - (w.from - fade)) / fade);
        else if (bar > w.to) f = (float)(1.0 - (bar - w.to) / fade);
        g = std::max(g, w.gain * clampf(f, 0, 1));
    }
    return g;
}

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen(path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t)L.size(), bytes = n * 6;
    auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32(SR); w32(SR * 6); w16(6); w16(24);
    std::fwrite("data", 1, 4, f); w32(bytes);
    for (uint32_t i = 0; i < n; ++i)
        for (float s : { L[i], R[i] })
        {
            const int v = (int)std::lround(clampf(s, -1.f, 1.f) * 8388607.f);
            const uint8_t b[3] = { (uint8_t)(v & 255), (uint8_t)((v >> 8) & 255), (uint8_t)((v >> 16) & 255) };
            std::fwrite(b, 1, 3, f);
        }
    std::fclose(f);
}

int main(int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : "PRAG_demo_song.wav";
    const double totalBars = 62;
    std::vector<std::unique_ptr<Track>> tracks;
    auto add = [&](const char* trackName, const char* preset) { tracks.push_back(std::make_unique<Track>()); auto& t = *tracks.back(); t.name = trackName; loadPreset(t, preset); return &t; };

    // chord roots (A minor: Am F C G), one chord per bar
    const int roots[4] = { 57, 53, 60, 55 };
    const int chords[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 60, 64 }, { 55, 59, 62 } };
    const float C2 = 0.30319f, C3 = 0.40319f, C4 = 0.50319f;   // exact C tuning of the VCO knob

    // ---------------------------------------------------------------- drums
    { auto* t = add("Kick", "Deep House Kick"); t->gain = 1.0f;
      t->windows = { { 8, 31.75, 1 }, { 40, 59.75, 1 } }; }
    { auto* t = add("Clap", "Electro Claps"); t->gain = 3.9f; t->pan = 0.05f;
      t->windows = { { 16, 31.75, 1 }, { 40, 59.75, 1 } }; }
    { auto* t = add("Hats", "Hat Ticks"); t->gain = 1.33f; t->pan = 0.25f;
      set(*t, "swingOn", 1); set(*t, "swing", 0.28f);
      t->windows = { { 4, 31.9, 1 }, { 36, 61, 1 } };
      t->automate = [](Track& tr, double bar) { set(tr, "cutoff", bar < 8 ? 9000.f - (float)(8 - bar) * 600.f : 7000.f); }; }
    { auto* t = add("Open Hat", "Open Hat"); t->gain = 0.97f; t->pan = -0.3f;
      t->windows = { { 24, 31.75, 1 }, { 44, 59.75, 1 } }; }
    { auto* t = add("Metal Perc", "Metal Percussion"); t->gain = 0.53f; t->pan = -0.45f;
      t->windows = { { 48, 59.75, 1 } }; }

    // ---------------------------------------------------------------- bass: sequencer transposed by the chord root
    { auto* t = add("Bass", "Moog Sub Line"); t->gain = 0.69f; t->duck = 0.45f;
      set(*t, "vco1Freq", C2); set(*t, "vco2Freq", C2 - 0.1f); set(*t, "midiMode", 1); set(*t, "seqQuantize", 0);
      const float pat[8] = { 0, 0, 1, 0, 0, 0.583f, 0, 1 };      // root, octave, fifth
      for (int k = 0; k < 8; ++k) set(*t, ("seqPitch" + std::to_string(k + 1)).c_str(), pat[k]);
      for (int b = 0; b < 62; ++b) t->notes.push_back({ (double)b, 0, roots[b % 4] - 12 + 12, 1 });
      t->windows = { { 12, 31.75, 1 }, { 40, 57.75, 1 } };
      t->automate = [](Track& tr, double bar) { set(tr, "cutoff", bar < 16 ? 220.f + (float)(bar - 12) * 40.f : 380.f); }; }

    // ---------------------------------------------------------------- Berlin-school sequence (A minor), filter opens in the intro
    { auto* t = add("Sequence", "Berlin School"); t->gain = 0.58f; t->pan = 0.15f; t->duck = 0.3f;
      set(*t, "vco1Freq", C3); set(*t, "vco2Freq", C3 + 0.0015f); set(*t, "midiMode", 1);
      t->notes.push_back({ 0, 0, 57, 1 });                           // transpose to A
      t->windows = { { 0, 31.75, 1 }, { 40, 57.75, 0.8f } };
      t->automate = [](Track& tr, double bar)
      {
          const double x = bar < 16 ? bar / 16.0 : (bar < 40 ? 1.0 : 0.7 + 0.3 * std::sin((bar - 40) * 0.4));
          set(tr, "cutoff", 250.f * std::pow(12.f, (float)x));
      }; }

    // ---------------------------------------------------------------- poly pluck: off-beat chord stabs
    { auto* t = add("Pluck Chords", "Poly Pluck"); t->gain = 0.73f; t->pan = -0.1f; t->duck = 0.3f;
      set(*t, "vco1Freq", C4); set(*t, "vco2Freq", C4);
      for (int b = 16; b < 32; ++b) for (int q = 0; q < 4; ++q) for (int k = 0; k < 3; ++k)
          t->notes.push_back({ b + q * 0.25 + 0.125, 0.06, chords[b % 4][k], 0.8f });
      for (int b = 40; b < 56; ++b) for (int q = 0; q < 4; ++q) for (int k = 0; k < 3; ++k)
          t->notes.push_back({ b + q * 0.25 + 0.125, 0.06, chords[b % 4][k], 0.8f });
      t->windows = { { 16, 32.5, 1 }, { 40, 56.5, 1 } }; }

    // ---------------------------------------------------------------- warm pad: whole-bar chords in the break and the second drop
    { auto* t = add("Pad", "Warm Pad"); t->gain = 0.35f; t->duck = 0.35f;
      set(*t, "vco1Freq", C4);
      for (int b = 30; b < 58; ++b) for (int k = 0; k < 3; ++k) t->notes.push_back({ (double)b, 0.95, chords[b % 4][k] - 12, 0.7f });
      t->windows = { { 31, 40.5, 1 }, { 40.5, 57.5, 0.55f } }; }

    // ---------------------------------------------------------------- bells in the break
    { auto* t = add("Bells", "Bell Tower"); t->gain = 0.23f; t->pan = 0.35f;
      t->windows = { { 32, 39.75, 1 } }; }

    // ---------------------------------------------------------------- sync lead in the second drop
    { auto* t = add("Lead", "Sync Scream"); t->gain = 0.19f; t->pan = 0.0f; t->duck = 0.2f;
      set(*t, "voices", 1); set(*t, "vco1Freq", C4);
      // 4-bar phrase in A minor, played 4 times (2nd half an octave up the last time)
      const std::vector<std::pair<double, int>> phrase = {
          { 0.0, 69 }, { 0.375, 72 }, { 0.75, 76 }, { 1.0, 77 }, { 1.5, 76 }, { 1.75, 72 },
          { 2.0, 74 }, { 2.375, 72 }, { 2.75, 71 }, { 3.0, 67 }, { 3.5, 71 }, { 3.75, 74 } };
      for (int rep = 0; rep < 4; ++rep)
          for (size_t i = 0; i < phrase.size(); ++i)
          {
              const double next = i + 1 < phrase.size() ? phrase[i + 1].first : 4.0;
              t->notes.push_back({ 44 + rep * 4 + phrase[i].first, (next - phrase[i].first) * 0.85, phrase[i].second + (rep == 3 ? 12 : 0) - 12, 0.85f });
          }
      t->windows = { { 44, 60.5, 1 } }; }

    // ---------------------------------------------------------------- textures and FX
    { auto* t = add("Wind", "Pink Noise Ocean"); t->gain = 0.77f;
      set(*t, "tempo", 0.2f);
      t->windows = { { 0, 12, 1 }, { 31, 40, 0.8f }, { 56, 62, 1 } }; }
    { auto* t = add("Riser", "Riser FX"); t->gain = 0.45f;
      t->windows = { { 36, 39.95, 1 } }; }

    // render
    const long long total = (long long)(totalBars * BAR_SEC * SR);
    std::vector<float> L((size_t)total, 0.f), R((size_t)total, 0.f);
    for (auto& t : tracks) { t->e = std::make_unique<Engine>(); t->e->prepare(SR); t->e->setTargets(t->vals); }
    std::vector<float> bl(BLOCK), br(BLOCK), kickEnv(BLOCK);
    float kenv = 0;
    for (long long pos = 0; pos < total; pos += BLOCK)
    {
        const int n = (int)std::min<long long>(BLOCK, total - pos);
        const double sec = (double)pos / SR, bar = sec / BAR_SEC;
        HostInfo h; h.valid = true; h.playing = true; h.bpmValid = true; h.bpm = BPM; h.ppq = sec * BPM / 60.0;
        for (size_t ti = 0; ti < tracks.size(); ++ti)
        {
            auto& t = *tracks[ti];
            if (t.automate) t.automate(t, bar);
            t.e->setTargets(t.vals);
            t.e->beginBlock(h);
            // MIDI for this block (sample accurate)
            const long long end = pos + n;
            int cursor = 0;
            std::vector<std::pair<int, std::function<void()>>> ev;
            for (auto& nt : t.notes)
            {
                const long long on = (long long)(nt.bar * BAR_SEC * SR);
                if (on >= pos && on < end)
                {
                    ev.push_back({ (int)(on - pos), [&t, nt] { t.e->noteOn(nt.note, nt.vel); } });
                    if (nt.lenBars > 0) t.offs.push_back({ on + (long long)(nt.lenBars * BAR_SEC * SR), nt.note });
                }
            }
            for (auto it = t.offs.begin(); it != t.offs.end();)
            {
                if (it->first >= pos && it->first < end) { const int note = it->second; ev.push_back({ (int)(it->first - pos), [&t, note] { t.e->noteOff(note); } }); it = t.offs.erase(it); }
                else ++it;
            }
            std::sort(ev.begin(), ev.end(), [](auto& a, auto& b) { return a.first < b.first; });
            for (auto& x : ev)
            {
                if (x.first > cursor) { t.e->render(bl.data(), br.data(), nullptr, nullptr, cursor, x.first - cursor); cursor = x.first; }
                t.e->setPosition(x.first); x.second();
            }
            if (cursor < n) t.e->render(bl.data(), br.data(), nullptr, nullptr, cursor, n - cursor);

            const float g0 = windowGain(t, bar) * t.gain, g1 = windowGain(t, (sec + (double)n / SR) / BAR_SEC) * t.gain;
            const float gl = std::sqrt(clampf(1.f - t.pan, 0, 2)), gr = std::sqrt(clampf(1.f + t.pan, 0, 2));
            for (int i = 0; i < n; ++i)
            {
                const float g = g0 + (g1 - g0) * (float)i / (float)n;
                float sl = bl[(size_t)i] * g, sr = br[(size_t)i] * g;
                if (ti == 0)   // kick: build the sidechain envelope
                {
                    const float a = std::fabs(sl) + std::fabs(sr);
                    kenv = std::max(a, kenv * 0.99965f);
                    kickEnv[(size_t)i] = clampf(kenv * 1.6f, 0.f, 1.f);
                }
                else if (t.duck > 0) { const float d = 1.f - t.duck * kickEnv[(size_t)i]; sl *= d; sr *= d; }
                if (g > 0.5f * t.gain) { t.sumSq += (double)sl * sl + (double)sr * sr; t.cnt += 2; }
                L[(size_t)(pos + i)] += sl * gl;
                R[(size_t)(pos + i)] += sr * gr;
            }
        }
    }
    // master: gentle glue (soft clip) and normalise to -1 dBFS, short fade at the very end
    float peak = 1e-6f;
    for (size_t i = 0; i < L.size(); ++i)
    {
        L[i] = std::tanh(L[i] * 0.9f) / 0.9f; R[i] = std::tanh(R[i] * 0.9f) / 0.9f;
        peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
    }
    const float g = 0.891f / peak;
    const size_t fade = (size_t)(SR * 2.5);
    for (size_t i = 0; i < L.size(); ++i)
    {
        float f = g; if (i > L.size() - fade) f *= (float)(L.size() - i) / (float)fade;
        L[i] *= f; R[i] *= f;
    }
    for (auto& t : tracks) std::printf("  %-13s rms while playing %6.1f dB\n", t->name.c_str(), 10.0 * std::log10(t->sumSq / std::max(1LL, t->cnt) + 1e-12));
    writeWav(out, L, R);
    std::printf("%zu tracks, %.1f s, peak before norm %.2f\n", tracks.size(), (double)total / SR, peak);
    return 0;
}
