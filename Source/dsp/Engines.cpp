#include "Engines.h"

namespace ta
{
/** Shared mapping of macros and timeline lanes: musically coupled, always inside the stable range of the network. */
static void shape (NetParams& p, const EngineContext& c)
{
    const double bl = c.lane[LBloom], de = c.lane[LDensity];
    p.density   = clampd ((p.density + 0.35 * c.density) * lerp (0.25, 1.0, de), 0.02, 1);
    p.diffusion = clampd ((p.diffusion + 0.3 * c.density) * lerp (0.35, 1.0, de), 0, 1);
    p.lowMult   = clampd (p.lowMult + 0.3 * c.mass, 0.35, 1.15);
    p.sat       = clampd (p.sat + 0.12 * c.mass, 0, 1);
    p.core.level *= 1.0 + 0.35 * c.mass;
    p.damping   = clampd (p.damping - 0.08 * c.mass + 0.1 * c.depth + c.filterMod, 0, 1);
    p.earlyLate = clampd (p.earlyLate + 0.22 * c.depth, 0, 1);
    p.erTime   *= 1.0 + 0.5 * c.depth;
    p.width     = clampd (p.width * (1.0 + 0.6 * c.width) * lerp (0.3, 1.0, bl) + c.widthMod, 0, 2.2);
    p.bloom     = clampd (p.bloom + c.bloom * c.bloom * 0.95, 0, 1);
    p.tail.level *= lerp (0.12, 1.0, bl); p.core.level *= lerp (0.55, 1.0, bl);
    p.size      = clampd ((p.size + c.sizeMod) * lerp (0.82, 1.0, bl) * (1.0 + 0.12 * c.depth), 0.2, 2.2);
    p.freeze    = c.fzReverb;
}
static void layers (NetParams& p, const float* v)
{
    LayerParams* l[] = { &p.early, &p.core, &p.tail };
    for (int i = 0; i < 3; ++i)
    { l[i]->level = dbToGain (v[P::layer (i, Ly::Level)]); l[i]->decay = v[P::layer (i, Ly::Decay)] * 0.01; l[i]->damp = v[P::layer (i, Ly::Damp)] * 0.006; l[i]->width = v[P::layer (i, Ly::Width)] * 0.01; }
}

// ------------------------------------------------------------------------------------- SPRING
void SpringTank::prepare (double sampleRate)
{
    fs = sampleRate; str = std::clamp ((int) std::round (fs / 9000.0), 2, 24);       // dispersion transition near 4.5 kHz
    for (auto& d : dl) d.prepare ((int) (0.14 * fs));
    apx.assign ((size_t) (kStages * kSprings * 32), 0); apy = apx; reset();
}
void SpringTank::reset() { for (auto& d : dl) d.clearNow(); std::fill (apx.begin(), apx.end(), 0.0); std::fill (apy.begin(), apy.end(), 0.0); for (int i = 0; i < kSprings; ++i) lp[i] = lp2[i] = hp[i] = 0; started = false; }
void SpringTank::beginClear() { for (auto& d : dl) d.beginClear(); std::fill (apx.begin(), apx.end(), 0.0); std::fill (apy.begin(), apy.end(), 0.0); for (int i = 0; i < kSprings; ++i) lp[i] = lp2[i] = hp[i] = 0; started = false; }
bool SpringTank::clearSome (int n) { bool a = true; for (auto& d : dl) a &= d.clearSome (n); return a; }
void SpringTank::update (double t60, double size, double damping, double diffusion, double modDepth, double modHz)
{
    static const double ms[kSprings] = { 33.1, 36.7, 41.9, 45.3 };
    const double coef = lerp (0.42, 0.66, diffusion), chainDelay = kStages * str * (1 - coef) / (1 + coef) / fs;
    const double loop = 0.039 * (0.5 + size) + chainDelay, g = std::min (0.985, std::pow (10.0, -3.0 * loop / t60));
    const double c = std::exp (-2 * kPi * lerp (6200, 1700, damping) / fs);
    if (! started) { fb.snap (g); a.snap (coef); co.snap (c); }
    fb.set (g); a.set (coef); co.set (c);
    for (int i = 0; i < kSprings; ++i)
    {
        ph[i] += modHz * (1 + 0.17 * i) * kCtl / fs; ph[i] -= std::floor (ph[i]);
        const double t = ms[i] * 0.001 * fs * (0.5 + size) + 3 + modDepth * 0.0009 * fs * (1 + std::sin (2 * kPi * ph[i]));
        if (! started) cur[i] = t;
        inc[i] = clampd ((t - cur[i]) * 0.05, -8, 8) / kCtl;
    }
    started = true;
}
void SpringTank::process (double inL, double inR, double& l, double& r)
{
    const double g = fb.next(), k = a.next(), c = co.next(); double x[kSprings];
    const int rp = ringPos, dp = (ringPos - str) & 31; ringPos = (ringPos + 1) & 31;
    for (int i = 0; i < kSprings; ++i) { cur[i] += inc[i]; x[i] = ((i & 1) ? inR : inL) - g * dl[i].readCubic (cur[i]); }
    double* X = apx.data(); double* Y = apy.data();
    for (int s = 0; s < kStages; ++s)
    {
        double* xr = X + (s * 32 + rp) * kSprings; double* yr = Y + (s * 32 + rp) * kSprings; const double* xd = X + (s * 32 + dp) * kSprings; const double* yd = Y + (s * 32 + dp) * kSprings;
        for (int i = 0; i < kSprings; ++i) { const double y = k * x[i] + xd[i] - k * yd[i]; xr[i] = x[i]; yr[i] = y; x[i] = y; }
    }
    const double hc = 1.0 - std::exp (-2 * kPi * 90 / fs);
    for (int i = 0; i < kSprings; ++i)
    {
        lp[i] = x[i] + c * (lp[i] - x[i]); lp2[i] = lp[i] + c * (lp2[i] - lp[i]); hp[i] += hc * (lp2[i] - hp[i]);
        x[i] = lp2[i] - hp[i]; dl[i].write (safeLimit (x[i], 3, 3));
    }
    l = x[0] + 0.8 * x[2] + 0.25 * x[1]; r = x[1] + 0.8 * x[3] + 0.25 * x[0];
}

// ------------------------------------------------------------------------------------- ANALOG
void AnalogVoice::prepare (double sampleRate)
{
    fs = sampleRate; pre.prepare (fs); net.prepare (fs); spring.prepare (fs);
    for (int c = 0; c < 2; ++c) { lo[c].setHz (260, fs); hi[c].setHz (3800, fs); dc[c].prepare (fs); }
    select (0); reset();
}
void AnalogVoice::reset() { pre.reset(); net.reset(); spring.reset(); std::memset (disp, 0, sizeof disp); for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); dc[c].reset(); } }
void AnalogVoice::beginClear() { pre.beginClear(); net.beginClear(); spring.beginClear(); std::memset (disp, 0, sizeof disp); for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); dc[c].reset(); } }
bool AnalogVoice::clearSome (int n) { bool a = pre.clearSome (n); a &= net.clearSome (n); a &= spring.clearSome (n); return a; }
void AnalogVoice::select (int a)
{
    algo = a;
    static const NetVoicing voi[] = {
        //  core  tail  spread diff  erShape erLvl seed
        {   9.0,  19.0, 3.4,  3.2,  1.8,    0.75, 11 },    // plate: very short, irregular, immediately dense
        {  17.0,  31.0, 2.3,  4.1,  1.2,    0.35, 23 },    // spring: network is only the case around the tank
        {  19.0,  37.0, 2.5,  5.6,  1.45,   1.05, 37 },    // chamber
        {  13.0,  26.0, 2.7,  4.4,  1.25,   1.25, 53 } };  // room
    net.setVoicing (voi[algo]);
}
void AnalogVoice::update (const EngineContext& c)
{
    const float* v = c.v; const int ch = (int) v[P::AnChar];
    static const double er[] = { 0.014, 0.022, 0.062, 0.036 }, sz[] = { 0.9, 0.9, 1.0, 0.8 };
    NetParams p; layers (p, v);
    p.t60 = v[P::AnDecay]; p.size = (0.35 + 1.25 * v[P::AnSize] * 0.01) * sz[algo]; p.density = v[P::AnDensity] * 0.01; p.diffusion = v[P::AnDiff] * 0.01;
    p.damping = clampd (v[P::AnDamp] * 0.01 + (ch == 2 ? 0.2 : ch == 0 ? 0.04 : -0.06), 0, 1); p.lowMult = ch == 1 ? 0.8 : 0.92;
    p.modMs = v[P::AnModD] * 0.01 * 0.9; p.modHz = v[P::AnModR]; p.sat = v[P::AnSat] * 0.01 * 0.45; p.earlyLate = v[P::AnEL] * 0.01; p.width = v[P::AnWidth] * 0.01; p.erTime = er[algo];
    shape (p, c); net.update (p);
    spring.update (p.t60, p.size * 0.6, p.damping, p.diffusion, v[P::AnModD] * 0.01, p.modHz);
    pre.update ((v[P::AnPre] + 18.0 * std::max (0.0, c.depth)) * 0.001 * fs);
    drive.set (v[P::AnSat] * 0.01 * 2.5); warm.set (ch == 0 ? 0.35 : ch == 2 ? 0.22 : 0.0); dark.set (ch == 2 ? 0.75 : ch == 0 ? 0.22 : 0.0);
}
void AnalogVoice::process (double* L, double* R, int n)
{
    for (int i = 0; i < n; ++i)
    {
        double x[2] = { L[i], R[i] }; pre.process (x[0], x[1]);
        const double d = drive.next();
        for (int c = 0; c < 2; ++c)
        {
            x[c] = lerp (x[c], (softSat (x[c] + 0.08, d) - softSat (0.08, d)) * (1 + 0.25 * d), std::min (1.0, d));   // asymmetric: adds even harmonics
            if (algo == 0) for (auto& s : disp[c]) { const double y = -0.7 * x[c] + s[0] + 0.7 * s[1]; s[0] = x[c]; s[1] = y; x[c] = y; }
        }
        tl[i] = x[0]; tr[i] = x[1];
        if (algo == 1) spring.process (x[0], x[1], sl[i], sr[i]); else sl[i] = sr[i] = 0;
    }
    if (algo == 1) for (int i = 0; i < n; ++i) { tl[i] = 0.35 * tl[i] + 0.17 * sl[i]; tr[i] = 0.35 * tr[i] + 0.17 * sr[i]; }
    net.process (tl, tr, L, R, n);
    for (int i = 0; i < n; ++i)
    {
        const double sm = algo == 1 ? 1.0 : 0.0, w = warm.next(), dk = dark.next();
        double y[2] = { L[i] * (1 - 0.35 * sm) + sm * 0.38 * sl[i], R[i] * (1 - 0.35 * sm) + sm * 0.38 * sr[i] };
        for (int c = 0; c < 2; ++c) { const double l = lo[c].lp (y[c]), h = y[c] - hi[c].lp (y[c]); y[c] = dc[c].process (y[c] + w * l - dk * h); }
        L[i] = y[0]; R[i] = y[1];
    }
}

