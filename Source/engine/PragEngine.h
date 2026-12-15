// PRAG - synthesis engine: 5 voice DFAM-style percussion synth + VCO3 + Noise 2 + sequencer + FX
// Pure C++, no framework dependency. Host wrapper feeds parameters, MIDI and transport.
#pragma once
#include "ParamDefs.h"
#include "PragDSP.h"
#include "PragFX.h"
#include <array>
#include <vector>

namespace prag
{
constexpr int kMaxVoices = 5;
constexpr int kNumSrc = 15;

struct HostInfo { bool valid = false, playing = false, bpmValid = false; double ppq = 0, bpm = 120; };
struct MidiOutEvent { int sample, type /*0 off, 1 on*/, note, vel; };

struct Voice
{
    bool active = false; uint64_t age = 0; int slot = 0;
    float note = 0, stepSemis = 0, stepVal = 0, vel = 1, rnd = 0;
    int midiNote = -1, gateSamples = -1;
    ADEnv eVco, eVcf, eVca, eN2;
    float p1 = 0, p2 = 0, p3 = 0, ss[7] = { 0, 0.13f, 0.29f, 0.41f, 0.57f, 0.73f, 0.89f };
    float o1 = 0, o2 = 0, o3 = 0, n1 = 0, n2 = 0;
    Ladder lad; SVF nsvf; Rng rng;
    float pk[7] = { 0, 0, 0, 0, 0, 0, 0 }; float brown = 0, crackle = 0; float metal[6] = { 0, 0, 0, 0, 0, 0 };
    float pan = 0, detune = 0;
    float src[kNumSrc] = {};
    float dVcoDec = 0, dVcfDec = 0, dVcaDec = 0;
    float f1base = 100, f2base = 100;
    int ctl = 0;
};

class Engine
{
public:
    // ------------------------------------------------------------------ setup
    void prepare(double sampleRate)
    {
        sr = (float)sampleRate;
        for (int i = 0; i < NUM_PARAMS; ++i) { T[i] = S[i] = kParams[i].def; }
        static const int sm[] = { P_cutoff, P_resonance, P_volume, P_vco1Level, P_vco2Level, P_noiseLevel, P_vco3Level,
                                  P_noise2Level, P_vco1Freq, P_vco2Freq, P_fmAmount, P_noiseVcfMod, P_outGain, P_delayMix,
                                  P_distDrive, P_satDrive, P_vco3Pw, P_vco3FmAmt, P_vco3Fine, P_noise2Color };
        for (auto& s : smoothed) s = false;
        smList.clear();
        for (int i : sm) { smoothed[(size_t)i] = true; smList.push_back(i); }
        smCoef = 1.f - std::exp(-1.f / (0.012f * sr));
        delay.prepare(sr);
        dist.prepare(sr * 2.f); sat.prepare(sr * 2.f);
        decL.prepare(sr); decR.prepare(sr);
        for (int v = 0; v < kMaxVoices; ++v) { voices[(size_t)v] = Voice(); voices[(size_t)v].slot = v; voices[(size_t)v].rng.seed(0xA341316Cu + 77u * (uint32_t)v); }
        rng.seed(0xC0FFEE);
        outEvents.clear(); outEvents.reserve(1024);
        seqStep = 0; seqPhase = 0; lastEff = -1; wasPlaying = false; lastRun = false; pendingOffNote = -1;
        first = true;
    }

    void setTargets(const float* vals)
    {
        for (int i = 0; i < NUM_PARAMS; ++i)
        {
            T[i] = vals[i];
            if (! smoothed[(size_t)i] || first) S[i] = vals[i];
        }
        first = false;
    }

