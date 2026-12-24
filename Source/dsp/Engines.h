#pragma once
// The three reverb engines. Each owns all of its state; none knows about the others.
#include "Granular.h"
#include "Params.h"
#include "ReverbNetwork.h"
#include "Spectral.h"

namespace ta
{
/** Per-tick context delivered to an engine: effective (modulated) values plus macro and timeline state. */
struct EngineContext
{
    const float* v = nullptr;                              // all parameters, plain values
    double mass = 0, density = 0, depth = 0, width = 0;    // macros, -1..1, 0 = neutral
    double bloom = 0.25;                                   // 0..1
    double lane[kNumLanes] = { 1, 1, 1, 1, 1, 1 };         // TIME ARCHITECT values for this engine
    double filterMod = 0, sizeMod = 0, widthMod = 0;       // RHYTHMIC MOTION
    bool   fzReverb = false, fzGrain = false, fzSpectral = false;
};

/** Pre-delay with click-free glide. */
struct PreDelay
{
    DelayLine d[2]; double cur = 2, inc = 0; bool started = false;
    void prepare (double fs) { for (auto& x : d) x.prepare ((int) (0.4 * fs)); started = false; }
    void update (double samples) { samples = std::max (2.0, samples); if (! started) { cur = samples; started = true; } inc = clampd ((samples - cur) * 0.05, -16, 16) / kCtl; }
    void process (double& l, double& r) { d[0].write (l); d[1].write (r); cur += inc; l = d[0].readLin (cur); r = d[1].readLin (cur); }
    void reset() { for (auto& x : d) x.clearNow(); started = false; }
    void beginClear() { for (auto& x : d) x.beginClear(); started = false; }
    bool clearSome (int n) { bool a = d[0].clearSome (n); return d[1].clearSome (n) && a; }
};

class ReverbEngine
{
public:
    virtual ~ReverbEngine() = default;
    virtual void prepare (double fs) = 0;
    virtual void update (const EngineContext&) = 0;                      // once per control tick
    virtual void process (double* l, double* r, int n) = 0;              // in place: input -> wet
    virtual void reset() = 0;
    virtual void beginClear() = 0;
    virtual bool clearSome (int n) = 0;
};

/** Dispersive spring tank: two springs per channel, each a chain of stretched all-passes in a damped feedback loop. */
class SpringTank
{
public:
    static constexpr int kSprings = 4, kStages = 44;
    void prepare (double fs); void reset(); void beginClear(); bool clearSome (int n);
    void update (double t60, double size, double damping, double diffusion, double modDepth, double modHz);
    void process (double inL, double inR, double& l, double& r);
private:
    double fs = 48000; int str = 5, ringPos = 0; DelayLine dl[kSprings]; std::vector<double> apx, apy; double lp[kSprings] {}, lp2[kSprings] {}, hp[kSprings] {}, cur[kSprings] {}, inc[kSprings] {}, ph[kSprings] {};
    Ramp fb, a, co; bool started = false;
};

/** One complete space of the analog engine; its algorithm is fixed while it sounds. */
class AnalogVoice
{
public:
    void prepare (double fs); void update (const EngineContext&); void process (double* l, double* r, int n);
    void reset(); void beginClear(); bool clearSome (int n);
    void select (int algorithm); static int wanted (const float* v) { return (int) v[P::AnAlgo]; }
private:
    static constexpr int kDisp = 28;
    double fs = 48000; int algo = 0; PreDelay pre; ReverbNetwork net; SpringTank spring;
    double disp[2][kDisp][2] {}; Ramp drive, warm, dark; OnePole lo[2], hi[2]; DCBlock dc[2]; double tl[kCtl] {}, tr[kCtl] {}, sl[kCtl] {}, sr[kCtl] {};
};

/** One complete space of the digital engine. */
class DigitalVoice
{
public:
    void prepare (double fs); void update (const EngineContext&); void process (double* l, double* r, int n);
    void reset(); void beginClear(); bool clearSome (int n);
    void select (int character); static int wanted (const float* v) { return (int) v[P::DgChar]; }
private:
    double fs = 48000; int chr = 1; PreDelay pre; ReverbNetwork net; Allpass deco[2][3]; Ramp decoAmt; DCBlock dc[2]; double tl[kCtl] {}, tr[kCtl] {};
};

/** Changes algorithm without cutting the sound: the new space takes over the input while the old one rings out ("spillover").
    The second voice costs CPU only during that time. */
template <class Voice>
class SpilloverEngine : public ReverbEngine
{
public:
    void prepare (double sampleRate) override { fs = sampleRate; for (auto& x : s) x.v.prepare (fs); reset(); }
    void reset() override { for (auto& x : s) { x.v.reset(); x.st = Clean; x.in.snap (0); x.out = 1; x.sel = -1; } act = 0; }
    void beginClear() override { for (auto& x : s) { x.v.beginClear(); x.st = Clean; x.in.snap (0); x.sel = -1; } }
    bool clearSome (int n) override { bool a = s[0].v.clearSome (n); return s[1].v.clearSome (n) && a; }
    void update (const EngineContext& c) override
    {
        const int want = Voice::wanted (c.v);
        if (s[act].sel < 0) { s[act].sel = want; s[act].v.select (want); s[act].st = Live; s[act].out = 1; }
        else if (want != s[act].sel)
        {
            Slot& o = s[1 - act];
            if (o.st == Clean) { o.sel = want; o.v.select (want); o.st = Live; o.out = 1; o.in.snap (0); s[act].st = Ring; act = 1 - act; }
            else if (o.st == Ring) o.st = Kill;
        }
        for (int i = 0; i < 2; ++i)
        {
            Slot& x = s[i];
            if (x.st == Kill && x.out <= 0) { x.v.beginClear(); x.st = Clearing; }
            if (x.st == Ring && (x.out <= 0 || x.peak < 1e-6)) { x.v.beginClear(); x.st = Clearing; }
            if (x.st == Clearing && x.v.clearSome (1024)) x.st = Clean;
            x.in.set (i == act ? 1 : 0); x.in.inc = clampd (x.in.inc, -1 / (0.02 * fs), 1 / (0.02 * fs));
            if (x.st == Live || x.st == Ring || x.st == Kill) x.v.update (c);
        }
    }
    void process (double* L, double* R, int n) override
    {
        double il[kCtl], ir[kCtl]; for (int i = 0; i < n; ++i) { il[i] = L[i]; ir[i] = R[i]; L[i] = R[i] = 0; }
        for (auto& x : s)
        {
            if (x.st == Clean || x.st == Clearing) continue;
            double a[kCtl], b[kCtl]; const double dec = x.st == Kill ? 1 / (0.03 * fs) : x.st == Ring ? 1 / (8.0 * fs) : 0;
            for (int i = 0; i < n; ++i) { const double g = x.in.next(); a[i] = il[i] * g; b[i] = ir[i] * g; }
            x.v.process (a, b, n); x.peak *= 0.9995;
            for (int i = 0; i < n; ++i) { x.peak = std::max (x.peak, std::max (std::abs (a[i]), std::abs (b[i]))); x.out = std::max (0.0, x.out - dec); L[i] += a[i] * x.out; R[i] += b[i] * x.out; }
        }
    }
private:
    enum State { Clean, Live, Ring, Kill, Clearing };
    struct Slot { Voice v; State st = Clean; Ramp in; double out = 1, peak = 1; int sel = -1; } s[2];
    double fs = 48000; int act = 0;
};
using AnalogEngine = SpilloverEngine<AnalogVoice>;
using DigitalEngine = SpilloverEngine<DigitalVoice>;

class ExperimentalEngine : public ReverbEngine
{
public:
    void prepare (double) override; void update (const EngineContext&) override; void process (double*, double*, int) override;
    void reset() override; void beginClear() override; bool clearSome (int) override;
    Granular& granular() { return grain; } Spectral& spectral() { return spec; }
private:
    double fs = 48000; PreDelay pre; ReverbNetwork net; Granular grain; Spectral spec;
    DelayLine fbk[2], revBuf[2], driftDl[2]; Allpass blur[2][4]; OnePole fbHp[2];
    Ramp gF, gG, gS, inject, revMix, blurMix, loop; double revPh = 0, driftPh = 0, varV = 0, varT = 0, driftCur = 4, driftInc = 0; DCBlock dc[2]; Rng rng;
    double il[kCtl] {}, ir[kCtl] {}, fl[kCtl] {}, fr[kCtl] {}, gl[kCtl] {}, gr[kCtl] {}, sl[kCtl] {}, sr[kCtl] {}, tl[kCtl] {}, tr[kCtl] {};
};
} // namespace ta