// ------------------------------------------------------------------------------------ DIGITAL
struct SpaceDef { NetVoicing v; double decay, size, er, mod, damp, low, pre; };
static const SpaceDef kSpaces[] = {
    //  core  tail  spr  diff  erS   erL   seed   decay  size  erT    mod  damp   low   pre(ms)
    { { 11.0, 21.0, 2.9, 3.6,  1.2,  1.25, 101 }, 0.45,  0.65, 0.030, 0.6, 0.10,  0.80, 0 },
    { { 23.0, 47.0, 2.4, 6.8,  1.35, 1.0,  113 }, 1.0,   1.0,  0.085, 1.0, 0.0,   0.95, 6 },
    { { 31.0, 63.0, 2.3, 9.4,  1.15, 0.8,  127 }, 1.7,   1.2,  0.140, 0.9, 0.08,  1.0,  16 },
    { { 21.0, 43.0, 2.5, 6.0,  1.5,  1.15, 139 }, 0.85,  1.0,  0.072, 0.7, 0.04,  1.0,  9 },
    { { 19.0, 53.0, 2.6, 7.7,  1.3,  0.7,  151 }, 1.2,   1.1,  0.090, 4.5, -0.05, 0.9,  4 },
    { { 29.0, 59.0, 2.4, 8.6,  1.3,  0.6,  163 }, 14.0,  1.15, 0.110, 1.6, -0.12, 1.0,  8 } };