    // call once per host block before render()
    void beginBlock(const HostInfo& h)
    {
        host = h;
        if (host.bpm < 20 || host.bpm > 999) host.bpm = 120;
        os = (int)T[P_quality] == 1 ? 2 : 1;
        osr = sr * (float)os; invOsr = 1.f / osr;
        if (os != lastOs) { decL.prepare(sr); decR.prepare(sr); lastOs = os; }

        dist.set((int)T[P_distType], T[P_distDrive], T[P_distTone], T[P_distMix], T[P_distOut], T[P_distBias], osr);
        sat.set((int)T[P_satType], T[P_satDrive], T[P_satChar], T[P_satMix], osr);
        const float bpm = effectiveBpm();
        const float dTime = T[P_delaySync] > 0.5f ? divBeats(DLYDIV_BEATS, T[P_delayDiv]) * 60.f / bpm
                                                   : T[P_delayTime] * 0.001f;
        delay.set((int)T[P_delayMode], dTime, T[P_delayFeedback], T[P_delayMix], T[P_delayTone], T[P_delayWidth], T[P_delayMod]);
        if (T[P_delayOn] < 0.5f && delayWasOn) delay.clear();
        delayWasOn = T[P_delayOn] > 0.5f;
        outEvents.clear();
        curSample = 0;
    }

    void setPosition(int sample) { curSample = sample; }

    // ------------------------------------------------------------------ MIDI
    void noteOn(int note, float velocity)
    {
        const int mode = (int)T[P_midiMode];
        if (mode == 0)
            startVoice((float)(note - 60), velocity, 0.f, 0.f, note, -1);
        else if (mode == 1)
            transpose = note - 60;
        else if (note >= 36 && note <= 43)
            triggerStep(note - 36, velocity, false);
    }
    void noteOff(int note)
    {
        for (auto& v : voices)
            if (v.active && v.midiNote == note) { releaseVoice(v); v.midiNote = -1; }
    }
    void allNotesOff() { for (auto& v : voices) if (v.active) releaseVoice(v); }
    void pitchBend(float norm) { bend = norm * T[P_bendRange]; }   // norm -1..1
    void modWheel(float v) { wheel = v; }
    void aftertouch(float v) { at = v; }
    void manualTrigger() { triggerStep(seqStep, 1.f, true); }
    void manualAdvance() { advanceStep(); triggerStep(seqStep, 1.f, true); }

    int currentStep() const { return seqStep; }

    // tempo used by sequencer / delay / LFO sync:
    // Host Sync -> DAW tempo, Internal BPM -> own tempo, Free -> DAW tempo if known, else own tempo
    float effectiveBpm() const
    {
        const int clk = (int)T[P_seqClock];
        if (clk == 2) return clampf(T[P_bpm], 20.f, 300.f);
        if (host.bpmValid) return (float)host.bpm;
        return clampf(T[P_bpm], 20.f, 300.f);
    }
    std::vector<MidiOutEvent> outEvents;

    // ------------------------------------------------------------------ audio
    // renders samples [start, start+n) of the current block (positions are block relative)
    void render(float* L, float* R, const float* extL, const float* extR, int start, int n)
    {
        for (int i = start; i < start + n; ++i)
        {
            for (int k : smList) S[k] += (T[k] - S[k]) * smCoef;

            ext = extL ? 0.5f * (extL[i] + (extR ? extR[i] : extL[i])) : 0.f;
            curSample = i;
            sequencer(i);
            gates();
            lfo();
            computeGlobalMods();

            float outL = 0, outR = 0;
            for (int o = 0; o < os; ++o)
            {
                float vl = 0, vr = 0;
                for (auto& v : voices)
                    if (v.active) renderVoice(v, vl, vr);
                if (T[P_distOn] > 0.5f) dist.process(vl, vr, gDrive);
                if (T[P_satOn] > 0.5f)  sat.process(vl, vr, gDrive * 0.5f);
                if (os == 2) { vl = decL.process(vl); vr = decR.process(vr); }
                outL = vl; outR = vr;
            }
            if (T[P_delayOn] > 0.5f) delay.process(outL, outR, gDlyMix);
            const float g = dbToGain(S[P_outGain]);
            outL *= g; outR *= g;
            if (! std::isfinite(outL) || ! std::isfinite(outR)) { panicReset(); outL = outR = 0; }
            L[i] = outL; R[i] = outR;
        }
    }

private:
    static int clampi(int x, int a, int b) { return x < a ? a : (x > b ? b : x); }

