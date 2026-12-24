#pragma once
// Layered reverb network shared by all three engines.
//   EARLY BODY : multi-tap early reflections + short all-pass smear
//   DENSE CORE : 8-line FDN, short irregular loops, fast echo build-up
//   LONG TAIL  : 16-line FDN with in-loop all-passes (effective echo density ~32 lines)
// Stability: Hadamard feedback is orthogonal, all-passes are lossless, and every other element in the loop
// (decay gain, damping, low control, soft saturation, Lagrange interpolation) has magnitude <= 1.
#include "Common.h"

namespace ta
{
struct LayerParams { double level = 1, decay = 1, damp = 0, width = 1; };

struct NetParams
{
    double t60 = 3, size = 1, density = 0.7, diffusion = 0.7, damping = 0.4; // damping 0..1
    double lowMult = 0.9;          // T60 below ~200 Hz relative to mid
    double modMs = 0.2, modHz = 0.5, sat = 0;
    double earlyLate = 0.65, width = 1, bloom = 0, erTime = 0.05;
    bool   freeze = false;
    LayerParams early, core, tail;
};

/** Everything that defines the fixed topology of a space; changing it requires a SwitchFader. */
struct NetVoicing
{
    double coreMs = 23, tailMs = 47;       // shortest line of each FDN at size 1
    double spread = 2.4;                   // longest / shortest line
    double diffMs = 6;                     // input diffuser base length
    double erShape = 1.3;                  // >1: reflections get denser with time
    double erLevel = 1;
    uint32_t seed = 1;
};

template <int N>
class FDN
{
public:
    void prepare (double sampleRate, double maxMs)
    {
        fs = sampleRate; maxLen = maxMs * 0.001 * fs;
        for (int i = 0; i < N; ++i) { line[i].prepare ((int) maxLen + 64); ap[i].prepare ((int) (0.019 * fs) + 8); }
        reset();
    }
    void reset()
    {
        for (int i = 0; i < N; ++i) { line[i].clearNow(); ap[i].d.clearNow(); lp[i] = lo[i] = 0; ph[i] = (double) i / N; }
        started = false;
    }
    void beginClear() { for (int i = 0; i < N; ++i) { line[i].beginClear(); ap[i].d.beginClear(); lp[i] = lo[i] = 0; } started = false; }
    bool clearSome (int n) { bool all = true; for (int i = 0; i < N; ++i) { all &= line[i].clearSome (n); all &= ap[i].d.clearSome (n); } return all; }

    void setVoicing (double baseMs, double spread, uint32_t seed)
    {
        for (int i = 0; i < N; ++i)
        {
            // Exponentially spaced lengths with deterministic irregularity: avoids shared modes and static resonances.
            const double u = (i + 0.35 * (hash01 (seed * 131u + (uint32_t) i) - 0.5)) / (N - 1);
            baseLen[i] = baseMs * std::pow (spread, clampd (u, 0, 1)) * 0.001 * fs;
            ap[i].len = std::max (3, (int) ((3.1 + 13.0 * hash01 (seed * 733u + (uint32_t) i)) * 0.001 * fs) | 1);
            modRate[i] = 0.7 + 0.6 * hash01 (seed * 977u + (uint32_t) i);
            sgnIn[i] = hash01 (seed * 389u + (uint32_t) i) > 0.5 ? 1 : -1;
        }
        started = false;
    }

    void update (double t60, double t60Low, double damping, double size, double density, double modMs, double modHz, double satAmt, bool freeze)
    {
        frz.set (freeze ? 1.0 : 0.0);
        frz.inc = clampd (frz.inc, -1.0 / (0.03 * fs), 1.0 / (0.03 * fs));
        const double tHigh = t60 * lerp (1.0, 0.06, std::pow (damping, 0.8));
        const double cw = std::cos (2 * kPi * std::min (5000.0, fs * 0.4) / fs);
        double g2 = 0;
        for (int i = 0; i < N; ++i)
        {
            const double base = clampd (baseLen[i] * size, 32.0, maxLen);
            double target;
            if (freeze) target = std::round (base);
            else
            {
                ph[i] += modHz * modRate[i] * kCtl / fs; ph[i] -= std::floor (ph[i]);
                target = base + modMs * 0.001 * fs * (1.0 + std::sin (2 * kPi * ph[i])) + 2.0;
            }
            target = std::min (target, (double) line[i].capacity() - 4);
            if (! started) { cur[i] = target; dInc[i] = 0; }
            else
            {
                double step = (target - cur[i]) * glide;
                if (freeze && std::abs (target - cur[i]) < 0.02) { cur[i] = target; step = 0; }   // integer delay -> lossless loop
                dInc[i] = clampd (step, -0.25 * kCtl, 0.25 * kCtl) / kCtl;
            }
            const double L = base + ap[i].len;
            const double g = std::pow (10.0, -3.0 * L / (t60 * fs));
            const double gh = std::pow (10.0, -3.0 * L / (tHigh * fs)) / g;
            const double A = 1 - gh * gh, B = 1 - gh * gh * cw;
            const double a = A < 1e-9 ? 0.0 : (B - std::sqrt (std::max (0.0, B * B - A * A))) / A;
            const double c = 1.0 - std::min (1.0, std::pow (10.0, -3.0 * L / fs * (1.0 / t60Low - 1.0 / t60)));
            if (! started) { gain[i] = g; dampA[i] = a; lowC[i] = c; }
            gInc[i] = (g - gain[i]) / kCtl; aInc[i] = (a - dampA[i]) / kCtl; cInc[i] = (c - lowC[i]) / kCtl;
            g2 += g * g;
        }
        g2 /= N;
        // Partial energy compensation keeps loudness usable from 0.2 s to infinite decay.
        const double in = std::pow (std::max (1e-5, 1.0 - g2), 0.33) / std::sqrt ((double) N) * 2.0;
        if (! started) { inG.snap (in); k.snap (density * 0.62); sat.snap (satAmt); }
        inG.set (in); k.set (density * 0.62); sat.set (satAmt);
        lowA = std::exp (-2 * kPi * 200.0 / fs);
        started = true;
    }

