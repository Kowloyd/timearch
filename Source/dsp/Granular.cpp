#include "Granular.h"

namespace ta
{
void Granular::prepare (double sampleRate)
{
    fs = sampleRate; int64_t n = 1; while (n < (int64_t) (10.6 * fs)) n <<= 1;
    for (auto& b : buf) b.assign ((size_t) n, 0.0f);
    mask = n - 1; clearPos = (size_t) n;
    for (int i = 0; i < 1026; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2 * kPi * std::min (i, 1024) / 1024.0));
    for (auto& d : dc) d.prepare (fs);
    reset();
}
void Granular::reset()
{
    for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& x : v) x.on = false;
    W = mask + 1; countdown = headDelay = warpPh = segTimer = segOffset = driftV = driftT = fbL = fbR = 0; recGain.snap (1); fb.snap (0); clearPos = buf[0].size(); rng.seed (0xA11CEu); alt = false;
    for (auto& d : dc) d.reset();
}
void Granular::beginClear() { clearPos = 0; for (auto& x : v) x.on = false; fbL = fbR = headDelay = 0; }
bool Granular::clearSome (int n)
{
    const size_t end = std::min (clearPos + (size_t) n, buf[0].size());
    for (auto& b : buf) std::fill (b.begin() + (long) clearPos, b.begin() + (long) end, 0.0f);
    clearPos = end; return clearPos >= buf[0].size();
}

void Granular::update (const GrainParams& np)
{
    p = np;
    recGain.set (p.freeze ? 0 : 1); recGain.inc = clampd (recGain.inc, -1 / (0.02 * fs), 1 / (0.02 * fs));
    fb.set (p.feedback);
    const double dt = kCtl / fs, range = p.bufferSec * fs;
    // Stretch: the play head moves slower than the record head, then recycles; overlapping grains hide the jump.
    if (p.stretch > 1e-4) { headDelay += kCtl * p.stretch; if (headDelay > range * 0.7) headDelay = 0; }
    else headDelay *= 0.98;
    warpPh += 0.11 * dt; warpPh -= std::floor (warpPh);
    segTimer -= dt;
    if (segTimer <= 0) { segTimer = 0.09 + 0.5 * rng.uni(); segOffset = rng.uni() * std::min (3.0, p.bufferSec * 0.6) * fs; }
    driftT += 0.002 * rng.bi(); driftT = clampd (driftT, -1, 1); driftV += (driftT - driftV) * 0.01;
}

void Granular::spawn()
{
    Voice* s = nullptr; for (auto& x : v) if (! x.on) { s = &x; break; }
    if (! s) return;
    const double range = p.bufferSec * fs;
    double r = std::pow (2.0, (p.pitch + p.pitchRnd * 12.0 * rng.bi() + p.drift * 1.5 * driftV + p.drift * 0.25 * rng.bi()) / 12.0);
    bool rev = false;
    switch (p.direction) { case 1: rev = true; break; case 2: rev = alt; alt = ! alt; break; case 3: rev = rng.uni() < 0.5; break; default: break; }
    if (p.reverse == 1) rev = ! rev; else if (p.reverse == 2 && rng.uni() < p.revProb) rev = ! rev;

    double len = std::max (64.0, p.sizeMs * 0.001 * fs);
    len = std::min (len, range * 0.8 / (r + 1.0));
    double delay = p.position * range + headDelay + p.scatter * rng.uni() * std::min (2.0, p.bufferSec * 0.5) * fs + p.timeScatter * segOffset
                 + p.warp * 1.2 * fs * (0.5 - 0.5 * std::cos (2 * kPi * warpPh)) * (0.7 + 0.3 * std::sin (2 * kPi * warpPh * 3));
    // Keep the whole grain on one side of the record head, so it never reads across the splice.
    const double run = r * len, move = p.freeze ? 0.0 : len;
    const double minD = 6.0 + (rev ? 0.0 : std::max (0.0, run - move)), maxD = range - 8.0 - move - (rev ? run : 0.0);
    if (delay > maxD) delay = minD + std::fmod (delay, std::max (1.0, maxD - minD));
    delay = clampd (delay, minD, std::max (minD, maxD));
    s->pos = (double) W - delay; s->inc = rev ? -r : r; s->ph = 0; s->phInc = (float) (1.0 / len);
    const double pan = 0.5 + 0.5 * p.spread * rng.bi(), overlap = std::max (1.0, p.density * len / fs);
    const double g = 1.15 / std::sqrt (overlap * 0.5 + 0.5) * (0.8 + 0.4 * rng.uni());
    s->gl = (float) (g * std::cos (pan * kPi / 2) * 1.414); s->gr = (float) (g * std::sin (pan * kPi / 2) * 1.414); s->on = true;
}

void Granular::process (const double* inL, const double* inR, double* outL, double* outR, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const double rg = recGain.next(); recGain.v = clampd (rg, 0, 1);
        const double f = fb.next();
        if (recGain.v > 0)      // when frozen the record head stops: buffer contents and energy stay constant
        {
            const double g = recGain.v; const size_t w = (size_t) (W & mask);
            buf[0][w] = (float) (g * (inL[i] + safeLimit (fbL * f, 0.7, 0.5))); buf[1][w] = (float) (g * (inR[i] + safeLimit (fbR * f, 0.7, 0.5))); ++W;
        }
        if ((countdown -= 1.0) <= 0)
        {
            spawn();
            countdown += fs / std::max (0.5, p.density) * (1.0 + clampd (0.6 * p.scatter + 0.6 * p.timeScatter, 0, 0.95) * rng.bi());
            countdown = std::max (countdown, 1.0);
        }
        double l = 0, r = 0; int cnt = 0;
        for (auto& x : v)
        {
            if (! x.on) continue;
            ++cnt;
            const float wp = x.ph * 1024.0f; const int wi = (int) wp; const float w = win[(size_t) wi] + (wp - (float) wi) * (win[(size_t) wi + 1] - win[(size_t) wi]);
            const double fl = std::floor (x.pos); const int64_t ip = (int64_t) fl; const float fr = (float) (x.pos - fl);
            float o[2];
            for (int c = 0; c < 2; ++c)
            {
                const float ym = at (c, ip - 1), y0 = at (c, ip), y1 = at (c, ip + 1), y2 = at (c, ip + 2);
                const float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
                o[c] = ((c3 * fr + c2) * fr + c1) * fr + y0;
            }
            l += (double) (w * o[0] * x.gl); r += (double) (w * o[1] * x.gr);
            x.pos += x.inc; x.ph += x.phInc; if (x.ph >= 1.0f) x.on = false;
        }
        numActive = cnt;
        fbL = dc[0].process (l * 0.8); fbR = dc[1].process (r * 0.8);
        outL[i] = l; outR[i] = r;
    }
}
} // namespace ta