    // ------------------------------------------------------------------ voices
    Voice& allocate()
    {
        const int n = clampi((int)T[P_voices], 1, kMaxVoices);
        Voice* best = nullptr;
        for (int i = 0; i < n; ++i) if (! voices[(size_t)i].active) { best = &voices[(size_t)i]; break; }
        if (! best)
            for (int i = 0; i < n; ++i)
                if (! best || voices[(size_t)i].age < best->age) best = &voices[(size_t)i];
        return *best;
    }

    void startVoice(float note, float velocity, float stepSemis, float stepVal, int midiNote, int gateSamples)
    {
        Voice& v = allocate();
        const bool gated = (int)T[P_envMode] == 1;
        v.active = true; v.age = ++ageCounter;
        v.note = note; v.vel = clampf(velocity, 0.f, 1.f); v.stepSemis = stepSemis; v.stepVal = stepVal;
        v.midiNote = midiNote; v.gateSamples = gated ? gateSamples : -1;
        v.rnd = rng.bi();
        static const float panTab[kMaxVoices] = { 0.f, -0.7f, 0.7f, -0.35f, 0.35f };
        static const float detTab[kMaxVoices] = { 0.f, -0.07f, 0.07f, -0.035f, 0.035f };
        v.pan = panTab[v.slot] * T[P_voiceSpread];
        v.detune = detTab[v.slot] * T[P_voiceSpread];
        const float atk = (int)T[P_vcaAttack] == 0 ? 0.0008f : 0.05f;
        v.eVco.trigger(0.f, osr, gated);
        v.eVcf.trigger(0.f, osr, gated);
        v.eVca.trigger(atk, osr, gated);
        v.eN2.trigger(0.0004f, osr, gated);
        v.ctl = 0;
        lastVoice = &v;
    }

    void releaseVoice(Voice& v) { v.eVco.release(); v.eVcf.release(); v.eVca.release(); v.eN2.release(); }

    void updateVoiceControl(Voice& v)
    {
        v.eVco.setDecay(decayTime(T[P_vcoDecay] + v.dVcoDec * 0.5f), osr);
        v.eVcf.setDecay(decayTime(T[P_vcfDecay] + v.dVcfDec * 0.5f), osr);
        v.eVca.setDecay(decayTime(T[P_vcaDecay] + v.dVcaDec * 0.5f), osr);
        v.eN2.setDecay(decayTime(T[P_noise2Decay]), osr);
        v.f1base = vcoHz(S[P_vco1Freq]);
        v.f2base = vcoHz(S[P_vco2Freq]);
        if (T[P_noise2On] > 0.5f) v.nsvf.set(S[P_noise2Color], (int)T[P_noise2Filter] == 1 ? 1.6f : 0.75f, osr);
    }

    static inline float sq(float p, float dt, float pw = 0.5f)
    {
        float y = p < pw ? 1.f : -1.f;
        y += polyBlep(p, dt);
        float t = p - pw; if (t < 0) t += 1.f;
        y -= polyBlep(t, dt);
        return y;
    }
    static inline float saw(float p, float dt) { return 2.f * p - 1.f - polyBlep(p, dt); }
    static inline float tri(float p) { return 4.f * std::fabs(p - 0.5f) - 1.f; }

    static inline bool advPhase(float& p, float inc)
    {
        p += inc;
        if (p >= 1.f) { p -= 1.f; if (p >= 1.f) p = 0.f; return true; }
        if (p < 0.f)  { p += 1.f; if (p < 0.f) p = 0.f; }
        return false;
    }