void DigitalVoice::prepare (double sampleRate)
{
    fs = sampleRate; pre.prepare (fs); net.prepare (fs);
    static const double ms[2][3] = { { 3.7, 7.9, 13.1 }, { 5.3, 9.7, 11.3 } };
    for (int c = 0; c < 2; ++c) { dc[c].prepare (fs); for (int i = 0; i < 3; ++i) deco[c][i].prepare ((int) (ms[c][i] * 0.001 * fs)); }
    select (1); reset();
}
void DigitalVoice::reset() { pre.reset(); net.reset(); for (int c = 0; c < 2; ++c) { dc[c].reset(); for (auto& a : deco[c]) a.d.clearNow(); } }
void DigitalVoice::beginClear() { pre.beginClear(); net.beginClear(); for (int c = 0; c < 2; ++c) { dc[c].reset(); for (auto& a : deco[c]) a.d.beginClear(); } }
bool DigitalVoice::clearSome (int n) { bool a = pre.clearSome (n); a &= net.clearSome (n); for (int c = 0; c < 2; ++c) for (auto& x : deco[c]) a &= x.d.clearSome (n); return a; }
void DigitalVoice::select (int c) { chr = c; net.setVoicing (kSpaces[chr].v); }
void DigitalVoice::update (const EngineContext& c)
{
    const float* v = c.v;
    const auto& s = kSpaces[chr]; const double dep = v[P::DgDepth] * 0.01;
    NetParams p; layers (p, v);
    p.t60 = std::min (400.0, v[P::DgDecay] * s.decay); p.size = (0.35 + 1.25 * v[P::DgSize] * 0.01) * s.size; p.density = v[P::DgDensity] * 0.01; p.diffusion = v[P::DgDiff] * 0.01;
    p.damping = clampd (v[P::DgDamp] * 0.01 + s.damp + 0.14 * (dep - 0.5), 0, 1); p.lowMult = s.low; const double m = v[P::DgMod] * 0.01;
    p.modMs = m * 0.55 * s.mod; p.modHz = 0.25 + 0.9 * m; p.sat = 0.05; p.earlyLate = clampd (v[P::DgEL] * 0.01 + 0.25 * (dep - 0.5), 0, 1); p.width = v[P::DgWidth] * 0.01;
    p.erTime = s.er * (0.5 + dep); p.bloom = 0.3 * dep;
    shape (p, c); net.update (p);
    pre.update ((v[P::DgPre] + s.pre + 30 * dep + 18.0 * std::max (0.0, c.depth)) * 0.001 * fs);
    decoAmt.set (clampd (0.35 * v[P::DgWidth] * 0.01, 0, 0.7));
}
void DigitalVoice::process (double* L, double* R, int n)
{
    for (int i = 0; i < n; ++i) { tl[i] = L[i]; tr[i] = R[i]; pre.process (tl[i], tr[i]); }
    net.process (tl, tr, L, R, n);
    for (int i = 0; i < n; ++i)
    {
        const double a = decoAmt.next();
        double dl = L[i], dr = R[i]; for (auto& x : deco[0]) dl = x.process (dl, 0.55); for (auto& x : deco[1]) dr = x.process (dr, 0.55);
        const double side = 0.5 * (dl - dr);        // decorrelated signal feeds only the side channel, so the mono sum is unaffected
        L[i] = 1.3 * dc[0].process (L[i] + a * side); R[i] = 1.3 * dc[1].process (R[i] - a * side);
    }
}

