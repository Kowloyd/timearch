#pragma once
#include "Params.h"

namespace ta
{
/** Host transport snapshot for the start of a block. */
struct Transport { bool playing = false, valid = false; double seconds = 0, ppq = 0, bpm = 120; };

/** Pure function: value of one lane (0..1) at time t. The GUI draws with the same function the DSP uses. */
double laneValue (double t, double start, double end, double intensity, int curve, double shape);
double fadeValue (double t, const float* fade);

/** TIME ARCHITECT. The clock is measured from the selected trigger:
      Input Onset    : first signal above Threshold after at least Re-Arm seconds below it
      MIDI Note      : note-on
      Transport      : host song position (absolute, so every pass and every bounce is identical);
                       while the host is stopped it behaves like Input Onset
      Manual         : rising edge of Retrigger
      Freeze Capture : any Freeze switching on
    A change of Time Position moves the clock directly; lane outputs glide, so jumps never click. */
class TimeArchitect
{
public:
    void prepare (double fs); void reset();
    void update (const float* v, const Transport& t, double inputPeak, bool midiNote, bool freezeEdge, double posMod, double rateMod);
    const double* lanes (int engine) const { return value[engine]; }
    double time() const { return now; }
    void retrigger() { clock = 0; running = true; }
    bool triggeredThisTick() const { return trig; }
private:
    double fs = 48000, clock = 0, now = 0, belowFor = 10, lastPos = -1; bool running = false, trig = false, lastManual = false, armed = true, snap = true;
    double value[kNumEngines][kNumLanes] {};
};
} // namespace ta