    void renderVoice(Voice& v, float& outL, float& outR)
    {
        if (--v.ctl <= 0) { v.ctl = 16; updateVoiceControl(v); }
        const float eVco = v.eVco.process(), eVcf = v.eVcf.process(), eVca = v.eVca.process(), eN2 = v.eN2.process();

        float* s = v.src;
        s[0] = 0; s[1] = eVco; s[2] = eVcf; s[3] = eVca; s[4] = eN2; s[5] = lfoVal; s[6] = v.o1; s[7] = v.o2; s[8] = v.o3;
        s[9] = v.n1; s[10] = v.vel; s[11] = v.stepVal; s[12] = wheel; s[13] = at; s[14] = v.rnd;
        float d[D_NUM] = {};
        for (int k = 0; k < 4; ++k)
        {
            const int si = (int)T[P_patch1Src + k * 3], di = (int)T[P_patch1Dst + k * 3];
            if (si > 0 && di > 0 && si < kNumSrc && di < D_NUM) d[di] += T[P_patch1Amt + k * 3] * s[si];
        }
        v.dVcoDec = d[D_VCODEC]; v.dVcfDec = d[D_VCFDEC]; v.dVcaDec = d[D_VCADEC];

        // ---- pitch
        const int pm = (int)T[P_seqPitchMod];
        const float base = v.note + bend + v.detune;
        const float pitch1 = base + (pm == 0 ? v.stepSemis : 0.f) + egCurve(T[P_vco1EgAmt]) * eVco * 60.f + (d[D_P1] + d[D_PALL]) * 24.f;
        const float pitch2 = base + (pm != 1 ? v.stepSemis : 0.f) + egCurve(T[P_vco2EgAmt]) * eVco * 60.f + (d[D_P2] + d[D_PALL]) * 24.f;
        float f1 = v.f1base * std::exp2(pitch1 * (1.f / 12.f));
        float f2 = v.f2base * std::exp2(pitch2 * (1.f / 12.f));

        const float fmA = clampf(S[P_fmAmount] + d[D_FM], 0.f, 1.f);
        const float idx = fmA * fmA * 6.f;
        const int route = (int)T[P_fmRoute];
        if (route == 0 || route == 2) f2 += f2 * idx * v.o1;
        if (route == 1 || route == 2) f1 += f1 * idx * v.o2;

        const float i1 = clampf(f1 * invOsr, -0.45f, 0.45f);
        const float i2 = clampf(f2 * invOsr, -0.45f, 0.45f);
        const bool w1 = advPhase(v.p1, i1);
        bool w2 = advPhase(v.p2, i2);
        if (w1 && T[P_hardSync] > 0.5f && i1 > 1e-7f) { v.p2 = clampf(v.p1 * (i2 / i1), 0.f, 0.999f); w2 = true; }
        const float dt1 = std::max(std::fabs(i1), 1e-5f), dt2 = std::max(std::fabs(i2), 1e-5f);
        const float o1 = (int)T[P_vco1Wave] == 0 ? sq(v.p1, dt1) : tri(v.p1);
        const float o2 = (int)T[P_vco2Wave] == 0 ? sq(v.p2, dt2) : tri(v.p2);

        // ---- noise 1 / ext in
        const float white = v.rng.bi();
        const float n1 = T[P_extIn] > 0.5f ? ext * 1.5f : white;

        // ---- VCO 3
        float o3 = 0;
        if (T[P_vco3On] > 0.5f)
        {
            const int track = (int)T[P_vco3Track];
            const float off = T[P_vco3Octave] * 12.f + T[P_vco3Semi] + S[P_vco3Fine] * 0.01f;
            float p3 = track == 0 ? pitch1 : (track == 1 ? pitch2 : base + (pm != 1 ? v.stepSemis : 0.f) + d[D_PALL] * 24.f);
            p3 += off + egCurve(T[P_vco3EgAmt]) * eVco * 60.f + d[D_P3] * 24.f;
            const float b3 = track == 0 ? v.f1base : (track == 1 ? v.f2base : 261.6256f);
            float f3 = b3 * std::exp2(p3 * (1.f / 12.f));
            const int fs = (int)T[P_vco3FmSrc];
            if (fs > 0)
            {
                const float a = S[P_vco3FmAmt]; const float m = fs == 1 ? v.o1 : (fs == 2 ? v.o2 : white);
                f3 += f3 * a * a * 6.f * m;
            }
            const float i3 = clampf(f3 * invOsr, -0.45f, 0.45f);
            const float dt3 = std::max(std::fabs(i3), 1e-5f);
            advPhase(v.p3, i3);
            const int sy = (int)T[P_vco3Sync];
            if ((sy == 1 && w1) || (sy == 2 && w2)) v.p3 = 0.f;
            const float pw = clampf(S[P_vco3Pw] + d[D_PW3] * 0.45f, 0.03f, 0.97f);
            switch ((int)T[P_vco3Wave])
            {
                case 0: o3 = std::sin(k2Pi * v.p3); break;
                case 1: o3 = tri(v.p3); break;
                case 2: o3 = saw(v.p3, dt3); break;
                case 3: o3 = -saw(v.p3, dt3); break;
                case 4: o3 = sq(v.p3, dt3); break;
                case 5: o3 = sq(v.p3, dt3, pw); break;
                default:
                {
                    static const float det[7] = { -1.f, -0.62f, -0.31f, 0.f, 0.29f, 0.6f, 1.f };
                    const float amt = pw * 0.045f; float sum = 0;
                    for (int k = 0; k < 7; ++k)
                    {
                        const float ik = i3 * (1.f + det[k] * amt);
                        advPhase(v.ss[k], ik);
                        sum += saw(v.ss[k], std::max(std::fabs(ik), 1e-5f));
                    }
                    o3 = sum * 0.3f;
                }
            }
            if (T[P_vco3Ring] > 0.5f) o3 *= o1;
        }

        // ---- noise 2
        float n2 = 0;
        if (T[P_noise2On] > 0.5f)
        {
            float raw = 0;
            switch ((int)T[P_noise2Type])
            {
                case 0: raw = white; break;
                case 1: { // Paul Kellet pink
                    float* b = v.pk;
                    b[0] = 0.99886f * b[0] + white * 0.0555179f; b[1] = 0.99332f * b[1] + white * 0.0750759f;
                    b[2] = 0.96900f * b[2] + white * 0.1538520f; b[3] = 0.86650f * b[3] + white * 0.3104856f;
                    b[4] = 0.55000f * b[4] + white * 0.5329522f; b[5] = -0.7616f * b[5] - white * 0.0168980f;
                    raw = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + white * 0.5362f) * 0.2f; b[6] = white * 0.115926f; } break;
                case 2: v.brown = clampf(v.brown * 0.998f + white * 0.06f, -1.f, 1.f); raw = v.brown * 2.f; break;
                case 3: if (v.rng.uni() < 40.f * invOsr * 10.f) v.crackle = v.rng.bi(); else v.crackle *= 0.7f;
                        raw = v.crackle + white * 0.05f; break;
                default: {
                    static const float mf[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
                    float sum = 0;
                    for (int k = 0; k < 6; ++k) { advPhase(v.metal[k], mf[k] * 2.f * invOsr); sum += v.metal[k] < 0.5f ? 1.f : -1.f; }
                    raw = sum * 0.22f; }
            }
            float lp, bp, hp; v.nsvf.process(raw, lp, bp, hp);
            const int ft = (int)T[P_noise2Filter];
            n2 = ft == 0 ? lp : (ft == 1 ? bp : hp);
        }

        // ---- mixer
        const float l1 = T[P_vco1On] > 0.5f ? clampf(S[P_vco1Level] + d[D_L1], 0.f, 1.5f) : 0.f;
        const float l2 = T[P_vco2On] > 0.5f ? clampf(S[P_vco2Level] + d[D_L2], 0.f, 1.5f) : 0.f;
        const float l3 = T[P_vco3On] > 0.5f ? clampf(S[P_vco3Level] + d[D_L3], 0.f, 1.5f) : 0.f;
        const float ln = T[P_noiseOn] > 0.5f ? clampf(S[P_noiseLevel] + d[D_LN], 0.f, 1.5f) : 0.f;
        const bool n2Direct = (int)T[P_noise2Route] == 1;
        float mix = l1 * o1 + l2 * o2 + l3 * o3 + ln * n1;
        if (! n2Direct) mix += n2 * S[P_noise2Level] * eN2;
        mix *= 1.2f;

        // ---- VCF
        const float nm = S[P_noiseVcfMod];
        const float oct = egCurve(T[P_vcfEgAmt]) * eVcf * (0.35f + 0.65f * v.vel) * 7.f + nm * nm * n1 * 4.f + d[D_CUT] * 6.f;
        const float fc = clampf(S[P_cutoff] * std::exp2(oct), 15.f, 0.45f * osr);
        const float res = clampf(S[P_resonance] + d[D_RES], 0.f, 1.f);
        float y = v.lad.process(mix + 1e-7f * white, fc, res, osr, (int)T[P_vcfMode] == 1);

        // ---- VCA
        const float amp = v.vel * S[P_volume];
        y *= eVca * amp * std::max(0.f, 1.f + d[D_VCA]);
        if (n2Direct && T[P_noise2On] > 0.5f) y += n2 * S[P_noise2Level] * eN2 * amp * 0.6f;

        const float pan = clampf(v.pan + d[D_PAN], -1.f, 1.f);
        outL += y * std::sqrt(1.f - pan);
        outR += y * std::sqrt(1.f + pan);

        v.o1 = o1; v.o2 = o2; v.o3 = o3; v.n1 = n1; v.n2 = n2;

        const bool n2Busy = n2Direct && T[P_noise2On] > 0.5f && ! v.eN2.idle();
        if (v.eVca.idle() && ! n2Busy) { v.active = false; v.lad.reset(); }
    }

