#include "ReverbNetwork.h"

namespace ta
{
void EarlyReflections::prepare (double sampleRate)
{
    fs = sampleRate;
    for (int c = 0; c < 2; ++c) { dl[c].prepare ((int) (0.3 * fs)); for (auto& a : ap[c]) a.prepare ((int) (0.012 * fs)); }
    reset();
}
void EarlyReflections::reset() { for (int c = 0; c < 2; ++c) { dl[c].clearNow(); damp[c].reset(); for (auto& a : ap[c]) a.d.clearNow(); } started = false; }
void EarlyReflections::beginClear() { for (int c = 0; c < 2; ++c) { dl[c].beginClear(); damp[c].reset(); for (auto& a : ap[c]) a.d.beginClear(); } started = false; }
bool EarlyReflections::clearSome (int n) { bool all = true; for (int c = 0; c < 2; ++c) { all &= dl[c].clearSome (n); for (auto& a : ap[c]) all &= a.d.clearSome (n); } return all; }

void EarlyReflections::setVoicing (const NetVoicing& v)
{
    for (int c = 0; c < 2; ++c)
    {
        for (int i = 0; i < kTaps; ++i)
        {
            const uint32_t h = v.seed * 4099u + (uint32_t) (c * 100 + i);
            pos[c][i] = std::pow ((i + 0.15 + 0.8 * hash01 (h)) / kTaps, 1.0 / v.erShape);
            g0[c][i] = (hash01 (h + 5000u) > 0.45 ? 1.0 : -1.0) * (0.7 + 0.5 * hash01 (h + 9000u)) * v.erLevel;
        }
        for (int i = 0; i < 3; ++i) ap[c][i].len = std::max (2, (int) ((1.3 + 2.9 * i + 1.1 * hash01 (v.seed * 17u + (uint32_t) (c * 7 + i))) * 0.001 * fs));
    }
    started = false;
}

void EarlyReflections::update (double timeSec, double density, double diffusion, double decay, double dampHz)
{
    const double active = lerp (5.0, (double) kTaps, density), T = clampd (timeSec, 0.004, 0.28) * fs;
    const double norm = 1.1 / std::sqrt (active);
    for (int c = 0; c < 2; ++c)
    {
        damp[c].setHz (dampHz, fs);
        for (int i = 0; i < kTaps; ++i)
        {
            const int rank = (i * 7) % kTaps;           // taps disappear in scattered order when density falls
            const double tg = clampd (active - rank, 0, 1) * g0[c][i] * std::exp (-2.2 * pos[c][i] / std::max (0.1, decay)) * norm;
            const double td = 2.0 + pos[c][i] * T;
            if (! started) { d[c][i] = td; g[c][i] = tg; }
            dInc[c][i] = clampd ((td - d[c][i]) * 0.02, -8, 8) / kCtl; gInc[c][i] = (tg - g[c][i]) / kCtl;
        }
    }
    if (! started) k.snap (diffusion * 0.6);
    k.set (diffusion * 0.6); started = true;
}

void EarlyReflections::process (double inL, double inR, double& l, double& r)
{
    dl[0].write (inL + 0.3 * inR); dl[1].write (inR + 0.3 * inL);
    double o[2] = { 0, 0 };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < kTaps; ++i) { d[c][i] += dInc[c][i]; g[c][i] += gInc[c][i]; o[c] += g[c][i] * dl[c].readLin (d[c][i]); }
    const double kk = k.next();
    for (int c = 0; c < 2; ++c) { for (auto& a : ap[c]) o[c] = a.process (o[c], kk); o[c] = damp[c].lp (o[c]); }
    l = o[0]; r = o[1];
}

void ReverbNetwork::prepare (double sampleRate)
{
    fs = sampleRate;
    er.prepare (fs); core.prepare (fs, 210); tail.prepare (fs, 420);
    core.setGlide (0.15); tail.setGlide (0.15);
    for (int c = 0; c < 2; ++c)
    {
        for (auto& a : diff[c]) a.prepare ((int) (0.045 * fs));
        for (auto& a : blm[c]) a.prepare ((int) (0.2 * fs));
    }
    setVoicing (voicing);
}
void ReverbNetwork::reset()
{
    er.reset(); core.reset(); tail.reset();
    for (int c = 0; c < 2; ++c) { for (auto& a : diff[c]) a.d.clearNow(); for (auto& a : blm[c]) a.d.clearNow(); }
    started = false;
}
void ReverbNetwork::beginClear()
{
    er.beginClear(); core.beginClear(); tail.beginClear();
    for (int c = 0; c < 2; ++c) { for (auto& a : diff[c]) a.d.beginClear(); for (auto& a : blm[c]) a.d.beginClear(); }
    started = false;
}
bool ReverbNetwork::clearSome (int n)
{
    bool all = er.clearSome (n); all &= core.clearSome (n); all &= tail.clearSome (n);
    for (int c = 0; c < 2; ++c) { for (auto& a : diff[c]) all &= a.d.clearSome (n); for (auto& a : blm[c]) all &= a.d.clearSome (n); }
    return all;
}

