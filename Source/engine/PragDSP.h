// PRAG - DSP building blocks (no external dependencies)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace prag
{
constexpr float kPi  = 3.14159265358979f;
constexpr float k2Pi = 6.28318530717959f;

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToGain(float db) { return std::exp(db * 0.11512925f); }

// Pade tanh approximation, exact saturation at |x| >= 3
inline float fastTanh(float x)
{
    x = clampf(x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

inline float polyBlep(float t, float dt)
{
    if (t < dt)        { t /= dt;             return t + t - t * t - 1.f; }
    if (t > 1.f - dt)  { t = (t - 1.f) / dt;  return t * t + t + t + 1.f; }
    return 0.f;
}

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 1u; }
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (float)(next() >> 8) * (1.f / 16777216.f); }
    inline float bi()  { return uni() * 2.f - 1.f; }
};

struct OnePole
{
    float a = 1.f, y = 0.f;
    void setLP(float fc, float sr) { a = 1.f - std::exp(-k2Pi * clampf(fc, 1.f, 0.49f * sr) / sr); }
    inline float lp(float x) { y += a * (x - y); return y; }
    inline float hp(float x) { return x - lp(x); }
    void reset() { y = 0.f; }
};

struct DCBlock
{
    float x1 = 0, y1 = 0, R = 0.995f;
    void set(float sr) { R = 1.f - (k2Pi * 12.f / sr); }
    inline float process(float x) { float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

// Cytomic TPT state variable filter
struct SVF
{
    float g = 0, k = 1, a1 = 1, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set(float fc, float q, float sr)
    {
        g = std::tan(kPi * clampf(fc, 10.f, 0.49f * sr) / sr);
        k = 1.f / q; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void process(float v0, float& lp, float& bp, float& hp)
    {
        float v3 = v0 - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
    void reset() { ic1 = ic2 = 0; }
};

// Zero-delay-feedback 4-pole transistor ladder (Moog style) with LP and HP outputs
struct Ladder
{
    float s[4] = { 0, 0, 0, 0 };
    void reset() { s[0] = s[1] = s[2] = s[3] = 0; }

    inline float process(float x, float fc, float res, float sr, bool highPass)
    {
        const float g   = std::tan(kPi * fc / sr);
        const float G   = g / (1.f + g);
        const float inv = 1.f / (1.f + g);
        const float k   = res * 4.15f;
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float S = (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]) * inv;
        x *= (1.f + 0.45f * k);                       // passband loss compensation (drives harder, like the real thing)
        float u = (x - k * S) / (1.f + k * G4);
        u = fastTanh(u);
        float y = u, o[4];
        for (int i = 0; i < 4; ++i)
        {
            const float v  = (y - s[i]) * G;
            const float yy = v + s[i];
            s[i] = yy + v;
            y = yy; o[i] = yy;
        }
        if (! highPass) return y;
        return u - 4.f * o[0] + 6.f * o[1] - 4.f * o[2] + o[3];
    }
};

// Attack/decay envelope with exponential decay and optional hold (gated mode)
struct ADEnv
{
    enum St { Idle, Atk, Hold, Dec };
    St st = Idle; float v = 0, aInc = 1, dCoef = 0.999f; bool gated = false;

    void trigger(float atkSec, float sr, bool gate)
    {
        gated = gate;
        const float n = atkSec * sr;
        if (n < 1.f) { v = 1.f; st = gated ? Hold : Dec; return; }
        aInc = std::max((1.f - v) / n, 1e-6f);
        st = Atk;
    }
    void setDecay(float sec, float sr) { dCoef = std::exp(-6.9077553f / std::max(sec * sr, 1.f)); }
    void release() { if (st == Atk || st == Hold) st = Dec; }
    void kill() { st = Idle; v = 0; }
    bool idle() const { return st == Idle; }

    inline float process()
    {
        switch (st)
        {
            case Atk:  v += aInc; if (v >= 1.f) { v = 1.f; st = gated ? Hold : Dec; } break;
            case Hold: v = 1.f; break;
            case Dec:  v *= dCoef; if (v < 1e-5f) { v = 0; st = Idle; } break;
            case Idle:
            default: break;
        }
        return v;
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setLP(float fc, float q, float sr)
    {
        const float w = k2Pi * fc / sr, c = std::cos(w), al = std::sin(w) / (2.f * q), a0 = 1.f + al;
        b0 = (1.f - c) * 0.5f / a0; b1 = (1.f - c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
    }
    inline float process(float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

// 8th order Butterworth decimation filter (2x -> 1x). IIR: no added latency.
struct Decimator
{
    Biquad f[4];
    void prepare(float baseSr)
    {
        static const float q[4] = { 0.50979558f, 0.60134489f, 0.89997622f, 2.56291545f };
        for (int i = 0; i < 4; ++i) { f[i].setLP(0.42f * baseSr, q[i], 2.f * baseSr); f[i].reset(); }
    }
    inline float process(float x) { for (auto& b : f) x = b.process(x); return x; }
};

// Hermite interpolated read from circular buffer
inline float readHermite(const std::vector<float>& buf, int w, float delay)
{
    const int n = (int)buf.size();
    float rp = (float)w - delay;
    while (rp < 0) rp += (float)n;
    const int i1 = (int)rp; const float t = rp - (float)i1;
    const int i0 = (i1 - 1 + n) % n, i2 = (i1 + 1) % n, i3 = (i1 + 2) % n;
    const float y0 = buf[(size_t)i0], y1 = buf[(size_t)(i1 % n)], y2 = buf[(size_t)i2], y3 = buf[(size_t)i3];
    const float c0 = y1, c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + c0;
}
} // namespace prag