// ------------------------------------------------------------------------------- EXPERIMENTAL
void ExperimentalEngine::prepare (double sampleRate)
{
    fs = sampleRate; pre.prepare (fs); net.prepare (fs); grain.prepare (fs); spec.prepare (fs);
    net.setVoicing ({ 27.0, 57.0, 2.5, 8.1, 1.2, 0.6, 211 });
    static const double ms[2][4] = { { 61, 97, 143, 211 }, { 67, 89, 151, 199 } };
    for (int c = 0; c < 2; ++c)
    {
        fbk[c].prepare (kCtl + 8); revBuf[c].prepare ((int) (2.2 * fs)); driftDl[c].prepare ((int) (0.06 * fs)); fbHp[c].setHz (70, fs); dc[c].prepare (fs);
        for (int i = 0; i < 4; ++i) blur[c][i].prepare ((int) (ms[c][i] * 0.001 * fs));
    }
    reset();
}
void ExperimentalEngine::reset()
{
    pre.reset(); net.reset(); grain.reset(); spec.reset(); rng.seed (0x51DEu); revPh = driftPh = varV = varT = 0;
    for (int c = 0; c < 2; ++c) { fbk[c].clearNow(); revBuf[c].clearNow(); driftDl[c].clearNow(); fbHp[c].reset(); dc[c].reset(); for (auto& a : blur[c]) a.d.clearNow(); }
}
void ExperimentalEngine::beginClear()
{
    pre.beginClear(); net.beginClear(); grain.beginClear(); spec.reset();
    for (int c = 0; c < 2; ++c) { fbk[c].clearNow(); revBuf[c].beginClear(); driftDl[c].beginClear(); fbHp[c].reset(); dc[c].reset(); for (auto& a : blur[c]) a.d.beginClear(); }
}
bool ExperimentalEngine::clearSome (int n)
{
    bool a = pre.clearSome (n); a &= net.clearSome (n); a &= grain.clearSome (n * 4);
    for (int c = 0; c < 2; ++c) { a &= revBuf[c].clearSome (n); a &= driftDl[c].clearSome (n); for (auto& x : blur[c]) a &= x.d.clearSome (n); }
    return a;
}
void ExperimentalEngine::update (const EngineContext& c)
{
    const float* v = c.v; const auto pc = [v] (int i) { return v[i] * 0.01; };
    NetParams p; layers (p, v);
    if (rng.uni() < 0.004) varT = rng.bi();
    varV += (varT - varV) * 0.002;
    p.t60 = clampd (v[P::ExDecay] * std::pow (2.0, varV * 2.2 * pc (P::TmVarDecay)), 0.1, 60);
    p.size = (0.35 + 1.25 * pc (P::ExSize)) * 1.05; p.density = pc (P::ExDensity); p.diffusion = pc (P::ExDiff); p.damping = pc (P::ExDamp); p.lowMult = 0.95;
    p.modMs = pc (P::ExMod) * 1.1 + pc (P::TmDrift) * 0.7; p.modHz = 0.2 + 0.7 * pc (P::ExMod); p.sat = 0.1; p.earlyLate = 0.8; p.width = pc (P::ExWidth); p.erTime = 0.09;
    shape (p, c); net.update (p);
    pre.update ((v[P::ExPre] + 18.0 * std::max (0.0, c.depth)) * 0.001 * fs);

    GrainParams g;
    g.sizeMs = v[P::GrSize]; g.density = v[P::GrDensity] * lerp (0.4, 1.0, c.lane[LDensity]); g.scatter = pc (P::GrScatter); g.position = pc (P::GrPos); g.pitch = v[P::GrPitch]; g.pitchRnd = pc (P::GrPitchRnd);
    g.reverse = (int) v[P::GrRev]; g.revProb = pc (P::GrRevProb); g.direction = (int) v[P::GrDir]; g.feedback = std::min (0.95, pc (P::GrFb)); g.spread = pc (P::GrSpread); g.bufferSec = v[P::GrBuffer];
    g.freeze = c.fzGrain; g.stretch = pc (P::TmStretch); g.warp = pc (P::TmWarp); g.timeScatter = pc (P::TmScatter); g.drift = pc (P::TmDrift);
    grain.update (g);

    SpectralParams s; s.order = 10 + (int) v[P::SpSize]; s.freeze = c.fzSpectral; s.blur = pc (P::SpBlur); s.decay = pc (P::SpDecay); s.feedback = std::min (0.9, pc (P::SpFb)); s.shiftHz = v[P::SpShift];
    s.spread = pc (P::SpSpread); s.pitch = v[P::SpPitch]; s.harm = pc (P::SpHarm); s.density = pc (P::SpDensity); s.lo = v[P::SpLo]; s.hi = v[P::SpHi]; s.texture = 0.35 * pc (P::TmBlur);
    spec.update (s);

    gF.set (pc (P::ExFdn)); gG.set (pc (P::GrMix) * c.lane[LGranular] * 1.2); gS.set (pc (P::SpMix) * c.lane[LSpectral] * 1.3);
    // Loop gain of the granular/spectral -> FDN path is normalised by the FDN energy gain, so long decays stay bounded.
    const double e = std::sqrt (1.0 - std::pow (10.0, -6.0 * 0.09 / p.t60));
    inject.set (0.55 * e * (c.fzReverb ? 0.0 : 1.0)); revMix.set (pc (P::TmReverse)); blurMix.set (pc (P::TmBlur) * 0.85);
    driftPh += kCtl / fs * 0.23; driftPh -= std::floor (driftPh);
    const double dT = 4 + pc (P::TmDrift) * 0.011 * fs * (1 + 0.7 * std::sin (2 * kPi * driftPh) + 0.3 * std::sin (2 * kPi * driftPh * 3 + 1.0)); driftInc = clampd ((dT - driftCur) * 0.1, -6, 6) / kCtl;
}
void ExperimentalEngine::process (double* L, double* R, int n)
{
    for (int i = 0; i < n; ++i)
    {
        il[i] = L[i]; ir[i] = R[i]; pre.process (il[i], ir[i]);
        const double k = inject.next();
        // written later in this chunk, so the read offset shrinks by i: always exactly kCtl samples of loop delay
        tl[i] = il[i] + k * fbk[0].read (kCtl - i); tr[i] = ir[i] + k * fbk[1].read (kCtl - i);
    }
    net.process (tl, tr, fl, fr, n);
    double xl[kCtl], xr[kCtl];
    for (int i = 0; i < n; ++i) { xl[i] = 0.7 * il[i] + 0.8 * fl[i]; xr[i] = 0.7 * ir[i] + 0.8 * fr[i]; }
    grain.process (xl, xr, gl, gr, n);
    for (int i = 0; i < n; ++i) { xl[i] = 0.4 * il[i] + 0.8 * fl[i] + 0.6 * gl[i]; xr[i] = 0.4 * ir[i] + 0.8 * fr[i] + 0.6 * gr[i]; }
    spec.process (xl, xr, sl, sr, n);

    const int seg = (int) (0.55 * fs);
    for (int i = 0; i < n; ++i)
    {
        const double a = gF.next(), b = gG.next(), c = gS.next(), rm = revMix.next(), bm = blurMix.next();
        double y[2] = { a * fl[i] + b * gl[i] + c * sl[i], a * fr[i] + b * gr[i] + c * sr[i] };
        const double fbx[2] = { b * gl[i] + c * sl[i], b * gr[i] + c * sr[i] };
        revPh += 1.0; if (revPh >= seg) revPh -= seg;
        driftCur += driftInc;
        for (int ch = 0; ch < 2; ++ch)
        {
            fbk[ch].write (fbHp[ch].hp (safeLimit (fbx[ch], 0.35, 0.35)));
            // reverse: two half-overlapped heads run backwards through the last 1.1 s
            revBuf[ch].write (y[ch]); double rv = 0;
            for (int h = 0; h < 2; ++h) { double q = revPh + h * seg * 0.5; if (q >= seg) q -= seg; const double w = std::sin (kPi * q / seg); rv += w * w * revBuf[ch].read (1 + (int) (2 * q)); }
            y[ch] += rm * (1.35 * rv - y[ch]);
            double z = y[ch]; for (auto& s : blur[ch]) z = s.process (z, 0.62);
            y[ch] += bm * (1.1 * z - y[ch]);
            driftDl[ch].write (y[ch]); y[ch] = driftDl[ch].readCubic (std::max (2.0, driftCur));
        }
        L[i] = dc[0].process (y[0]); R[i] = dc[1].process (y[1]);
    }
}
} // namespace ta
