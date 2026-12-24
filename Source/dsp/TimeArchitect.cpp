#include "TimeArchitect.h"

namespace ta
{
double laneValue (double t, double start, double end, double intensity, int curve, double shape)
{
    if (end <= start) end = start + 0.02;
    double x = clampd ((t - start) / (end - start), 0, 1);
    switch (curve)
    {
        case 1: x = (std::exp (4 * x) - 1) / (std::exp (4.0) - 1); break;
        case 2: x = std::log1p (x * (std::exp (4.0) - 1)) / 4.0; break;
        case 3: { const double k = 9, a = 1 / (1 + std::exp (k * 0.5)), b = 1 / (1 + std::exp (-k * 0.5)); x = (1 / (1 + std::exp (-k * (x - 0.5))) - a) / (b - a); break; }
        case 4: x = x * x * (3 - 2 * x); break;
        case 5: x = std::pow (x, std::log (clampd (shape, 0.02, 0.98)) / std::log (0.5)); break;      // passes through (0.5, shape)
        default: break;
    }
    return x * intensity;
}
double fadeValue (double t, const float* f)
{
    if (f[Fd::On] < 0.5f || t < f[Fd::Start]) return 1.0;
    const double x = 1.0 - clampd ((t - f[Fd::Start]) / f[Fd::Release], 0, 1); return x * x * (3 - 2 * x);
}

void TimeArchitect::prepare (double sampleRate) { fs = sampleRate; reset(); }
void TimeArchitect::reset() { clock = now = 0; belowFor = 10; lastPos = -1; running = trig = lastManual = false; armed = snap = true; for (auto& e : value) for (auto& l : e) l = 1; }

void TimeArchitect::update (const float* v, const Transport& t, double peak, bool midi, bool fzEdge, double posMod, double rateMod)
{
    const double dt = kCtl / fs; trig = false;
    const int mode = (int) v[P::TaTrigger]; const bool on = v[P::TaOn] > 0.5f;
    const double unit = v[P::TaUnit] > 0.5f ? 60.0 / std::max (20.0, t.bpm) : 1.0;           // length of one timeline unit in seconds

    const double thr = dbToGain (v[P::TaThresh]); const bool above = peak > thr;
    if (above) { if (armed && belowFor >= v[P::TaRearm]) { if (mode == 0 || (mode == 2 && ! (t.valid && t.playing))) trig = true; armed = false; } belowFor = 0; }
    else { belowFor += dt; if (belowFor >= v[P::TaRearm]) armed = true; }
    const bool man = v[P::TaManual] > 0.5f; if (man && ! lastManual) trig = true;                          // Retrigger works in every mode
    lastManual = man;
    if ((mode == 1 && midi) || (mode == 4 && fzEdge)) trig = true;
    if (trig) { clock = 0; running = true; } else if (running) clock += dt * v[P::TaRate] * std::pow (2.0, rateMod * 2) / unit;

    const double pos = v[P::TaPos];
    if (lastPos >= 0 && std::abs (pos - lastPos) > 1e-3) { clock = pos; running = true; }
    lastPos = pos;
    if (mode == 2 && t.valid) { if (t.playing) clock = std::max (0.0, t.seconds * v[P::TaRate] / unit); }
    clock = std::min (clock, 600.0);
    now = std::max (0.0, (v[P::TaPlay] > 0.5f ? pos : clock) + posMod * 30.0);

    for (int e = 0; e < kNumEngines; ++e)
    {
        const double fd = fadeValue (now, v + P::fade (e, 0));
        for (int l = 0; l < kNumLanes; ++l)
        {
            double tgt = 1.0, sm = 0.05;
            if (on && l < lanesFor (e))
            {
                const float* p = v + P::lane (e, l, 0); sm = p[Ln::Smooth];
                if (p[Ln::On] > 0.5f) tgt = laneValue (now, p[Ln::Start], p[Ln::End], p[Ln::Intensity] * 0.01, (int) p[Ln::Curve], p[Ln::Shape] * 0.01) * fd;
            }
            double& x = value[e][l]; x = snap ? tgt : x + (tgt - x) * (1 - std::exp (-dt / std::max (0.02, sm)));
        }
    }
    snap = false;
}
} // namespace ta