    void panicReset()
    {
        for (auto& v : voices) { v.active = false; v.lad.reset(); v.nsvf.reset(); v.eVca.kill(); v.eVco.kill(); v.eVcf.kill(); v.eN2.kill(); }
        delay.prepare(sr); dist.prepare(osr); sat.prepare(osr); decL.prepare(sr); decR.prepare(sr);
    }

    // ------------------------------------------------------------------ modulation (global)
    void lfo()
    {
        float rate = T[P_lfoRate];
        if (T[P_lfoSync] > 0.5f) rate = effectiveBpm() / 60.f / divBeats(LFODIV_BEATS, T[P_lfoDiv]);
        if (T[P_lfoSync] > 0.5f && host.valid && host.playing && (int)T[P_seqClock] != 2)
        {
            const double beats = divBeats(LFODIV_BEATS, T[P_lfoDiv]);
            const double ppq = host.ppq + (double)curSample * host.bpm / (60.0 * sr);
            double ph = ppq / beats; ph -= std::floor(ph);
            if ((float)ph < lfoPh) shNew = true;
            lfoPh = (float)ph;
        }
        else
        {
            lfoPh += rate / sr;
            if (lfoPh >= 1.f) { lfoPh -= 1.f; shNew = true; }
        }
        if (shNew) { shVal = rng.bi(); shNew = false; }
        switch ((int)T[P_lfoShape])
        {
            case 0: lfoVal = std::sin(k2Pi * lfoPh); break;
            case 1: lfoVal = tri(lfoPh); break;
            case 2: lfoVal = 2.f * lfoPh - 1.f; break;
            case 3: lfoVal = lfoPh < 0.5f ? 1.f : -1.f; break;
            default: lfoVal = shVal;
        }
    }

