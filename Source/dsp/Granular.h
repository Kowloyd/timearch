#pragma once
#include "Common.h"

namespace ta
{
struct GrainParams
{
    double sizeMs = 120, density = 20, scatter = 0.3, position = 0.1, pitch = 0, pitchRnd = 0, revProb = 0.5, feedback = 0.2, spread = 0.7, bufferSec = 6;
    int reverse = 0, direction = 0; bool freeze = false;
    double stretch = 0, warp = 0, timeScatter = 0, drift = 0;      // TIME MANIPULATION acts on the grain play head
};

class Granular
{
public:
    static constexpr int kVoices = 64;
    void prepare (double fs);
    void update (const GrainParams& p);
    void process (const double* inL, const double* inR, double* outL, double* outR, int n);
    void reset(); void beginClear(); bool clearSome (int n);
    int activeGrains() const { return numActive; }
private:
    struct Voice { bool on = false; double pos = 0, inc = 1; float ph = 0, phInc = 0, gl = 0, gr = 0; };
    void spawn();
    float at (int c, int64_t i) const { return buf[c][(size_t) (i & mask)]; }
    double fs = 48000; std::vector<float> buf[2]; int64_t mask = 0, W = 0; size_t clearPos = 0;
    GrainParams p; Voice v[kVoices]; std::array<float, 1026> win {}; Rng rng;
    double countdown = 0, headDelay = 0, warpPh = 0, segTimer = 0, segOffset = 0, driftV = 0, driftT = 0, fbL = 0, fbR = 0; Ramp recGain, fb; bool alt = false; int numActive = 0; DCBlock dc[2];
};
} // namespace ta