void ReverbNetwork::setVoicing (const NetVoicing& v)
{
    voicing = v;
    er.setVoicing (v); core.setVoicing (v.coreMs, v.spread, v.seed); tail.setVoicing (v.tailMs, v.spread, v.seed + 77u);
    static const double r[kDiff] = { 0.71, 1.0, 1.53, 2.11, 3.17, 4.6 }, br[kBloom] = { 41, 67, 103, 151 };
    for (int c = 0; c < 2; ++c)
    {
        for (int i = 0; i < kDiff; ++i) diff[c][i].len = std::max (3, (int) (v.diffMs * r[i] * (c ? 1.043 : 0.967) * 0.001 * fs) | 1);
        for (int i = 0; i < kBloom; ++i) blm[c][i].len = std::max (3, (int) (br[i] * (c ? 1.031 : 0.973) * 0.001 * fs) | 1);
    }
    started = false;
}

void ReverbNetwork::update (const NetParams& p)
{
    const double tCore = clampd (p.t60 * p.core.decay, 0.05, 600), tTail = clampd (p.t60 * p.tail.decay, 0.05, 600);
    er.update (p.erTime * p.size, p.density, p.diffusion, 0.4 + 1.4 * p.early.decay * std::min (1.0, p.t60 / 3.0),
               18000.0 * std::pow (0.07, clampd (0.7 * p.damping + 0.6 * p.early.damp, 0, 1)));
    core.update (tCore, tCore * p.lowMult, clampd (p.damping * 0.8 + p.core.damp, 0, 1), p.size, p.density, p.modMs * 0.7, p.modHz * 1.3, p.sat, p.freeze);
    tail.update (tTail, tTail * p.lowMult, clampd (p.damping + p.tail.damp, 0, 1), p.size, p.density, p.modMs, p.modHz, p.sat, p.freeze);
    const double late = std::sin (p.earlyLate * kPi / 2), early = std::cos (p.earlyLate * kPi / 2);
    // Stand-alone all-passes ring on their own: limit their feedback so they never outlast a short decay setting.
    const double kd = std::min (lerp (0.12, 0.72, p.diffusion), std::pow (10.0, -3.0 * voicing.diffMs * 0.0046 / (0.35 * p.t60)));
    const double kb = std::min (0.6, std::pow (10.0, -3.0 * 0.155 / (0.4 * p.t60)));
    const double t[] = { kb, kd, p.bloom * std::min (1.0, p.t60 * p.t60 / 4.0), early * p.early.level, late * p.core.level * 0.8, late * p.tail.level * 1.05,
                         p.early.width * p.width, p.core.width * p.width, p.tail.width * p.width };
    Ramp* r[] = { &bloomK, &diffK, &bloomMix, &lvE, &lvC, &lvT, &wE, &wC, &wT };
    for (int i = 0; i < 9; ++i) { if (! started) r[i]->snap (t[i]); r[i]->set (t[i]); }
    started = true;
}

void ReverbNetwork::process (const double* inL, const double* inR, double* outL, double* outR, int n)
{
    for (int i = 0; i < n; ++i)
    {
        double el, eR; er.process (inL[i], inR[i], el, eR);
        const double kb = bloomK.next(), k = diffK.next(), bm = bloomMix.next();
        double a = inL[i], b = inR[i];
        for (int s = 0; s < kDiff; ++s)
        {
            a = diff[0][s].process (a, k); b = diff[1][s].process (b, k);
            const double t = a; a = 0.8 * a + 0.6 * b; b = 0.8 * b - 0.6 * t;      // orthogonal rotation: energy preserving cross-feed
        }
        double cl, cr; core.process (a, b, cl, cr);
        double ba = a, bb = b;
        for (int s = 0; s < kBloom; ++s) { ba = blm[0][s].process (ba, kb); bb = blm[1][s].process (bb, kb); }
        double tl, tr;
        tail.process (lerp (a, 1.15 * ba, bm) + 0.18 * cl, lerp (b, 1.15 * bb, bm) + 0.18 * cr, tl, tr);
        midSide (el, eR, wE.next()); midSide (cl, cr, wC.next()); midSide (tl, tr, wT.next());
        const double ge = lvE.next(), gc = lvC.next() * (1.0 - 0.6 * bm), gt = lvT.next();
        outL[i] = ge * el + gc * cl + gt * tl; outR[i] = ge * eR + gc * cr + gt * tr;
    }
}
} // namespace ta