    void computeGlobalMods()
    {
        float d[D_NUM] = {};
        float s[kNumSrc] = {};
        if (lastVoice && lastVoice->active) for (int k = 0; k < kNumSrc; ++k) s[k] = lastVoice->src[k];
        s[5] = lfoVal; s[12] = wheel; s[13] = at;
        for (int k = 0; k < 4; ++k)
        {
            const int si = (int)T[P_patch1Src + k * 3], di = (int)T[P_patch1Dst + k * 3];
            if (si > 0 && di > 0 && si < kNumSrc && di < D_NUM) d[di] += T[P_patch1Amt + k * 3] * s[si];
        }
        gTempo = d[D_TEMPO]; gDrive = d[D_DRIVE]; gDlyMix = d[D_DLYMIX];
    }

    // ------------------------------------------------------------------ sequencer
    float quantize(float semis) const
    {
        static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 }, pen[5] = { 0, 3, 5, 7, 10 };
        const int q = (int)T[P_seqQuantize];
        if (q == 0) return semis;
        if (q == 1) return std::round(semis);
        const int* sc = q == 2 ? maj : (q == 3 ? mnr : pen); const int n = q == 4 ? 5 : 7;
        const float oct = std::floor(semis / 12.f); const float r = semis - oct * 12.f;
        float best = 0, bd = 99;
        for (int k = 0; k <= n; ++k)
        {
            const float c = k == n ? 12.f : (float)sc[k];
            if (std::fabs(c - r) < bd) { bd = std::fabs(c - r); best = c; }
        }
        return oct * 12.f + best;
    }