    inline void process (double inL, double inR, double& outL, double& outR)
    {
        double x[N];
        const double f = clampd (frz.next(), 0, 1); frz.v = f;
        const double kk = k.next(), ig = inG.next() * (1.0 - f), sd = sat.next() * (1.0 - f);
        for (int i = 0; i < N; ++i) { cur[i] += dInc[i]; x[i] = line[i].readCubic (cur[i]); }
        for (int i = 0; i < N; ++i)
        {
            gain[i] += gInc[i]; dampA[i] += aInc[i]; lowC[i] += cInc[i];
            lp[i] = x[i] + dampA[i] * (lp[i] - x[i]);
            lo[i] = lp[i] + lowA * (lo[i] - lp[i]);
            double y = gain[i] * (lp[i] - lowC[i] * lo[i]);
            y = y / std::sqrt (1.0 + sd * sd * y * y);
            x[i] = y + f * (x[i] - y);
        }
        double l = 0, r = 0;
        for (int i = 0; i < N; ++i) x[i] = ap[i].process (x[i], kk);
        for (int i = 0; i < N; i += 2) { const double s = (i & 2) ? -1.0 : 1.0; l += s * x[i]; r += s * x[i + 1]; }
        // Fast Hadamard transform, normalised to be orthogonal.
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h << 1)
                for (int j = i; j < i + h; ++j) { const double a = x[j], b = x[j + h]; x[j] = a + b; x[j + h] = a - b; }
        const double norm = 1.0 / std::sqrt ((double) N);
        for (int i = 0; i < N; ++i)
            line[i].write (safeLimit (x[i] * norm + ig * sgnIn[i] * ((i & 1) ? inR : inL), 4.0, 4.0));
        outL = l * 0.5; outR = r * 0.5;
    }
    void setGlide (double seconds) { glide = 1.0 - std::exp (-kCtl / (seconds * fs)); }

private:
    double fs = 48000, maxLen = 1000, lowA = 0, glide = 0.01;
    DelayLine line[N]; Allpass ap[N];
    double baseLen[N] {}, cur[N] {}, dInc[N] {}, gain[N] {}, gInc[N] {}, dampA[N] {}, aInc[N] {}, lowC[N] {}, cInc[N] {}, lp[N] {}, lo[N] {}, ph[N] {}, modRate[N] {}, sgnIn[N] {};
    Ramp frz, inG, k, sat; bool started = false;
};

class EarlyReflections
{
public:
    static constexpr int kTaps = 24;
    void prepare (double sampleRate);
    void setVoicing (const NetVoicing& v);
    void update (double timeSec, double density, double diffusion, double decay, double dampHz);
    void process (double inL, double inR, double& l, double& r);
    void reset(); void beginClear(); bool clearSome (int n);
private:
    double fs = 48000; DelayLine dl[2]; Allpass ap[2][3]; OnePole damp[2];
    double pos[2][kTaps] {}, g0[2][kTaps] {}, d[2][kTaps] {}, dInc[2][kTaps] {}, g[2][kTaps] {}, gInc[2][kTaps] {};
    Ramp k; bool started = false;
};

class ReverbNetwork
{
public:
    void prepare (double fs);
    void setVoicing (const NetVoicing& v);             // call only while faded out
    void update (const NetParams& p);                  // once per control tick
    void process (const double* inL, const double* inR, double* outL, double* outR, int n);
    void reset(); void beginClear(); bool clearSome (int n);
private:
    double fs = 48000; NetVoicing voicing;
    EarlyReflections er; FDN<8> core; FDN<16> tail;
    static constexpr int kDiff = 6, kBloom = 4;
    Allpass diff[2][kDiff], blm[2][kBloom];
    Ramp bloomK, diffK, bloomMix, lvE, lvC, lvT, wE, wC, wT; bool started = false;
};
} // namespace ta
