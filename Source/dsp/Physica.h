#pragma once
// PHYSICA: exciter -> modal resonator (24 modes) -> body -> dispersion -> dynamics -> character.
#include "Params.h"

namespace ta
{
class Physica
{
public:
    static constexpr int kModes = 24, kDisp = 12;
    void prepare (double fs);
    void reset();
    void update (const float* v, double resonanceScale);   // v: plain values, Ph:: order; scale comes from TIME ARCHITECT / macros
    void process (double* l, double* r, int n);
    bool active() const { return on || wet.v > 1e-5; }
private:
    void retune (int material, double f0, double stiff, double damping, double decay, double bright);
    double fs = 48000; bool on = false; int material = 0; float last[6] = { -1, -1, -1, -1, -1, -1 };
    float cr[kModes] {}, ci[kModes] {}, bg[2][kModes] {}, re[2][kModes] {}, im[2][kModes] {};
    SwitchFader matFade; Ramp wet, reso, exc, trans, body, disp, dyn, chr;
    OnePole hpE[2], toneLo[2], toneHi[2]; Biquad bodyF[2]; double apz[2][kDisp][2] {};
    double fast = 0, slow = 0, comp = 0, level = 0, aF = 0, aS = 0, aC = 0, aR = 0; DCBlock dc[2];
};

/** Resonant low-mid body, harmonic weight and low bloom on the wet bus, with a 100-500 Hz build-up controller. */
class BodyGenerator
{
public:
    static constexpr int kModes = 12;
    void prepare (double fs); void reset();
    void update (const float* v, double amount);           // v: P::BdOn..BdDecay
    void process (double* l, double* r, int n);
    double reduction() const { return redDb; }
private:
    double fs = 48000, cr[kModes] {}, ci[kModes] {}, w[kModes] {}, re[2][kModes] {}, im[2][kModes] {};
    OnePole lowA[2], lowB[2], bloomLp[2], wLp[2]; Biquad bandDet, cut[2]; Ramp gRes, gWeight, gBloom, gSat, gDry; double blEnv = 0, eBand = 0, eAll = 0, redDb = 0, aSlow = 0; int tick = 0;
    double lastDecay = -1, lastDens = -1;
};
} // namespace ta