    float stepSamples() const
    {
        if ((int)T[P_seqClock] >= 1)
            return divBeats(SEQDIV_BEATS, T[P_seqDiv]) * 60.f / effectiveBpm() * sr;
        return sr / (tempoRate(T[P_tempo]) * std::exp2(gTempo * 2.f));
    }

    void triggerStep(int step, float extraVel, bool manual)
    {
        step = clampi(step, 0, 7);
        const float vel = T[P_seqVel1 + step] * extraVel;
        if (vel < 0.005f && ! manual) return;
        const float pv = T[P_seqPitch1 + step];
        const float semis = quantize(pv * T[P_seqPitchRange]);
        const int gate = (int)(stepSamples() * 0.5f);
        startVoice((float)transpose, std::max(vel, 0.005f), semis, pv, -1, std::max(gate, 1));

        if (T[P_midiOut] > 0.5f)
        {
            if (outEvents.size() + 2 > outEvents.capacity()) return; // never reallocate on the audio thread
            if (pendingOffNote >= 0) outEvents.push_back({ curSample, 0, pendingOffNote, 0 });
            const int note = clampi(60 + transpose + (int)std::lround(semis), 0, 127);
            outEvents.push_back({ curSample, 1, note, clampi((int)std::lround(vel * 127.f), 1, 127) });
            pendingOffNote = note; pendingOffSamples = std::max(gate, 1);
        }
    }

    void advanceStep()
    {
        const int len = clampi((int)T[P_seqLength], 1, 8);
        switch ((int)T[P_seqDirection])
        {
            case 0: seqStep = (seqStep + 1) % len; break;
            case 1: seqStep = (seqStep - 1 + len) % len; break;
            case 2:
                if (len == 1) { seqStep = 0; break; }
                seqStep += pingDir;
                if (seqStep >= len - 1) { seqStep = len - 1; pingDir = -1; }
                if (seqStep <= 0) { seqStep = 0; pingDir = 1; }
                break;
            default: seqStep = (int)(rng.uni() * (float)len) % len;
        }
        if (seqStep >= len) seqStep = 0;
    }

