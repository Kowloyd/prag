// PRAG - Polyphonic Analog-modelled Percussion Synthesizer
// Parameter table shared by the DSP engine, the plugin wrapper and the tests.
// Values stored/used are REAL values (Hz, index of a choice, 0..1 knob, ...).
#pragma once
#include <cmath>
#include <cstdio>
#include <string>

namespace prag
{
enum class Kind { Lin, Skew, Bool, Choice, Int };
enum class Disp { Plain, Pct, Bip, Time, VcoHz, Hz, Semi, Cents, Ms, Db, Rate, Bpm, Choice, OnOff, Int };

// ---------------------------------------------------------------- choice lists
inline const char* const CH_SEQPM[]   = { "VCO 1&2", "Off", "VCO 2", nullptr };
inline const char* const CH_WAVE12[]  = { "Square", "Triangle", nullptr };
inline const char* const CH_FMROUTE[] = { "1 > 2", "2 > 1", "1 <> 2", nullptr };
inline const char* const CH_VCF[]     = { "Low Pass", "High Pass", nullptr };
inline const char* const CH_VCAATK[]  = { "Fast", "Slow", nullptr };
inline const char* const CH_CLOCK[]   = { "Free (DFAM)", "Host Sync", "Internal BPM", nullptr };
inline const char* const CH_SEQDIV[]  = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/1", "1/4D", "1/8D", "1/16D", "1/4T", nullptr };
inline const char* const CH_DIR[]     = { "Forward", "Backward", "Ping-Pong", "Random", nullptr };
inline const char* const CH_QUANT[]   = { "Off", "Chromatic", "Major", "Minor", "Pentatonic", nullptr };
inline const char* const CH_MIDIMODE[]= { "Poly Keys", "Seq Transpose", "Step Trigger", nullptr };
inline const char* const CH_ENVMODE[] = { "Percussive", "Gated", nullptr };
inline const char* const CH_QUALITY[] = { "Eco 1x", "HQ 2x", nullptr };
inline const char* const CH_WAVE3[]   = { "Sine", "Triangle", "Saw", "Ramp", "Square", "Pulse", "SuperSaw", nullptr };
inline const char* const CH_TRACK[]   = { "VCO 1", "VCO 2", "Keys", nullptr };
inline const char* const CH_FM3[]     = { "Off", "VCO 1", "VCO 2", "Noise", nullptr };
inline const char* const CH_SYNC3[]   = { "Off", "VCO 1", "VCO 2", nullptr };
inline const char* const CH_NOISE2[]  = { "White", "Pink", "Brown", "Crackle", "Metallic", nullptr };
inline const char* const CH_NFILT[]   = { "Low Pass", "Band Pass", "High Pass", nullptr };
inline const char* const CH_NROUTE[]  = { "Into VCF", "Direct Out", nullptr };
inline const char* const CH_LFO[]     = { "Sine", "Triangle", "Saw", "Square", "S&H", nullptr };
inline const char* const CH_LFODIV[]  = { "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/2D", "1/4D", "1/8D", "1/4T", "1/16T", "1/32", nullptr };
inline const char* const CH_PSRC[]    = { "Off", "VCO EG", "VCF EG", "VCA EG", "Noise2 EG", "LFO", "VCO 1", "VCO 2",
                                          "VCO 3", "Noise", "Velocity", "Seq Pitch", "Mod Wheel", "Aftertouch", "Random", nullptr };
inline const char* const CH_PDST[]    = { "Off", "VCO 1 Pitch", "VCO 2 Pitch", "VCO 3 Pitch", "All Pitch", "1-2 FM Amt",
                                          "VCO 3 PW", "Cutoff", "Resonance", "VCA Level", "VCO 1 Level", "VCO 2 Level",
                                          "VCO 3 Level", "Noise Level", "VCO Decay", "VCF Decay", "VCA Decay", "Pan",
                                          "Tempo", "Drive", "Delay Mix", nullptr };
inline const char* const CH_DIST[]    = { "Overdrive", "Fuzz", "Hard Clip", "Wavefold", "Bitcrush", nullptr };
inline const char* const CH_SAT[]     = { "Tube", "Tape", "Lo-Fi", "Vinyl", nullptr };
inline const char* const CH_DLY[]     = { "Digital Stereo", "Tape Analog", "Hybrid", nullptr };
inline const char* const CH_DLYDIV[]  = { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1", "1/16D", "1/2T", "1/2D", nullptr };

inline const float SEQDIV_BEATS[] = { 2.f, 1.f, 0.5f, 1.f / 3.f, 0.25f, 1.f / 6.f, 0.125f, 4.f, 1.5f, 0.75f, 0.375f, 2.f / 3.f };
inline const float LFODIV_BEATS[] = { 16.f, 8.f, 4.f, 2.f, 1.f, 0.5f, 1.f / 3.f, 0.25f, 3.f, 1.5f, 0.75f, 2.f / 3.f, 1.f / 6.f, 0.125f };
inline const float DLYDIV_BEATS[] = { 0.125f, 1.f / 6.f, 0.25f, 1.f / 3.f, 0.5f, 0.75f, 2.f / 3.f, 1.f, 1.5f, 2.f, 4.f, 0.375f, 4.f / 3.f, 3.f };

template <size_t N> inline float divBeats(const float (&tab)[N], float idx)
{
    int i = (int)idx; i = i < 0 ? 0 : (i >= (int)N ? (int)N - 1 : i);
    return tab[i];
}

// patch destinations (index into CH_PDST)
enum PatchDst { D_OFF, D_P1, D_P2, D_P3, D_PALL, D_FM, D_PW3, D_CUT, D_RES, D_VCA, D_L1, D_L2, D_L3, D_LN,
                D_VCODEC, D_VCFDEC, D_VCADEC, D_PAN, D_TEMPO, D_DRIVE, D_DLYMIX, D_NUM };

// X(id, name, kind, min, max, default, skewCentre, display, choices)
#define PRAG_PARAMS(X) \
 X(vcoDecay,     "VCO Decay",        Lin,   0, 1, 0.30f, 0, Time,  nullptr) \
 X(seqPitchMod,  "Seq Pitch Mod",    Choice,0, 2, 0,     0, Choice,CH_SEQPM) \
 X(vco1EgAmt,    "VCO 1 EG Amount",  Lin,  -1, 1, 0.0f,  0, Bip,   nullptr) \
 X(vco1Freq,     "VCO 1 Frequency",  Lin,   0, 1, 0.35f, 0, VcoHz, nullptr) \
 X(vco1Wave,     "VCO 1 Wave",       Choice,0, 1, 1,     0, Choice,CH_WAVE12) \
 X(vco1On,       "VCO 1 On",         Bool,  0, 1, 1,     0, OnOff, nullptr) \
 X(fmAmount,     "1-2 FM Amount",    Lin,   0, 1, 0.0f,  0, Pct,   nullptr) \
 X(fmRoute,      "FM Route",         Choice,0, 2, 0,     0, Choice,CH_FMROUTE) \
 X(hardSync,     "Hard Sync",        Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(vco2EgAmt,    "VCO 2 EG Amount",  Lin,  -1, 1, 0.0f,  0, Bip,   nullptr) \
 X(vco2Freq,     "VCO 2 Frequency",  Lin,   0, 1, 0.45f, 0, VcoHz, nullptr) \
 X(vco2Wave,     "VCO 2 Wave",       Choice,0, 1, 1,     0, Choice,CH_WAVE12) \
 X(vco2On,       "VCO 2 On",         Bool,  0, 1, 1,     0, OnOff, nullptr) \
 X(vco1Level,    "VCO 1 Level",      Lin,   0, 1, 0.8f,  0, Pct,   nullptr) \
 X(noiseLevel,   "Noise/Ext Level",  Lin,   0, 1, 0.0f,  0, Pct,   nullptr) \
 X(vco2Level,    "VCO 2 Level",      Lin,   0, 1, 0.0f,  0, Pct,   nullptr) \
 X(noiseOn,      "Noise On",         Bool,  0, 1, 1,     0, OnOff, nullptr) \
 X(vcfMode,      "VCF Mode",         Choice,0, 1, 0,     0, Choice,CH_VCF) \
 X(cutoff,       "Cutoff",           Skew, 20, 20000, 1200, 1000, Hz, nullptr) \
 X(resonance,    "Resonance",        Lin,   0, 1, 0.2f,  0, Pct,   nullptr) \
 X(vcaAttack,    "VCA EG Attack",    Choice,0, 1, 0,     0, Choice,CH_VCAATK) \
 X(volume,       "Volume",           Lin,   0, 1, 0.7f,  0, Pct,   nullptr) \
 X(vcfDecay,     "VCF Decay",        Lin,   0, 1, 0.35f, 0, Time,  nullptr) \
 X(vcfEgAmt,     "VCF EG Amount",    Lin,  -1, 1, 0.4f,  0, Bip,   nullptr) \
 X(noiseVcfMod,  "Noise/VCF Mod",    Lin,   0, 1, 0.0f,  0, Pct,   nullptr) \
 X(vcaDecay,     "VCA Decay",        Lin,   0, 1, 0.40f, 0, Time,  nullptr) \
 X(seqRun,       "Run/Stop",         Bool,  0, 1, 1,     0, OnOff, nullptr) \
 X(seqClock,     "Seq Clock",        Choice,0, 2, 1,     0, Choice,CH_CLOCK) \
 X(bpm,          "Internal BPM",     Lin,  20, 300, 120, 0, Bpm,   nullptr) \
 X(tempo,        "Tempo",            Lin,   0, 1, 0.5f,  0, Rate,  nullptr) \
 X(seqDiv,       "Seq Division",     Choice,0, 11, 4,     0, Choice,CH_SEQDIV) \
 X(seqLength,    "Seq Length",       Int,   1, 8, 8,     0, Int,   nullptr) \
 X(seqDirection, "Seq Direction",    Choice,0, 3, 0,     0, Choice,CH_DIR) \
 X(seqPitchRange,"Seq Pitch Range",  Lin,   1, 48, 24,   0, Semi,  nullptr) \
 X(seqQuantize,  "Seq Quantize",     Choice,0, 4, 0,     0, Choice,CH_QUANT) \
 X(swingOn,      "Swing On",         Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(swing,        "Swing",            Lin,   0, 1, 0.3f,  0, Pct,   nullptr) \
 X(seqPitch1, "Step 1 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch2, "Step 2 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch3, "Step 3 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch4, "Step 4 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch5, "Step 5 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch6, "Step 6 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch7, "Step 7 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqPitch8, "Step 8 Pitch", Lin, -1, 1, 0, 0, Bip, nullptr) \
 X(seqVel1, "Step 1 Velocity", Lin, 0, 1, 1.0f, 0, Pct, nullptr) \
 X(seqVel2, "Step 2 Velocity", Lin, 0, 1, 0.6f, 0, Pct, nullptr) \
 X(seqVel3, "Step 3 Velocity", Lin, 0, 1, 0.8f, 0, Pct, nullptr) \
 X(seqVel4, "Step 4 Velocity", Lin, 0, 1, 0.6f, 0, Pct, nullptr) \
 X(seqVel5, "Step 5 Velocity", Lin, 0, 1, 1.0f, 0, Pct, nullptr) \
 X(seqVel6, "Step 6 Velocity", Lin, 0, 1, 0.6f, 0, Pct, nullptr) \
 X(seqVel7, "Step 7 Velocity", Lin, 0, 1, 0.8f, 0, Pct, nullptr) \
 X(seqVel8, "Step 8 Velocity", Lin, 0, 1, 0.6f, 0, Pct, nullptr) \
 X(voices,       "Voices",           Int,   1, 5, 5,     0, Int,   nullptr) \
 X(midiMode,     "MIDI Mode",        Choice,0, 2, 0,     0, Choice,CH_MIDIMODE) \
 X(envMode,      "Env Mode",         Choice,0, 1, 0,     0, Choice,CH_ENVMODE) \
 X(bendRange,    "Bend Range",       Int,   0, 24, 2,    0, Int,   nullptr) \
 X(voiceSpread,  "Voice Spread",     Lin,   0, 1, 0.3f,  0, Pct,   nullptr) \
 X(midiOut,      "MIDI Out",         Bool,  0, 1, 1,     0, OnOff, nullptr) \
 X(midiOutCh,    "MIDI Out Channel", Int,   1, 16, 1,    0, Int,   nullptr) \
 X(extIn,        "Ext In Replaces Noise", Bool, 0, 1, 0, 0, OnOff, nullptr) \
 X(quality,      "Quality",          Choice,0, 1, 1,     0, Choice,CH_QUALITY) \
 X(vco3On,       "VCO 3 On",         Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(vco3Wave,     "VCO 3 Wave",       Choice,0, 6, 2,     0, Choice,CH_WAVE3) \
 X(vco3Track,    "VCO 3 Track",      Choice,0, 2, 0,     0, Choice,CH_TRACK) \
 X(vco3Octave,   "VCO 3 Octave",     Int,  -3, 3, 0,     0, Int,   nullptr) \
 X(vco3Semi,     "VCO 3 Semitone",   Int, -12, 12, 0,    0, Int,   nullptr) \
 X(vco3Fine,     "VCO 3 Fine",       Lin,-100, 100, 0,   0, Cents, nullptr) \
 X(vco3Pw,       "VCO 3 PW/Detune",  Lin, 0.05f, 0.95f, 0.5f, 0, Pct, nullptr) \
 X(vco3Level,    "VCO 3 Level",      Lin,   0, 1, 0.6f,  0, Pct,   nullptr) \
 X(vco3EgAmt,    "VCO 3 EG Amount",  Lin,  -1, 1, 0.0f,  0, Bip,   nullptr) \
 X(vco3FmSrc,    "VCO 3 FM Source",  Choice,0, 3, 0,     0, Choice,CH_FM3) \
 X(vco3FmAmt,    "VCO 3 FM Amount",  Lin,   0, 1, 0.0f,  0, Pct,   nullptr) \
 X(vco3Sync,     "VCO 3 Sync",       Choice,0, 2, 0,     0, Choice,CH_SYNC3) \
 X(vco3Ring,     "VCO 3 Ring Mod",   Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(noise2On,     "Noise 2 On",       Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(noise2Type,   "Noise 2 Type",     Choice,0, 4, 0,     0, Choice,CH_NOISE2) \
 X(noise2Filter, "Noise 2 Filter",   Choice,0, 2, 2,     0, Choice,CH_NFILT) \
 X(noise2Route,  "Noise 2 Route",    Choice,0, 1, 1,     0, Choice,CH_NROUTE) \
 X(noise2Level,  "Noise 2 Level",    Lin,   0, 1, 0.5f,  0, Pct,   nullptr) \
 X(noise2Decay,  "Noise 2 Decay",    Lin,   0, 1, 0.2f,  0, Time,  nullptr) \
 X(noise2Color,  "Noise 2 Color",    Skew,100, 18000, 6000, 2000, Hz, nullptr) \
 X(lfoShape,     "LFO Shape",        Choice,0, 4, 0,     0, Choice,CH_LFO) \
 X(lfoRate,      "LFO Rate",         Skew, 0.02f, 40, 2, 2, Hz,    nullptr) \
 X(lfoSync,      "LFO Sync",         Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(lfoDiv,       "LFO Division",     Choice,0, 13, 4,     0, Choice,CH_LFODIV) \
 X(patch1Src, "Patch 1 Source", Choice, 0, 14, 0, 0, Choice, CH_PSRC) \
 X(patch1Dst, "Patch 1 Dest",   Choice, 0, 20, 0, 0, Choice, CH_PDST) \
 X(patch1Amt, "Patch 1 Amount", Lin,   -1, 1, 0.5f, 0, Bip, nullptr) \
 X(patch2Src, "Patch 2 Source", Choice, 0, 14, 0, 0, Choice, CH_PSRC) \
 X(patch2Dst, "Patch 2 Dest",   Choice, 0, 20, 0, 0, Choice, CH_PDST) \
 X(patch2Amt, "Patch 2 Amount", Lin,   -1, 1, 0.5f, 0, Bip, nullptr) \
 X(patch3Src, "Patch 3 Source", Choice, 0, 14, 0, 0, Choice, CH_PSRC) \
 X(patch3Dst, "Patch 3 Dest",   Choice, 0, 20, 0, 0, Choice, CH_PDST) \
 X(patch3Amt, "Patch 3 Amount", Lin,   -1, 1, 0.5f, 0, Bip, nullptr) \
 X(patch4Src, "Patch 4 Source", Choice, 0, 14, 0, 0, Choice, CH_PSRC) \
 X(patch4Dst, "Patch 4 Dest",   Choice, 0, 20, 0, 0, Choice, CH_PDST) \
 X(patch4Amt, "Patch 4 Amount", Lin,   -1, 1, 0.5f, 0, Bip, nullptr) \
 X(distOn,       "Distortion On",    Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(distType,     "Distortion Type",  Choice,0, 4, 0,     0, Choice,CH_DIST) \
 X(distDrive,    "Dist Drive",       Lin,   0, 1, 0.4f,  0, Pct,   nullptr) \
 X(distTone,     "Dist Tone",        Skew,500, 18000, 8000, 3000, Hz, nullptr) \
 X(distBias,     "Dist Bias",        Lin,  -1, 1, 0.0f,  0, Bip,   nullptr) \
 X(distMix,      "Dist Mix",         Lin,   0, 1, 1.0f,  0, Pct,   nullptr) \
 X(distOut,      "Dist Output",      Lin, -24, 12, 0,    0, Db,    nullptr) \
 X(satOn,        "Saturation On",    Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(satType,      "Saturation Type",  Choice,0, 3, 0,     0, Choice,CH_SAT) \
 X(satDrive,     "Sat Drive",        Lin,   0, 1, 0.35f, 0, Pct,   nullptr) \
 X(satChar,      "Sat Character",    Lin,   0, 1, 0.5f,  0, Pct,   nullptr) \
 X(satMix,       "Sat Mix",          Lin,   0, 1, 1.0f,  0, Pct,   nullptr) \
 X(delayOn,      "Delay On",         Bool,  0, 1, 0,     0, OnOff, nullptr) \
 X(delayMode,    "Delay Mode",       Choice,0, 2, 0,     0, Choice,CH_DLY) \
 X(delaySync,    "Delay Sync",       Bool,  0, 1, 1,     0, OnOff, nullptr) \
 X(delayTime,    "Delay Time",       Skew,  1, 2000, 375, 300, Ms, nullptr) \
 X(delayDiv,     "Delay Division",   Choice,0, 13, 5,    0, Choice,CH_DLYDIV) \
 X(delayFeedback,"Delay Feedback",   Lin,   0, 1, 0.4f,  0, Pct,   nullptr) \
 X(delayMix,     "Delay Mix",        Lin,   0, 1, 0.25f, 0, Pct,   nullptr) \
 X(delayTone,    "Delay Tone",       Skew,500, 18000, 6000, 3000, Hz, nullptr) \
 X(delayWidth,   "Delay Width",      Lin,   0, 1, 0.7f,  0, Pct,   nullptr) \
 X(delayMod,     "Delay Mod",        Lin,   0, 1, 0.2f,  0, Pct,   nullptr) \
 X(outGain,      "Output",           Lin, -24, 6, 0,     0, Db,    nullptr)

enum PID : int
{
#define PRAG_ENUM(id, ...) P_##id,
    PRAG_PARAMS(PRAG_ENUM)
#undef PRAG_ENUM
    NUM_PARAMS
};

struct ParamDef
{
    const char* id; const char* name; Kind kind;
    float min, max, def, skewCentre; Disp disp; const char* const* choices;
};

inline const ParamDef kParams[NUM_PARAMS] = {
#define PRAG_DEF(id, name, k, mn, mx, df, sk, dp, ls) { #id, name, Kind::k, (float)(mn), (float)(mx), (float)(df), (float)(sk), Disp::dp, ls },
    PRAG_PARAMS(PRAG_DEF)
#undef PRAG_DEF
};

inline int findParam(const char* id)
{
    for (int i = 0; i < NUM_PARAMS; ++i)
        if (std::string(kParams[i].id) == id) return i;
    return -1;
}

inline int numChoices(const char* const* l) { int n = 0; while (l && l[n]) ++n; return n; }

// ---------------------------------------------------------------- shared mappings
inline float decayTime(float x)  { return 0.005f * std::pow(1600.f, x < 0 ? 0 : (x > 1 ? 1 : x)); } // 5 ms .. 8 s
inline float vcoHz(float x)      { return 8.f * std::exp2(x * 10.f); }                                 // 8 Hz .. 8.2 kHz
inline float tempoRate(float x)  { return 0.25f * std::exp2(x * 9.f); }                                // 0.25 .. 128 steps/s
inline float egCurve(float a)    { return a * std::fabs(a); }

inline std::string formatValue(int i, float v)
{
    char b[64];
    const ParamDef& d = kParams[i];
    switch (d.disp)
    {
        case Disp::Pct:   std::snprintf(b, sizeof b, "%d%%", (int)std::lround(v * 100)); break;
        case Disp::Bip:   std::snprintf(b, sizeof b, "%+d%%", (int)std::lround(v * 100)); break;
        case Disp::Time:  { float t = decayTime(v); if (t < 1) std::snprintf(b, sizeof b, "%d ms", (int)std::lround(t * 1000)); else std::snprintf(b, sizeof b, "%.2f s", t); } break;
        case Disp::VcoHz: { float f = vcoHz(v); if (f < 1000) std::snprintf(b, sizeof b, "%.1f Hz", f); else std::snprintf(b, sizeof b, "%.2f kHz", f / 1000); } break;
        case Disp::Hz:    if (v < 10) std::snprintf(b, sizeof b, "%.2f Hz", v); else if (v < 1000) std::snprintf(b, sizeof b, "%d Hz", (int)std::lround(v)); else std::snprintf(b, sizeof b, "%.1f kHz", v / 1000); break;
        case Disp::Semi:  std::snprintf(b, sizeof b, "%d st", (int)std::lround(v)); break;
        case Disp::Cents: std::snprintf(b, sizeof b, "%+d ct", (int)std::lround(v)); break;
        case Disp::Ms:    if (v < 1000) std::snprintf(b, sizeof b, "%d ms", (int)std::lround(v)); else std::snprintf(b, sizeof b, "%.2f s", v / 1000); break;
        case Disp::Db:    std::snprintf(b, sizeof b, "%+.1f dB", v); break;
        case Disp::Bpm:   std::snprintf(b, sizeof b, "%.1f BPM", v); break;
        case Disp::Rate:  { float r = tempoRate(v); std::snprintf(b, sizeof b, "%.0f BPM", r * 15.f); } break;
        case Disp::Choice:{ int n = numChoices(d.choices); int k = (int)std::lround(v); k = k < 0 ? 0 : (k >= n ? n - 1 : k); return d.choices[k]; }
        case Disp::OnOff: return v > 0.5f ? "On" : "Off";
        case Disp::Int:   std::snprintf(b, sizeof b, "%d", (int)std::lround(v)); break;
        case Disp::Plain:
        default:          std::snprintf(b, sizeof b, "%.2f", v); break;
    }
    return b;
}
} // namespace prag
