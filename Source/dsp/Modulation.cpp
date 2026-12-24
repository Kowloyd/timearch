#include "Modulation.h"

namespace ta
{
double divisionBeats (int i) { static const double b[] = { 4, 2, 1, 0.5, 0.25, 0.125, 1.0 / 3, 1.0 / 6, 0.75, 0.375 }; return b[std::clamp (i, 0, 9)]; }
double shapeValue (int s, double p, uint32_t cycle, uint32_t seed)
{
    switch (s)
    {
        case 0: return 0.5 - 0.5 * std::cos (2 * kPi * p);
        case 1: return p < 0.5 ? 2 * p : 2 - 2 * p;
        case 2: return p;
        case 3: return 1 - p;
        case 4: return p < 0.5 ? 1 : 0;
        default: return hash01 (cycle * 31u + seed);
    }
}
static double swung (double p, double swing) { const double m = 0.5 + 0.25 * swing; return p < m ? 0.5 * p / m : 0.5 + 0.5 * (p - m) / (1 - m); }

void RhythmicMotion::update (const float* v, double beats, double fs)
{
    double p;
    if (v[P::RmSync] > 0.5f) { const double c = beats / divisionBeats ((int) v[P::RmDiv]); cyc = (uint32_t) (int64_t) std::floor (c); p = c - std::floor (c); ph = p; }
    else { ph += v[P::RmRate] * kCtl / fs; if (ph >= 1) { ph -= std::floor (ph); ++cyc; } p = ph; }
    // Swing delays every second cycle by bending a two-cycle phase.
    const double two = swung (((cyc & 1) + p) * 0.5, v[P::RmSwing] * 0.01) * 2; p = two - std::floor (std::min (two, 1.999));
    p += v[P::RmPhase] / 360.0; const uint32_t extra = (uint32_t) std::floor (p); p -= std::floor (p);
    const double t = shapeValue ((int) v[P::RmShape], p, cyc + extra, 5u), tau = 0.001 + 0.15 * std::pow (v[P::RmSmooth] * 0.01, 2);
    out += (t - out) * (1 - std::exp (-kCtl / (tau * fs)));
}

void StepSequencer::update (const float* v, double beats, double fs, bool trigger)
{
    const bool rs = v[P::SqReset] > 0.5f; if ((rs && ! lastReset) || (trigger && v[P::SqRetrig] > 0.5f)) origin = beats;
    if (first) { first = false; if (v[P::SqRetrig] > 0.5f) origin = beats; }
    lastReset = rs; if (beats < origin) origin = 0;
    const double sb = divisionBeats ((int) v[P::SqDiv]); double c = (beats - origin) / sb;
    const double pair = c / 2; c = 2 * (std::floor (pair) + swung (pair - std::floor (pair), v[P::SqSwing] * 0.01));
    int64_t n = (int64_t) std::floor (c); double fr = c - (double) n; const double hum = v[P::SqHuman] * 0.01;
    const double late = 0.35 * hum * hash01 ((uint32_t) n * 7u + 3u); if (fr < late) { --n; fr = 1; } else fr = (fr - late) / (1 - late);     // humanised timing
    if (n < 0) n = 0;
    const int len = std::clamp ((int) std::lround (v[P::SqLen]), 1, kNumSteps);
    switch ((int) v[P::SqMode])
    {
        case 1: cur = len - 1 - (int) (n % len); break;
        case 2: { const int per = std::max (1, 2 * len - 2), q = (int) (n % per); cur = q < len ? q : per - q; break; }
        case 3: cur = (int) (hash32 ((uint32_t) n * 13u + 11u) % (uint32_t) len); break;
        default: cur = (int) (n % len); break;
    }
    const float* s = v + P::step (cur, 0);
    const bool fire = s[St::On] > 0.5f && hash01 ((uint32_t) n * 101u + 17u) * 100.0 < s[St::Prob];            // position-based dice: identical on every pass
    double t = fire && fr <= s[St::Length] * 0.01 ? s[St::Value] * 0.01 : 0.0;
    t = clampd (t * (1.0 + 0.4 * hum * (hash01 ((uint32_t) n * 23u + 29u) * 2 - 1)), 0, 1);
    const double tau = 0.001 + 0.25 * std::pow (s[St::Smooth] * 0.01, 2);
    out += (t - out) * (1 - std::exp (-kCtl / (tau * fs)));
}

void Sources::update (const float* v, double beats, double peak, double cc, double seq, double motion, double fs)
{
    for (int i = 0; i < kNumLfos; ++i)
    {
        const float* l = v + P::lfo (i, 0);
        if (l[Lf::Sync] > 0.5f) { const double c = beats / (4 * divisionBeats ((int) l[Lf::Div])); cyc[i] = (uint32_t) (int64_t) std::floor (c); ph[i] = c - std::floor (c); }  // synced LFOs run four divisions per cycle
        else { ph[i] += l[Lf::Rate] * kCtl / fs; if (ph[i] >= 1) { ph[i] -= std::floor (ph[i]); ++cyc[i]; } }
        value[MsLfo1 + i] = shapeValue ((int) l[Lf::Shape], ph[i], cyc[i], 100u + (uint32_t) i);
    }
    const double t = std::min (1.0, peak * 1.5), ms = t > env ? v[P::EnvAtk] : v[P::EnvRel]; env += (t - env) * (1 - std::exp (-kCtl / (ms * 0.001 * fs)));
    rndPh += v[P::RndRate] * kCtl / fs; if (rndPh >= 1) { rndPh -= std::floor (rndPh); target = rng.uni(); }
    rnd += (target - rnd) * (1 - std::exp (-kCtl * v[P::RndRate] * 4 / fs));
    value[MsSeq] = seq; value[MsEnv] = env; value[MsRandom] = rnd; value[MsManual] = v[P::Manual] * 0.01; value[MsMidi] = cc; value[MsRhythm] = motion;
}

const std::vector<int>& ModMatrix::targets (int dest)
{
    using V = std::vector<int>;
    static const std::array<V, kNumDests> t = [] {
        std::array<V, kNumDests> a;
        a[MdDecay] = { P::AnDecay, P::DgDecay, P::ExDecay }; a[MdSize] = { P::AnSize, P::DgSize, P::ExSize }; a[MdDamping] = { P::AnDamp, P::DgDamp, P::ExDamp };
        a[MdDiffusion] = { P::AnDiff, P::DgDiff, P::ExDiff }; a[MdWidth] = { P::AnWidth, P::DgWidth, P::ExWidth }; a[MdGrainSize] = { P::GrSize }; a[MdScatter] = { P::GrScatter };
        a[MdPitch] = { P::GrPitch }; a[MdBlur] = { P::SpBlur }; a[MdFeedback] = { P::GrFb, P::SpFb }; a[MdDegrade] = { P::deg (0, Dg::Amount), P::deg (1, Dg::Amount), P::deg (2, Dg::Amount) };
        a[MdMix] = { P::Mix }; a[MdDensity] = { P::AnDensity, P::DgDensity, P::ExDensity, P::GrDensity }; a[MdFzPosition] = { P::GrPos }; a[MdMass] = { P::Mass }; a[MdBody] = { P::Body };
        a[MdBloom] = { P::Bloom }; a[MdDepth] = { P::Depth }; a[MdGrainMix] = { P::GrMix }; a[MdSpecMix] = { P::SpMix }; a[MdSpecShift] = { P::SpShift }; a[MdMorph] = { P::MorphPos };
        a[MdFzTexture] = { P::SpBlur, P::GrSpread, P::SpDensity };
        a[MdResonance] = { P::phys (0, Ph::Resonance), P::phys (1, Ph::Resonance), P::phys (2, Ph::Resonance), P::phys (3, Ph::Resonance) };
        return a; }();
    return t[(size_t) std::clamp (dest, 0, (int) kNumDests - 1)];
}
void ModMatrix::reset() { for (auto& s : smooth) s = 0; }
void ModMatrix::update (const float* v, const double* src, float* off, Direct& d)
{
    d = {};
    for (int i = 0; i < kNumRoutes; ++i)
    {
        const float* r = v + P::route (i, 0); const int dst = (int) r[Mx::Dest]; double t = 0;
        if (r[Mx::On] > 0.5f && dst != MdNone)
        {
            double u = src[(int) r[Mx::Source]]; const int pol = (int) r[Mx::Polarity]; if (pol == 2) u = 1 - u;
            u = lerp (r[Mx::Min], r[Mx::Max], u) * 0.01; if (pol == 1) u = 2 * u - 1;
            t = u * r[Mx::Amount] * 0.01;
        }
        else if (std::abs (smooth[i]) < 1e-6) { smooth[i] = 0; continue; }
        smooth[i] += (t - smooth[i]) * (r[Mx::Smooth] < 0.5f ? 1.0 : 1 - std::exp (-kCtl / (r[Mx::Smooth] * 0.001 * fs)));
        const double y = smooth[i];
        if (dst == MdTimePos) d.timePos += y; else if (dst == MdTimeRate) d.timeRate += y;
        else for (int p : targets (dst)) off[p] += (float) (dst == MdFzTexture && p == P::SpDensity ? -std::abs (y) : y);
    }
}
} // namespace ta
