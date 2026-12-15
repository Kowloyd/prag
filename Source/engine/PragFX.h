// PRAG - effects: Distortion, Saturation (Tube/Tape/Lo-Fi/Vinyl), Delay (Digital/Tape/Hybrid)
#pragma once
#include "PragDSP.h"

namespace prag
{
// ============================================================== DISTORTION
struct Distortion
{
    float sr = 96000; int type = 0;
    float drive = 0.4f, mix = 1, outG = 1, bias = 0;
    OnePole tone[2]; DCBlock dc[2];
    float held[2] = { 0, 0 }; float holdPh = 0;

    void prepare(float s) { sr = s; for (int c = 0; c < 2; ++c) { tone[c].reset(); dc[c].set(sr); dc[c].reset(); } }
    void set(int t, float d, float toneHz, float m, float outDb, float b, float s)
    {
        if (std::abs(s - sr) > 0.5f) prepare(s);
        type = t; drive = d; mix = m; outG = dbToGain(outDb); bias = b;
        tone[0].setLP(toneHz, sr); tone[1].setLP(toneHz, sr);
    }

    inline void process(float& l, float& r, float driveMod)
    {
        const float dr = clampf(drive + driveMod, 0.f, 1.f);
        bool hold = false;
        if (type == 4)
        {
            const float rateDiv = 1.f + dr * dr * 40.f;
            holdPh += 1.f / rateDiv;
            if (holdPh >= 1.f) { holdPh -= 1.f; hold = true; }
        }
        l = proc(0, l, dr, hold);
        r = proc(1, r, dr, hold);
    }

    inline float proc(int c, float x, float dr, bool newSample)
    {
        float y = 0;
        switch (type)
        {
            case 0: { const float g = dbToGain(dr * 36.f), b = bias * 0.6f;
                      y = (fastTanh(x * g + b) - fastTanh(b)) / (1.f + dr * 1.2f); } break;
            case 1: { const float g = dbToGain(6.f + dr * 42.f), b = bias * 0.8f;
                      auto f = [](float t) { return t > 0 ? 1.f - std::exp(-t) : -(1.f - std::exp(t)) * 0.7f; };
                      y = (f(x * g + b) - f(b)) * 0.7f; } break;
            case 2: { const float g = dbToGain(dr * 30.f), b = bias * 0.5f;
                      y = (clampf(x * g + b, -1.f, 1.f) - clampf(b, -1.f, 1.f)) * 0.75f; } break;
            case 3: { const float g = 1.f + dr * 12.f, b = bias * 0.5f;
                      y = (std::sin((x * g + b) * kPi * 0.5f) - std::sin(b * kPi * 0.5f)) * 0.75f; } break;
            case 4: { if (newSample) held[c] = x + bias * 0.05f;
                      const float q = std::exp2(15.f - dr * 12.f);
                      y = std::round(held[c] * q) / q; } break;
            default: y = x;
        }
        y = dc[c].process(tone[c].lp(y));
        return (x + mix * (y - x)) * outG;
    }
};

// ============================================================== SATURATION
struct Saturation
{
    float sr = 96000; int type = 0; float drive = 0.35f, ch = 0.5f, mix = 1;
    DCBlock dc[2]; OnePole bump[2], hf[2], pre[2], hp[2];
    std::vector<float> wow[2]; int ww = 0; float wowPh = 0, flPh = 0;
    float lofiHeld[2] = { 0, 0 }; float lofiPh = 0;
    float crackle = 0; Rng rng;

    void prepare(float s)
    {
        sr = s;
        for (int c = 0; c < 2; ++c)
        {
            wow[c].assign(8192, 0.f); dc[c].set(sr); dc[c].reset();
            bump[c].reset(); hf[c].reset(); pre[c].reset(); hp[c].reset();
        }
        ww = 0; rng.seed(1234);
    }
    void set(int t, float d, float c, float m, float s)
    {
        if (std::abs(s - sr) > 0.5f || wow[0].empty()) prepare(s);
        type = t; drive = d; ch = c; mix = m;
        for (int k = 0; k < 2; ++k)
        {
            bump[k].setLP(90.f, sr);
            hp[k].setLP(type == 3 ? 35.f : 20.f, sr);
            if (type == 1) hf[k].setLP(17000.f - ch * 10000.f, sr);
            else if (type == 3) hf[k].setLP(12000.f - ch * 5000.f, sr);
            else if (type == 2) hf[k].setLP(std::max(1800.f, (24000.f * (1.f - ch) * (1.f - ch) + 3000.f) * 0.45f), sr);
            else hf[k].setLP(16000.f, sr);
        }
    }