    void sequencer(int i)
    {
        const bool run = T[P_seqRun] > 0.5f;
        const bool hostSync = (int)T[P_seqClock] == 1;

        if (pendingOffNote >= 0 && --pendingOffSamples <= 0)
        {
            if (outEvents.size() < outEvents.capacity()) outEvents.push_back({ i, 0, pendingOffNote, 0 });
            pendingOffNote = -1;
        }

        if (! run) { lastRun = false; wasPlaying = false; return; }

        const float sw = T[P_swingOn] > 0.5f ? clampf(T[P_swing], 0.f, 1.f) * 0.5f : 0.f; // delay of odd steps in steps; 100% = 1/2 step (3:1)
        if (hostSync)
        {
            if (! host.valid || ! host.playing) { wasPlaying = false; return; }
            const double stepLen = divBeats(SEQDIV_BEATS, T[P_seqDiv]);
            const double ppq = host.ppq + (double)i * host.bpm / (60.0 * sr);
            const double pos = ppq / stepLen;
            const long long idx = (long long)std::floor(pos);
            const double frac = pos - (double)idx;
            const long long eff = ((idx & 1) == 0 || frac >= (double)sw) ? idx : idx - 1;
            if (! wasPlaying)
            {
                wasPlaying = true;
                lastEff = (frac < 0.02 && eff == idx) ? eff - 1 : eff;
            }
            if (eff != lastEff)
            {
                lastEff = eff;
                const int len = clampi((int)T[P_seqLength], 1, 8);
                if ((int)T[P_seqDirection] == 0) seqStep = (int)(((eff % len) + len) % len);
                else advanceStep();
                triggerStep(seqStep, 1.f, false);
            }
        }
        else
        {
            if (! lastRun) { lastRun = true; seqPhase = 0; seqStep = 0; pingDir = 1; swingOdd = false; triggerStep(seqStep, 1.f, false); return; }
            const float rate = (int)T[P_seqClock] == 2
                ? effectiveBpm() / 60.f / divBeats(SEQDIV_BEATS, T[P_seqDiv]) * std::exp2(gTempo * 2.f)
                : tempoRate(T[P_tempo]) * std::exp2(gTempo * 2.f);
            const float dur = swingOdd ? (1.f - sw) : (1.f + sw);
            seqPhase += (double)rate / ((double)sr * (double)std::max(dur, 0.05f));
            if (seqPhase >= 1.0)
            {
                seqPhase -= 1.0; if (seqPhase >= 1.0) seqPhase = 0;
                swingOdd = ! swingOdd;
                advanceStep();
                triggerStep(seqStep, 1.f, false);
            }
        }
        lastRun = true;
    }

    void gates()
    {
        for (auto& v : voices)
            if (v.active && v.gateSamples > 0 && --v.gateSamples == 0) releaseVoice(v);
    }

    // ------------------------------------------------------------------ state
    float sr = 48000, osr = 96000, invOsr = 1.f / 96000; int os = 2, lastOs = 2;
    float T[NUM_PARAMS] = {}, S[NUM_PARAMS] = {};
    std::array<bool, NUM_PARAMS> smoothed {}; std::vector<int> smList;
    float smCoef = 0.01f; bool first = true;
    std::array<Voice, kMaxVoices> voices;
    Voice* lastVoice = nullptr; uint64_t ageCounter = 0;
    HostInfo host; Rng rng;
    float bend = 0, wheel = 0, at = 0, ext = 0; int transpose = 0; int curSample = 0;
    float lfoPh = 0, lfoVal = 0, shVal = 0; bool shNew = false;
    float gTempo = 0, gDrive = 0, gDlyMix = 0;
    int seqStep = 0, pingDir = 1; double seqPhase = 0; bool swingOdd = false;
    long long lastEff = -1; bool wasPlaying = false, lastRun = false;
    int pendingOffNote = -1, pendingOffSamples = 0;
    Distortion dist; Saturation sat; StereoDelay delay; bool delayWasOn = false;
    Decimator decL, decR;
};
} // namespace prag
