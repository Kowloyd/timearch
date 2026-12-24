#include "Physica.h"

namespace ta
{
void Physica::prepare (double sampleRate)
{
    fs = sampleRate; matFade.prepare (fs, 20);
    for (int c = 0; c < 2; ++c) { hpE[c].setHz (1800, fs); toneLo[c].setHz (300, fs); toneHi[c].setHz (4500, fs); bodyF[c].set (Biquad::BP, 185, 0.8, 0, fs); dc[c].prepare (fs); }
    aF = std::exp (-1 / (0.0015 * fs)); aS = std::exp (-1 / (0.045 * fs)); aC = std::exp (-1 / (0.008 * fs)); aR = std::exp (-1 / (0.12 * fs));
    last[0] = -1; reset();
}
void Physica::reset()
{
    std::memset (re, 0, sizeof re); std::memset (im, 0, sizeof im); std::memset (apz, 0, sizeof apz);
    for (int c = 0; c < 2; ++c) { hpE[c].reset(); toneLo[c].reset(); toneHi[c].reset(); bodyF[c].reset(); dc[c].reset(); }
    fast = slow = comp = level = 0; wet.snap (0);
}

void Physica::retune (int mat, double f0, double stiff, double damping, double decay, double bright)
{
    // Mode ratios of idealised bodies; `stiff` adds string/bar-like inharmonicity on top.
    static const double bell[]  = { 0.5, 1, 1.183, 1.506, 2, 2.514, 2.662, 3.011, 4.166, 5.433, 6.796, 8.215 };
    static const double wood[]  = { 1, 1.47, 2.09, 2.56, 3.39, 4.08, 4.93, 5.9, 6.85, 7.7, 8.9, 10.1 };
    static const double memb[]  = { 1, 1.594, 2.136, 2.296, 2.653, 2.918, 3.156, 3.501, 3.6, 3.652, 4.06, 4.154 };
    static const double loss[]  = { 0.10, 0.85, 0.22, 0.30, 0.55, 0.95, 0.06, 0.50 };   // material high-frequency loss
    static const double sust[]  = { 1.3, 0.35, 0.9, 1.0, 0.6, 0.45, 1.8, 0.5 };
    double sum = 0, gains[kModes], f[kModes];
    for (int m = 0; m < kModes; ++m)
    {
        const double n = m + 1; double ratio = n;
        const auto tab = [m] (const double* t) { return m < 12 ? t[m] : t[m - 12] * (t[11] / t[0]) * 0.71; };
        switch (mat)
        {
            case 0: { const double a = 1 + m % 6, b = 1 + m / 6; ratio = (a * a + 1.62 * b * b) / 2.62; break; } // plate
            case 1: ratio = tab (wood); break;
            case 2: ratio = std::pow (n, 1.55) * (1 + 0.03 * std::sin (n * 2.1)); break;                          // glass
            case 3: ratio = n; break;                                                                             // string
            case 4: ratio = 2 * n - 1; break;                                                                     // closed tube
            case 5: ratio = tab (memb); break;
            case 6: ratio = tab (bell); break;
            case 7: ratio = std::pow (n, 1.32) * (1 + 0.09 * std::sin (n * 4.7)); break;                          // ceramic
        }
        ratio *= std::sqrt (1.0 + 0.012 * stiff * stiff * n * n);
        f[m] = f0 * ratio;
        const double t60 = std::max (0.01, decay * sust[mat] / (1.0 + (loss[mat] + 2.0 * damping) * std::pow (f[m] / 700.0, 0.9)));
        double w = f[m] < fs * 0.44 && f[m] < 18000 ? std::pow (n, lerp (-1.5, -0.1, bright)) : 0.0;
        const double r = std::pow (10.0, -3.0 / (t60 * fs)), th = 2 * kPi * std::min (f[m], fs * 0.44) / fs;
        cr[m] = (float) (r * std::cos (th)); ci[m] = (float) (r * std::sin (th));
        // sqrt(1-r) balances modes of different length: neither long rings nor short knocks dominate.
        gains[m] = w * std::sqrt (1 - r); sum += w;
    }
    for (int m = 0; m < kModes; ++m)
        for (int c = 0; c < 2; ++c)
            bg[c][m] = (float) (gains[m] / std::sqrt (std::max (1.0, sum)) * (0.75 + 0.5 * hash01 ((uint32_t) (m * 2 + c + 31))) * ((m * 5 + c * m) % 3 == 0 ? -1 : 1));
}

void Physica::update (const float* v, double scale)
{
    on = v[Ph::On] > 0.5f;
    const int m = (int) v[Ph::Material];
    if (m != material) { matFade.request(); if (matFade.ready() || ! active()) { material = m; last[0] = -1; matFade.done(); } }
    const float key[] = { v[Ph::Tension], v[Ph::Stiffness], v[Ph::Damping], v[Ph::Decay], v[Ph::Bright], (float) material };
    if (std::memcmp (key, last, sizeof key) != 0)
    { std::memcpy (last, key, sizeof key); retune (material, key[0], key[1] * 0.01, key[2] * 0.01, key[3], key[4] * 0.01); }
    wet.set (on ? v[Ph::Mix] * 0.01 : 0); reso.set (v[Ph::Resonance] * 0.01 * scale * 1.6); exc.set (v[Ph::Excite] * 0.01);
    trans.set (v[Ph::Transient] * 0.01); body.set (v[Ph::Body] * 0.01 * scale); disp.set (-0.75 * v[Ph::Disperse] * 0.01);
    dyn.set (v[Ph::Dynamics] * 0.01); chr.set (v[Ph::Character] * 0.01);
}

void Physica::process (double* L, double* R, int n)
{
    if (! active()) return;
    for (int i = 0; i < n; ++i)
    {
        const double w = wet.next(), rs = reso.next(), ex = exc.next(), tr = trans.next(), bd = body.next(), ds = disp.next(), dy = dyn.next(), ch = chr.next();
        const double mf = matFade.next();
        double x[2] = { L[i], R[i] };
        // transient shaping from the ratio of a fast and a slow envelope
        const double pk = std::max (std::abs (x[0]), std::abs (x[1]));
        fast = std::max (pk, aF * fast); slow = pk + aS * (slow - pk);
        const double tg = std::pow (clampd ((fast + 1e-5) / (slow * 2.2 + 1e-5), 0.35, 4.0), 0.8 * tr);
        double y[2];
        for (int c = 0; c < 2; ++c)
        {
            double e = x[c] * tg;
            const double hi = hpE[c].hp (e);
            e += ex * (1.4 * hi + 1.5 * (softSat (hi * 6, 1) * std::abs (softSat (hi * 6, 1)) + 0.25 * std::abs (e)));   // frequency dependent, even + odd
            float o = 0; const float in = (float) e;
            float* a = re[c]; float* b = im[c]; const float* g = bg[c];
            for (int m = 0; m < kModes; ++m)
            {
                const float t = cr[m] * a[m] - ci[m] * b[m] + g[m] * in;
                b[m] = ci[m] * a[m] + cr[m] * b[m]; a[m] = t; o += b[m];
            }
            y[c] = lerp (x[c] * tg, o * 6.0, clampd (rs * 0.7, 0, 0.9)) * 1.0 + 0.2 * ex * hi;
        }
        const double cc = 0.08; const double y0 = y[0]; y[0] += cc * y[1]; y[1] += cc * y0;
        // resonance levelling: the resonator may ring but cannot run away from the driving signal
        const double yp = std::max (std::abs (y[0]), std::abs (y[1])); level = std::max (yp, level * aR);
        const double lim = level > 0.9 ? 0.9 / level : 1.0;
        comp = yp > comp ? yp + aC * (comp - yp) : yp + aR * (comp - yp);
        const double over = std::max (0.0, gainToDb (comp) + 26.0), gr = dbToGain (-over * 0.6 * dy + 4.0 * dy);
        for (int c = 0; c < 2; ++c)
        {
            double z = y[c] * lim * gr * mf * 0.7;
            const double b = bodyF[c].process (z); z += bd * 1.8 * softSat (b, 1.2);
            for (int s = 0; s < kDisp; ++s) { const double t = ds * z + apz[c][s][0] - ds * apz[c][s][1]; apz[c][s][0] = z; apz[c][s][1] = t; z = t; }
            const double lo = toneLo[c].lp (z), hi = z - toneHi[c].lp (z);
            z += ch * (0.35 * lo - 0.5 * hi);
            const double d = 1.0 + 3.0 * ch, bias = 0.12 * ch;
            z = lerp (z, (softSat (z + bias, d) - softSat (bias, d)) * (0.55 + 0.45 * d) / std::sqrt (d), std::min (1.0, ch * 1.5));
            z = dc[c].process (z);
            (c ? R : L)[i] = x[c] + w * (z - x[c]);
        }
    }
}

// ---------------------------------------------------------------------------------------------
void BodyGenerator::prepare (double sampleRate)
{
    fs = sampleRate; aSlow = std::exp (-1 / (0.18 * fs)); lastDecay = -1;
    for (int c = 0; c < 2; ++c) { lowA[c].setHz (130, fs); lowB[c].setHz (130, fs); bloomLp[c].setHz (95, fs); wLp[c].setHz (900, fs); }
    bandDet.set (Biquad::BP, 230, 0.6, 0, fs); reset();
}
void BodyGenerator::reset()
{
    std::memset (re, 0, sizeof re); std::memset (im, 0, sizeof im); bandDet.reset(); blEnv = eBand = eAll = redDb = 0;
    for (int c = 0; c < 2; ++c) { lowA[c].reset(); lowB[c].reset(); bloomLp[c].reset(); wLp[c].reset(); cut[c].reset(); cut[c].set (Biquad::Peak, 230, 0.6, 0, fs); }
}
void BodyGenerator::update (const float* v, double amount)
{
    const bool on = v[0] > 0.5f; const double a = on ? amount : 0.0;
    const double dens = v[2] * 0.01, dec = v[6];
    if (dec != lastDecay || dens != lastDens)
    {
        lastDecay = dec; lastDens = dens; double sum = 0;
        for (int m = 0; m < kModes; ++m)
        {
            const double f = 92.0 * std::pow (4.6, (m + 0.6 * hash01 ((uint32_t) m + 400u)) / kModes);
            const double r = std::pow (10.0, -3.0 / (dec * (0.6 + 0.8 * hash01 ((uint32_t) m + 90u)) * fs)), th = 2 * kPi * f / fs;
            cr[m] = r * std::cos (th); ci[m] = r * std::sin (th);
            w[m] = clampd (3 + dens * (kModes - 3) - (m * 5) % kModes, 0, 1) * std::sqrt (1 - r) * (m & 1 ? -1 : 1); sum += std::abs (w[m]) > 0;
        }
        for (auto& x : w) x *= 2.2 / std::sqrt (std::max (1.0, sum));
    }
    gRes.set (v[1] * 0.01 * a); gWeight.set (v[3] * 0.01 * a); gBloom.set (v[4] * 0.01 * a); gSat.set (on ? v[5] * 0.01 : 0);
    // Build-up control: only the excess of the 100-500 Hz band over a balanced spectrum is removed.
    const double ratio = eAll > 1e-9 ? eBand / eAll : 0.0;
    const double want = on ? clampd ((ratio - 0.42) * 22.0, 0, 9) : 0.0;
    redDb += (want - redDb) * 0.01;
    if ((++tick & 7) == 0) for (auto& f : cut) f.set (Biquad::Peak, 230, 0.6, -redDb, fs);
}
void BodyGenerator::process (double* L, double* R, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const double gr = gRes.next(), gw = gWeight.next(), gb = gBloom.next(), gs = gSat.next();
        const double x[2] = { L[i], R[i] };
        const double mono = 0.5 * (x[0] + x[1]), band = bandDet.process (mono);
        eBand = band * band + aSlow * (eBand - band * band); eAll = mono * mono + aSlow * (eAll - mono * mono);
        double lowSum = 0;
        for (int c = 0; c < 2; ++c)
        {
            double o = 0;
            for (int m = 0; m < kModes; ++m) { const double t = cr[m] * re[c][m] - ci[m] * im[c][m] + w[m] * x[c]; im[c][m] = ci[m] * re[c][m] + cr[m] * im[c][m]; re[c][m] = t; o += im[c][m]; }
            const double low = lowB[c].lp (lowA[c].lp (x[c]));
            const double sh = softSat (low * 5, 1.5);                                  // harmonics of the fundamental region
            const double bl = bloomLp[c].lp (x[c]); lowSum += std::abs (bl);
            double y = x[c] + gr * o + gw * 0.55 * wLp[c].lp (sh * std::abs (sh) + sh * 0.35) * 0.5 + gb * 2.4 * bl * blEnv;
            y = lerp (y, softSat (y, 1.6) * 1.25, gs);
            (c ? R : L)[i] = cut[c].process (y);
        }
        const double tgt = std::min (1.0, lowSum * 6.0);                              // low bloom rises slowly behind the signal
        blEnv += (tgt - blEnv) * (tgt > blEnv ? 1.0 / (0.25 * fs) : 1.0 / (0.9 * fs));
    }
}
} // namespace ta