    inline void process(float& l, float& r, float driveMod)
    {
        const float dr = clampf(drive + driveMod, 0.f, 1.f);
        bool lofiNew = false;
        if (type == 2)
        {
            const float target = 24000.f * (1.f - ch) * (1.f - ch) + 3000.f;
            lofiPh += target / sr;
            if (lofiPh >= 1.f) { lofiPh -= 1.f; lofiNew = true; }
        }
        float crack = 0, hiss = 0;
        if (type == 3)
        {
            if (rng.uni() < (0.5f + ch * 14.f) / sr) crackle = rng.bi() * (0.15f + 0.35f * rng.uni());
            else crackle *= 0.55f;
            crack = crackle * ch; hiss = rng.bi() * 0.004f * ch;
        }
        l = proc(0, l, dr, lofiNew, crack, hiss);
        r = proc(1, r, dr, lofiNew, crack, hiss);

        // wow & flutter (tape / vinyl) applied to whole signal
        if (type == 1 || type == 3)
        {
            const float wf = type == 1 ? 0.7f : 0.55f;
            wowPh += wf / sr; if (wowPh >= 1) wowPh -= 1;
            flPh += 9.f / sr; if (flPh >= 1) flPh -= 1;
            const float depth = type == 1 ? ch * 0.0011f : ch * 0.0016f;
            const float fl    = type == 1 ? ch * 0.00012f : 0.f;
            const float dSec  = 0.004f + depth * std::sin(k2Pi * wowPh) + fl * std::sin(k2Pi * flPh);
            wow[0][(size_t)ww] = l; wow[1][(size_t)ww] = r;
            ww = (ww + 1) % (int)wow[0].size();
            l = readHermite(wow[0], ww, dSec * sr);
            r = readHermite(wow[1], ww, dSec * sr);
        }
    }

    inline float proc(int c, float x, float dr, bool lofiNew, float crack, float hiss)
    {
        float y = x;
        switch (type)
        {
            case 0: { const float g = dbToGain(dr * 24.f); float t = x * g; t += ch * 0.35f * t * t;
                      y = dc[c].process(fastTanh(t)) / (1.f + dr * 1.5f); } break;
            case 1: { const float g = dbToGain(dr * 18.f); const float t = x * g;
                      y = 1.25f * t / (1.f + std::fabs(t));
                      y += 0.35f * ch * bump[c].lp(y);
                      y = hf[c].lp(y) / (1.f + dr * 0.8f); } break;
            case 2: { const float g = dbToGain(dr * 12.f);
                      const float in = hf[c].lp(fastTanh(x * g));
                      if (lofiNew) { const float q = std::exp2(12.f - ch * 8.f); lofiHeld[c] = std::round(in * q) / q; }
                      y = lofiHeld[c]; } break;
            case 3: { const float g = dbToGain(dr * 12.f);
                      y = fastTanh(x * g) / (1.f + dr * 0.5f);
                      y = hf[c].lp(y); y = y - hp[c].lp(y);
                      y += crack + hiss; } break;
            default: break;
        }
        return x + mix * (y - x);
    }
};

// ============================================================== DELAY
struct StereoDelay
{
    float sr = 48000; int mode = 0;
    float fb = 0.4f, mix = 0.25f, width = 0.7f, mod = 0.2f, toneHz = 6000;
    float targetSamples = 1000, cur[2] = { 1000, 1000 };
    std::vector<float> buf[2]; int w = 0;
    OnePole lp[2], hpf[2]; float ap[2][2] = { { 0, 0 }, { 0, 0 } };
    std::vector<float> apBuf[2][2]; int apW[2][2] = { { 0, 0 }, { 0, 0 } };
    float wowPh = 0, flPh = 0, chPh = 0;

    void prepare(float s)
    {
        sr = s;
        const size_t n = (size_t)(sr * 4.5f) + 8;
        for (int c = 0; c < 2; ++c)
        {
            buf[c].assign(n, 0.f); lp[c].reset(); hpf[c].reset();
            apBuf[c][0].assign(size_t(0.0071f * sr) + 1, 0.f);
            apBuf[c][1].assign(size_t(0.0113f * sr) + 1, 0.f);
            apW[c][0] = apW[c][1] = 0;
        }
        w = 0;
    }
    void clear() { for (auto& b : buf) std::fill(b.begin(), b.end(), 0.f); }

