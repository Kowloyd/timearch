#include "Degradation.h"

namespace ta
{
void Degradation::prepare (double sampleRate, uint32_t sd)
{
    fs = sampleRate; seed = sd; for (auto& d : dl) d.prepare ((int) (0.05 * fs)); for (auto& d : gl) d.prepare ((int) (0.5 * fs));
    nLp.setHz (5000, fs); rel = std::exp (-1 / (0.15 * fs)); reset();
}
void Degradation::reset()
{
    for (auto& d : dl) d.clearNow(); for (auto& d : gl) d.clearNow(); for (auto& l : lp) l.reset(); nLp.reset(); rng.seed (seed);
    wowPh = flPh = flPh2 = tail = srPh = level = crk = crkLp = glMix = 0; dropG = dropT = 1; glLeft = dropLeft = 0; hold[0] = hold[1] = 0; started = false; wet.snap (0);
}
void Degradation::update (const float* v, double lane, double motion, bool onset)
{
    on = v[Dg::On] > 0.5f; const double dt = kCtl / fs;
    if (onset) tail = 0;
    tail += (1 - tail) * (1 - std::exp (-dt / v[Dg::EnvTime]));                                   // degradation envelope: 0 at onset, 1 deep in the tail
    const double e = v[Dg::Env] * 0.01, a = clampd (v[Dg::Amount] * 0.01 * lerp (1.0, tail, e) * lane + motion, 0, 1);
    // The character emphasises its own family; the other controls stay available at reduced depth.
    static const double W[4][5] = { /* tape, bits/sr, glitch, noise, drop */ { 1, 0.35, 0.0, 0.5, 0.7 }, { 0.3, 1, 0.25, 0.3, 0.5 }, { 0.5, 0.6, 1, 0.4, 1.3 }, { 0.45, 0.3, 0.0, 1.6, 0.4 } };
    const int ch = (int) v[Dg::Char]; const double* w = W[ch];
    const double wow = v[Dg::Wow] * 0.01 * a * w[0], fl = v[Dg::Flutter] * 0.01 * a * w[0];
    wowPh += 0.55 * dt; wowPh -= std::floor (wowPh); flPh += 6.3 * dt; flPh -= std::floor (flPh); flPh2 += 9.7 * dt; flPh2 -= std::floor (flPh2);
    const double ms = 1.0 + wow * 7.0 * (1 + std::sin (2 * kPi * wowPh) * 0.8 + 0.2 * std::sin (2 * kPi * wowPh * 2)) + fl * 0.35 * (2 + std::sin (2 * kPi * flPh) + 0.6 * std::sin (2 * kPi * flPh2));
    const double bits = lerp (24.0, v[Dg::Bits], std::min (1.0, a * w[1] * 1.6)), sr = std::pow (fs, 1 - std::min (1.0, a * w[1] * 1.6)) * std::pow (std::min ((double) v[Dg::Rate], fs), std::min (1.0, a * w[1] * 1.6));
    srInc = clampd (sr / fs, 0.001, 1.0);
    const double cut = ch == 0 ? lerp (20000, 5200, a) : ch == 3 ? lerp (18000, 3000, a) : 20000.0;
    for (auto& l : lp) l.setHz (cut, fs);
    dropProb = v[Dg::Dropout] * 0.01 * a * w[4] * 3.0 / fs; glProb = a * w[2] * 3.0 / fs; crackProb = v[Dg::Crackle] * 0.01 * a * w[3] * 45.0 / fs; artifact = ch == 1 ? a * 0.5 : ch == 2 ? a * 0.35 : 0;
    const double t[] = { on ? v[Dg::Mix] * 0.01 : 0, a, v[Dg::Sat] * 0.01 * a * lerp (0.6, 1, w[0]) * 5, v[Dg::Noise] * 0.01 * a * w[3] * 0.35, cut < 19000 ? 1.0 : 0.0, std::pow (2.0, 1 - bits), ms * 0.001 * fs + 2 };
    Ramp* r[] = { &wet, &amt, &sat, &noise, &tone, &bitStep, &delay };
    for (int i = 0; i < 7; ++i) { if (! started && i > 0) r[i]->snap (t[i]); r[i]->set (t[i]); }
    started = true;
}
void Degradation::process (double* L, double* R, int n)
{
    if (! active()) return;
    for (int i = 0; i < n; ++i)
    {
        const double w = wet.next(), sd = sat.next(), nz = noise.next(), tn = tone.next(), q = bitStep.next(), d = std::max (2.0, delay.next()); amt.next();
        double x[2] = { L[i], R[i] }; const double pk = std::max (std::abs (x[0]), std::abs (x[1])); level = std::max (pk, level * rel);
        if (dropLeft > 0) { if (--dropLeft == 0) dropT = 1; } else if (rng.uni() < dropProb) { dropLeft = (int) (fs * (0.02 + 0.16 * rng.uni())); dropT = 0.05 + 0.4 * rng.uni(); }
        dropG += (dropT - dropG) * 0.004 * 48000 / fs;
        if (glLeft > 0) --glLeft; else if (rng.uni() < glProb) { glLen = (int) (fs * (0.012 + 0.09 * rng.uni())); glLeft = glLen * (2 + (int) (rng.uni() * 6)); glPos = 0; }
        glMix += ((glLeft > (int) (0.004 * fs) ? 1.0 : 0.0) - glMix) * 0.008 * 48000 / fs;
        if (rng.uni() < crackProb) crk = (rng.uni() < 0.5 ? -1 : 1) * (0.2 + 0.8 * rng.uni());
        crkLp += (crk - crkLp) * 0.35; crk *= 0.82;
        const double white = nLp.lp (rng.bi()) * nz * level + crkLp * level * 0.9;                 // noise follows the tail and dies with it
        srPh += srInc; const bool take = srPh >= 1; if (take) srPh -= 1;
        for (int c = 0; c < 2; ++c)
        {
            dl[c].write (x[c]); double y = dl[c].readCubic (d);
            y = lerp (y, softSat (y, sd) * (1 + 0.35 * sd), std::min (1.0, sd));
            gl[c].write (y);
            if (glMix > 1e-4)
            {   // stutter: loops the segment that preceded the glitch with a short window at the splice
                const int p = glPos % glLen; const double win = std::min (1.0, std::min (p, glLen - p) / (0.002 * fs));
                y += glMix * (gl[c].read (std::min (gl[c].capacity(), glLen + glPos - p + 1)) * win - y);
            }
            if (take) hold[c] = q > 1e-6 ? q * std::round ((y + artifact * 0.02 * level * (rng.uni() < 0.08 ? rng.bi() * 6 : 0)) / q) : y;
            y = srInc < 0.999 || q > 1e-6 ? hold[c] : y;
            y += tn * (lp[c].lp (y) - y);
            y = y * dropG + white * (c ? 0.93 : 1.0);
            (c ? R : L)[i] = x[c] + w * (y - x[c]);
        }
        if (glLeft > 0) ++glPos;
    }
}
} // namespace ta
