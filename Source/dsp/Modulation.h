#pragma once
#include "Params.h"
#include "TimeArchitect.h"

namespace ta
{
/** Beats per cycle of the shared division list. */
double divisionBeats (int index);
/** Periodic shape, 0..1. `cycle` selects the random value. */
double shapeValue (int shape, double phase, uint32_t cycle, uint32_t seed);

/** Song position in beats: follows the host while it plays, free-runs at the host tempo otherwise. */
struct BeatClock { double beats = 0; void update (const Transport& t, double fs) { if (t.valid && t.playing) beats = t.ppq; else beats += kCtl / fs * std::max (20.0, t.bpm) / 60.0; } };

class RhythmicMotion
{
public:
    void reset() { ph = 0; cyc = 0; out = 0.5; }
    void update (const float* v, double beats, double fs);
    double value() const { return out; }                      // 0..1
private: double ph = 0, out = 0.5; uint32_t cyc = 0;
};

class StepSequencer
{
public:
    void reset() { out = 0; origin = 0; cur = 0; lastReset = false; first = true; }
    void update (const float* v, double beats, double fs, bool trigger);
    double value() const { return out; } int step() const { return cur; }
private: double out = 0, origin = 0; int cur = 0; bool lastReset = false, first = true;
};

/** Sources -> destinations. Produces normalised offsets per parameter plus a few direct offsets. */
class ModMatrix
{
public:
    struct Direct { double timePos = 0, timeRate = 0, texture = 0; };
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset();
    void update (const float* v, const double* src, float* normOffset, Direct& d);
    static const std::vector<int>& targets (int dest);        // parameters driven by one destination
private: double fs = 48000, smooth[kNumRoutes] {};
};

struct Sources
{
    void reset() { for (auto& p : ph) p = 0; for (auto& c : cyc) c = 0; env = 0; rndPh = 0; rnd = target = 0.5; rng.seed (0xD1CEu); }
    void update (const float* v, double beats, double inputPeak, double midiCC, double seq, double motion, double fs);
    double value[kNumSources] {};
private: double ph[kNumLfos] {}, env = 0, rndPh = 0, rnd = 0.5, target = 0.5; uint32_t cyc[kNumLfos] {}; Rng rng;
};
} // namespace ta