    void set(int m, float timeSec, float f, float mx, float tone, float wd, float md)
    {
        if (m != mode) { cur[0] = cur[1] = targetSamples; }
        mode = m; fb = f; mix = mx; toneHz = tone; width = wd; mod = md;
        targetSamples = clampf(timeSec * sr, 4.f, (float)buf[0].size() - 8.f);
        for (int c = 0; c < 2; ++c)
        {
            lp[c].setLP(mode == 1 ? std::min(toneHz, 9000.f) : toneHz, sr);
            hpf[c].setLP(mode == 0 ? 30.f : 110.f, sr);
        }
    }

    inline float allpass(int c, int k, float x)
    {
        auto& b = apBuf[c][k]; int& wi = apW[c][k];
        const float g = 0.55f;
        const float d = b[(size_t)wi];
        const float y = -g * x + d;
        b[(size_t)wi] = x + g * y;
        wi = (wi + 1) % (int)b.size();
        return y;
    }

    inline void process(float& l, float& r, float mixMod)
    {
        const float slew = mode == 1 ? 0.00025f : 0.004f;
        const float tR = targetSamples * (mode == 1 ? (1.f + 0.06f * width) : 1.f);
        cur[0] += (targetSamples - cur[0]) * slew;
        cur[1] += (tR - cur[1]) * slew;

        wowPh += 0.55f / sr; if (wowPh >= 1) wowPh -= 1;
        flPh  += 6.3f / sr;  if (flPh >= 1) flPh -= 1;
        chPh  += 0.3f / sr;  if (chPh >= 1) chPh -= 1;
        float m = 0;
        if (mode == 1)      m = mod * (0.0035f * sr * std::sin(k2Pi * wowPh) + 0.0004f * sr * std::sin(k2Pi * flPh));
        else if (mode == 2) m = mod * 0.0018f * sr * std::sin(k2Pi * wowPh);
        else                m = mod * 0.0012f * sr * std::sin(k2Pi * chPh);

        const int n = (int)buf[0].size();
        float yL, yR;
        if (mode == 1) // tape: one tape loop, two playback heads
        {
            yL = readHermite(buf[0], w, std::max(3.f, cur[0] + m));
            yR = readHermite(buf[0], w, std::max(3.f, cur[1] + m * 0.9f));
        }
        else
        {
            yL = readHermite(buf[0], w, std::max(3.f, cur[0] + m));
            yR = readHermite(buf[1], w, std::max(3.f, cur[1] - m));
        }

        const float mono = 0.5f * (l + r);
        if (mode == 0) // digital stereo ping-pong
        {
            const float p = width, f = std::min(fb, 0.98f);
            const float fL = lp[0].lp(yL), fR = lp[1].lp(yR);
            const float fl = fL - hpf[0].lp(fL), fr = fR - hpf[1].lp(fR);
            buf[0][(size_t)w] = (l * (1.f - p) + mono * p) + f * ((1.f - p) * fl + p * fr);
            buf[1][(size_t)w] = r * (1.f - p) + f * ((1.f - p) * fr + p * fl);
        }
        else if (mode == 1) // tape: saturating loop, darkening each pass, can self-oscillate gently
        {
            const float f = fb * 1.08f;
            float y = 0.5f * (yL + yR);
            y = lp[0].lp(y); y = y - hpf[0].lp(y);
            buf[0][(size_t)w] = fastTanh(mono + f * y * 1.1f) * 0.92f;
            buf[1][(size_t)w] = 0;
        }
        else // hybrid: clean digital first repeat, tape-like degrading + diffused feedback, ping-pong
        {
            const float p = width, f = std::min(fb * 1.02f, 1.f);
            float fL = lp[0].lp(yL), fR = lp[1].lp(yR);
            fL = fL - hpf[0].lp(fL); fR = fR - hpf[1].lp(fR);
            fL = allpass(0, 1, allpass(0, 0, fastTanh(fL * 1.2f) * 0.85f));
            fR = allpass(1, 1, allpass(1, 0, fastTanh(fR * 1.2f) * 0.85f));
            buf[0][(size_t)w] = (l * (1.f - p) + mono * p) + f * ((1.f - p) * fL + p * fR);
            buf[1][(size_t)w] = r * (1.f - p) + f * ((1.f - p) * fR + p * fL);
        }
        w = (w + 1) % n;

        const float mx = clampf(mix + mixMod, 0.f, 1.f);
        l = l * (1.f - mx * 0.5f) + yL * mx;
        r = r * (1.f - mx * 0.5f) + yR * mx;
    }
};
} // namespace prag
