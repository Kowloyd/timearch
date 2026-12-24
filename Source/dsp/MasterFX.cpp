#include "MasterFX.h"

namespace ta
{
// Two-path all-pass half-band, ~70 dB stop band. State: x1,y1 of two cascaded first-order (z^2) sections per path.
static const double kA0[2] = { 0.07986642623635751, 0.5453536510711322 }, kA1[2] = { 0.28382934487410993, 0.8344118914807379 };
static double path (double x, const double* a, double* z)
{
    for (int i = 0; i < 2; ++i) { const double y = a[i] * (x - z[i * 2 + 1]) + z[i * 2]; z[i * 2] = x; z[i * 2 + 1] = y; x = y; }
    return x;
}

void MasterFX::prepare (double sampleRate)
{
    fs = sampleRate; saFade.prepare (fs, 10); detHpA = std::exp (-2 * kPi * 80 / fs); for (auto& d : dc) d.prepare (fs); for (auto& e : eqLast) e = -999; reset();
}
void MasterFX::reset()
{
    for (auto& c : eq) for (auto& b : c) b.reset(); std::memset (upZ, 0, sizeof upZ); std::memset (dnZ, 0, sizeof dnZ); det = detHp = grSm = grDb = 0;
    for (auto& d : dc) d.reset(); for (auto& m : mLp) m.reset(); for (auto* r : { &eqW, &cpW, &saW, &swW }) r->snap (0);
}
void MasterFX::update (const float* v)
{
    static const int ids[9] = { P::EqLsF, P::EqLsG, P::EqMidF, P::EqMidG, P::EqMidQ, P::EqHsF, P::EqHsG, P::EqLc, P::EqHc };
    bool ch = false; for (int i = 0; i < 9; ++i) if (eqLast[i] != v[ids[i]]) { eqLast[i] = v[ids[i]]; ch = true; }
    if (ch) for (auto& c : eq)
    {
        c[0].set (Biquad::LowShelf, v[P::EqLsF], 0.707, v[P::EqLsG], fs); c[1].set (Biquad::Peak, v[P::EqMidF], v[P::EqMidQ], v[P::EqMidG], fs); c[2].set (Biquad::HighShelf, v[P::EqHsF], 0.707, v[P::EqHsG], fs);
        c[3].set (Biquad::HP, v[P::EqLc], 0.707, 0, fs); c[4].set (Biquad::LP, v[P::EqHc], 0.707, 0, fs);
    }
    const auto sw = [] (float x) { return x > 0.5f ? 1.0 : 0.0; };
    eqW.set (sw (v[P::EqOn])); cpW.set (sw (v[P::CpOn])); saW.set (sw (v[P::SaOn])); swW.set (sw (v[P::SwOn]));
    anyActive = eqW.v + cpW.v + saW.v + swW.v > 1e-6 || v[P::EqOn] + v[P::CpOn] + v[P::SaOn] + v[P::SwOn] > 0.5f;
    cpChar = (int) v[P::CpChar]; thr = v[P::CpThr]; ratio = v[P::CpRatio]; knee = v[P::CpKnee];
    // character -> attack scale, release scale, extra knee
    static const double A[6] = { 1, 1.6, 1.3, 2.2, 0.35, 2.5 }, Re[6] = { 1, 1.7, 1.2, 0.7, 1.0, 2.2 }, K[6] = { 0, 8, 5, 0, 0, 12 };
    atk = std::exp (-1 / (A[cpChar] * v[P::CpAtk] * 0.001 * fs)); rl = std::exp (-1 / (Re[cpChar] * v[P::CpRel] * 0.001 * fs)); rlSlow = std::exp (-1 / (6 * v[P::CpRel] * 0.001 * fs)); knee += K[cpChar];
    make.set (dbToGain (v[P::CpMake]));
    const int ty = (int) v[P::SaType]; if (ty != saType) { saFade.request(); if (saFade.ready()) { saType = ty; saFade.done(); } }
    drive.set (dbToGain (v[P::SaDrive])); saMix.set (v[P::SaMix] * 0.01);
    wid.set (v[P::SwWidth] * 0.01); rot.set (v[P::SwRot] * kPi / 180); ms.set (v[P::SwMS] * 0.01); mono.set (v[P::SwMono] > 1 ? 1 : 0); for (auto& m : mLp) m.setHz (std::max (20.0f, v[P::SwMono]), fs);
}
double MasterFX::sat (double x) const
{
    switch (saType)
    {
        case 0: { const double b = x + 0.25; return std::tanh (b) - std::tanh (0.25) + 0.12 * ((b > 0 ? std::tanh (b * b * 0.5) : 0) - 0.03124); }    // tube: asymmetric
        case 1: return x / std::pow (1 + std::pow (std::abs (x), 2.5), 0.4);                                                              // tape: gradual symmetric
        case 2: { const double c = clampd (x, -1.5, 1.5); return c - c * c * c * (4.0 / 27.0); }                                          // cubic soft clip
        default: return clampd (x, -0.9, 0.9);
    }
}
void MasterFX::process (double* L, double* R, int n)
{
    if (! anyActive) return;
    for (int i = 0; i < n; ++i)
    {
        double x[2] = { L[i], R[i] };
        const double we = eqW.next(), wc = cpW.next(), ws = saW.next(), wt = swW.next(), mk = make.next(), dr = drive.next(), sm = saMix.next(), wd = wid.next(), ro = rot.next(), m = ms.next(), mo = mono.next();
        if (we > 1e-6) for (int c = 0; c < 2; ++c) { double y = x[c]; for (auto& b : eq[c]) y = b.process (y); x[c] += we * (y - x[c]); }
        if (wc > 1e-6)
        {
            double s = std::max (std::abs (x[0]), std::abs (x[1]));
            if (cpChar == 2 || cpChar == 1 || cpChar == 5) s = std::sqrt (0.5 * (x[0] * x[0] + x[1] * x[1])) * 1.25;      // energy detector for bus-like characters
            if (cpChar == 3) { detHp += (1 - detHpA) * (s - detHp); s = std::max (0.0, s - 0.6 * detHp); }                 // punch ignores sustained level
            const double over = gainToDb (s) - thr; double g = 0; const double sl = 1 - 1 / (cpChar == 4 ? std::max (ratio, 6.0) : ratio);
            if (over > knee / 2) g = over * sl; else if (knee > 0.01 && over > -knee / 2) g = sl * (over + knee / 2) * (over + knee / 2) / (2 * knee);
            const double rel = (cpChar == 1 || cpChar == 2) && grSm > 6 ? rlSlow : rl;                                      // programme dependent release
            grSm = g > grSm ? g + atk * (grSm - g) : g + rel * (grSm - g); grDb = grSm;
            const double k = dbToGain (-grSm) * mk;
            for (auto& c : x) { double y = c * k; if (cpChar == 1) y = lerp (y, softSat (y, 1.1) * 1.12, 0.6); c += wc * (y - c); }
        }
        if (ws > 1e-6)
        {
            const double f = saFade.next(), norm = 1.0 / std::pow (dr, 0.65);
            for (int c = 0; c < 2; ++c)
            {
                const double in = x[c] * dr;                                       // 2x oversampling around the nonlinearity
                const double a = sat (path (in, kA0, upZ[c][0])), b = sat (path (in, kA1, upZ[c][1]));
                const double y = 0.5 * (path (a, kA1, dnZ[c][0]) + path (b, kA0, dnZ[c][1]));
                x[c] += ws * sm * f * (dc[c].process (y) * norm - x[c]);
            }
        }
        if (wt > 1e-6)
        {
            double l = x[0], r = x[1]; const double cs = std::cos (ro), sn = std::sin (ro); const double t = l * cs - r * sn; r = l * sn + r * cs; l = t;
            double mid = 0.5 * (l + r) * std::min (1.0, 1 - m), sd = 0.5 * (l - r) * std::min (1.0, 1 + m) * wd;
            sd -= mo * mLp[1].lp (mLp[0].lp (sd));
            x[0] += wt * (mid + sd - x[0]); x[1] += wt * (mid - sd - x[1]);
        }
        L[i] = x[0]; R[i] = x[1];
    }
}
} // namespace ta
