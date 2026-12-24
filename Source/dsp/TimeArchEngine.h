#pragma once
// Complete TimeArch signal path. No JUCE, no allocation, no locks after prepare().
//   in -> input stage -> GLOBAL PHYSICA -> routing graph -> 3 branches (PHYSICA -> engine -> body lane -> degradation)
//      -> return mixer -> body generator -> master FX -> dry/wet -> output stage
#include "Degradation.h"
#include "Engines.h"
#include "MasterFX.h"
#include "Modulation.h"
#include "Physica.h"
#include "Routing.h"
#include "TimeArchitect.h"

namespace ta
{
/** Lock-free snapshot for the GUI. */
struct VisualState
{
    std::atomic<float> time { 0 }, inPeak { 0 }, outPeak { 0 }, gr { 0 }, motion { 0 }, morph { 0 };
    std::atomic<float> lanes[kNumEngines][kNumLanes] {}, enginePeak[kNumEngines] {}, source[kNumSources] {};
    std::atomic<int>   seqStep { 0 }, grains { 0 }, freezeBits { 0 }, activeBits { 0 }, rejectedBits { 0 }, recoveries { 0 };
};

class TimeArchEngine
{
public:
    TimeArchEngine();
    // --- setup (not real-time) ---
    void prepare (double sampleRate); void reset();
    // --- any thread ---
    void setPlain (int index, float value) { raw[(size_t) index].store (value, std::memory_order_relaxed); }
    float getPlain (int index) const { return raw[(size_t) index].load (std::memory_order_relaxed); }
    void beginStateChange() { hold.store (true, std::memory_order_release); }     // mutes the wet path, then holds parameters
    void endStateChange()   { hold.store (false, std::memory_order_release); }
    void storeMorph (int slot, const float* plain); void clearMorph (int slot); bool morphFilled (int slot) const { return filled[(size_t) slot].load(); }
    float morphValue (int slot, int index) const { return slots[(size_t) slot][(size_t) index].load (std::memory_order_relaxed); }
    // --- audio thread ---
    void setTransport (const Transport& t) { transport = t; }
    void noteOn (int note); void noteOff (int note); void controlChange (int cc, int value);
    void setBypassed (bool b) { bypassed = b; }
    void process (float* const* channels, int numChannels, int numSamples);
    double tailSeconds() const;
    VisualState vis;

private:
    struct Branch
    {
        enum State { Idle, Clearing, Running } state = Idle; double quiet = 0, peak = 0;
        Ramp gate, level, width, panL, panR, bypass, bodyCut; OnePole bodyLp[2]; Degradation deg; Physica phys; ReverbEngine* eng = nullptr;
        double out[2][kCtl] {}; bool sleeping = false;
    };
    void tick(); void chunk (double* l, double* r, int n); void readParameters (bool snap);
    double fs = 48000; int phase = 0; bool first = true, bypassed = false;
    std::vector<std::atomic<float>> raw; std::array<std::vector<std::atomic<float>>, kMorphSlots> slots; std::array<std::atomic<bool>, kMorphSlots> filled {}; std::atomic<bool> hold { false };
    std::vector<float> lastRaw, tgt, cur, lastN, eff, off; double smoothK = 0.1;
    AnalogEngine analog; DigitalEngine digital; ExperimentalEngine experimental; Branch br[kNumEngines];
    Physica globalPhys; BodyGenerator body; MasterFX fx; TimeArchitect time; RhythmicMotion motion; StepSequencer seq; ModMatrix matrix; Sources sources; BeatClock clock; Transport transport;
    RoutingGraph graph; Crossover xover; SwitchFader routeFade, presetFade; ModMatrix::Direct direct;
    Ramp inG, outG, dryG, wetG, trim, wetW, bypG, motionG, edgeG[3][3], inGn[3]; double inPeak = 0, outPeak = 0, midiCC = 0; bool midiNote = false, fxFull = false;
    bool midiFz[3] {}, fzState[3] {}, fzPrev[3] {}; double fzTimer[3] {};
};
} // namespace ta
