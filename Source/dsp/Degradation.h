#pragma once
#include "Params.h"

namespace ta
{
/** TAPE / DIGITAL / BROKEN / DUST degradation with an envelope that deepens along the reverb tail. */
class Degradation
{
public:
    void prepare (double fs, uint32_t seed); void reset();
    void update (const float* v, double lane, double motion, bool onset);      // v in Dg:: order
    void process (double* l, double* r, int n);
    bool active() const { return on || wet.v > 1e-5; }
private:
    double fs = 48000; bool on = false; Rng rng; uint32_t seed = 1; DelayLine dl[2], gl[2]; Ramp wet, amt, sat, noise, tone, bitStep, delay;
    double wowPh = 0, flPh = 0, flPh2 = 0, tail = 0, srPh = 0, srInc = 1, hold[2] {}, dropG = 1, dropT = 1, level = 0, rel = 0, crk = 0, crackProb = 0, crkLp = 0; OnePole lp[2], nLp;
    double dropProb = 0, glProb = 0; int glLeft = 0, glLen = 1, glPos = 0; double glMix = 0, artifact = 0; int dropLeft = 0; bool started = false;
};
} // namespace ta
