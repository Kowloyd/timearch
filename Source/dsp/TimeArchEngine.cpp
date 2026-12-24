#include "TimeArchEngine.h"

namespace ta
{
TimeArchEngine::TimeArchEngine() : raw (P::Count), lastRaw (P::Count), tgt (P::Count), cur (P::Count), lastN (P::Count), eff (P::Count), off (P::Count)
{
    for (auto& s : slots) s = std::vector<std::atomic<float>> (P::Count);
    const auto& t = paramTable(); for (size_t i = 0; i < P::Count; ++i) raw[i].store (t[i].def);
    br[EA].eng = &analog; br[ED].eng = &digital; br[EX].eng = &experimental;
}

void TimeArchEngine::prepare (double sampleRate)
{
    fs = sampleRate; smoothK = 1 - std::exp (-kCtl / (0.02 * fs));
    for (int e = 0; e < kNumEngines; ++e) { br[e].eng->prepare (fs); br[e].deg.prepare (fs, 77u + (uint32_t) e * 991u); br[e].phys.prepare (fs); for (auto& f : br[e].bodyLp) f.setHz (420, fs); }
    globalPhys.prepare (fs); body.prepare (fs); fx.prepare (fs); time.prepare (fs); matrix.prepare (fs); xover.prepare (fs); routeFade.prepare (fs, 30); presetFade.prepare (fs, 25);
    reset();
}
void TimeArchEngine::reset()
{
    for (auto& b : br)
    {
        b.eng->reset(); b.deg.reset(); b.phys.reset(); b.state = Branch::Idle; b.quiet = b.peak = 0; b.sleeping = false; b.gate.snap (0); for (auto& f : b.bodyLp) f.reset(); std::memset (b.out, 0, sizeof b.out);
    }
    globalPhys.reset(); body.reset(); fx.reset(); time.reset(); motion.reset(); seq.reset(); matrix.reset(); sources.reset(); clock.beats = 0; routeFade.g = presetFade.g = 1; routeFade.pending = presetFade.pending = false;
    std::fill (off.begin(), off.end(), 0.0f); direct = {}; first = true; phase = 0; inPeak = outPeak = 0; for (int i = 0; i < 3; ++i) { fzState[i] = fzPrev[i] = false; fzTimer[i] = 0; }
}

void TimeArchEngine::storeMorph (int s, const float* plain)
{
    const auto& t = paramTable(); for (size_t i = 0; i < P::Count; ++i) slots[(size_t) s][i].store (t[i].toNorm (plain[i]), std::memory_order_relaxed);
    filled[(size_t) s].store (true, std::memory_order_release);
}
void TimeArchEngine::clearMorph (int s) { filled[(size_t) s].store (false); }

void TimeArchEngine::noteOn (int note)
{
    midiNote = true;
    if (note >= 36 && note <= 38) { bool& f = midiFz[note - 36]; f = eff[P::FzMode] > 0.5f && eff[P::FzMode] < 1.5f ? true : ! f; }
}
void TimeArchEngine::noteOff (int note) { if (note >= 36 && note <= 38 && eff[P::FzMode] > 0.5f && eff[P::FzMode] < 1.5f) midiFz[note - 36] = false; }
void TimeArchEngine::controlChange (int cc, int value) { if (cc == (int) std::lround (eff[P::MidiCC])) midiCC = value / 127.0; }

double TimeArchEngine::tailSeconds() const { return raw[P::FzReverb].load() + raw[P::FzGrain].load() + raw[P::FzSpectral].load() > 0.5f ? 3600.0 : std::max ({ raw[P::AnDecay].load(), raw[P::DgDecay].load() * 2, raw[P::ExDecay].load() * 2 }) + 2.0; }

void TimeArchEngine::readParameters (bool snap)
{
    const auto& t = paramTable();
    int sl[kMorphSlots], ns = 0; for (int i = 0; i < kMorphSlots; ++i) if (filled[(size_t) i].load (std::memory_order_acquire)) sl[ns++] = i;
    const bool morph = raw[P::MorphOn].load (std::memory_order_relaxed) > 0.5f && ns >= 2;
    double pos = 0; int a = 0, b = 0;
    if (morph) { pos = clampd (cur[P::MorphPos] + off[P::MorphPos], 0, 1) * (ns - 1); const int k = std::min ((int) pos, ns - 2); pos -= k; a = sl[k]; b = sl[k + 1]; vis.morph.store ((float) (k + pos)); }
    for (size_t i = 0; i < P::Count; ++i)
    {
        const auto& d = t[i]; const float r = raw[i].load (std::memory_order_relaxed);
        if (morph && d.morphable)
        {
            const float x = slots[(size_t) a][i].load (std::memory_order_relaxed), y = slots[(size_t) b][i].load (std::memory_order_relaxed);
            tgt[i] = d.discrete() ? (pos < 0.5 ? x : y) : (float) lerp (x, y, pos); lastRaw[i] = -1e9f;
        }
        else if (r != lastRaw[i] || snap) { lastRaw[i] = r; tgt[i] = d.toNorm (r); }
        if (d.discrete()) { if (tgt[i] != lastN[i] || snap) { cur[i] = lastN[i] = tgt[i]; eff[i] = d.toPlain (tgt[i]); } continue; }
        const float df = tgt[i] - cur[i]; cur[i] = snap || std::abs (df) < 1e-6f ? tgt[i] : cur[i] + df * (float) smoothK;
        float n = std::min (1.0f, std::max (0.0f, cur[i] + off[i]));
        if (n != lastN[i] || snap) { lastN[i] = n; eff[i] = d.toPlain (n); }
    }
}

void TimeArchEngine::tick()
{
    if (hold.load (std::memory_order_acquire)) presetFade.request();
    if (first) { readParameters (true); presetFade.done(); }
    else if (presetFade.pending) { if (presetFade.ready() && ! hold.load()) { readParameters (true); presetFade.done(); } }
    else readParameters (false);
    const float* v = eff.data();

    // Freeze state machine. Capture waits for signal (-50 dBFS), records for Capture Time and then freezes.
    bool fzEdge = false; const int fzMode = (int) v[P::FzMode];
    for (int i = 0; i < 3; ++i)
    {
        const bool want = v[P::FzReverb + i] > 0.5f || midiFz[i];
        if (! want) { fzState[i] = false; fzTimer[i] = 0; }
        else if (! fzState[i]) { if (fzMode != 2 || fzTimer[i] > 0 || inPeak > 0.003) fzTimer[i] += kCtl / fs; if (fzMode != 2 || fzTimer[i] >= v[P::FzCapture]) fzState[i] = true; }
        fzEdge |= fzState[i] && ! fzPrev[i]; fzPrev[i] = fzState[i];
    }
    clock.update (transport, fs);
    const double pk = inPeak; inPeak *= 0.5;
    time.update (v, transport, pk, midiNote, fzEdge, direct.timePos, direct.timeRate); midiNote = false;
    if (transport.playing) { transport.seconds += kCtl / fs; transport.ppq += kCtl / fs * transport.bpm / 60; }
    motion.update (v, clock.beats, fs);
    const bool onset = time.triggeredThisTick();
    if (v[P::SqOn] > 0.5f) seq.update (v, clock.beats, fs, onset); else seq.reset();
    sources.update (v, clock.beats, pk, midiCC, seq.value(), motion.value(), fs);
    std::fill (off.begin(), off.end(), 0.0f); matrix.update (v, sources.value, off.data(), direct);

    // Macros
    const auto mac = [v] (int i) { return v[i] * 0.02 - 1.0; };
    EngineContext ctx; ctx.v = v; ctx.mass = mac (P::Mass); ctx.density = mac (P::Density); ctx.depth = mac (P::Depth); ctx.width = mac (P::Wide); ctx.bloom = v[P::Bloom] * 0.01;
    ctx.fzReverb = fzState[0]; ctx.fzGrain = fzState[1]; ctx.fzSpectral = fzState[2];
    const double bodyAmt = v[P::Body] * 0.02 + 0.35 * std::max (0.0, ctx.mass);

    const double md = v[P::RmOn] > 0.5f ? v[P::RmDepth] * 0.01 : 0.0, mv = motion.value(); const int mt = (int) v[P::RmTarget];
    bool act[3]; for (int e = 0; e < 3; ++e) act[e] = v[e == 0 ? P::AnOn : e == 1 ? P::DgOn : P::ExOn] > 0.5f;
    bool chain[3]; for (int e = 0; e < 3; ++e) chain[e] = act[e] && ! ((int) v[P::RouteMode] == 1 && v[P::ret (e, Rt::Bypass)] > 0.5f);     // a bypassed engine drops out of a serial chain
    const RoutingGraph want = RoutingGraph::build (v, chain);
    if (first || ! want.sameTopology (graph)) { if (! first) routeFade.request(); if (first || routeFade.ready()) { graph = want; routeFade.done(); if (first) routeFade.g = 1; } }
    else { graph = want; routeFade.done(); }
    if (graph.split) xover.update (v);

    bool solo = false; for (int e = 0; e < 3; ++e) solo |= act[e] && v[P::ret (e, Rt::Solo)] > 0.5f;
    int activeBits = 0;
    for (int e = 0; e < 3; ++e)
    {
        Branch& b = br[e]; const float* r = v + P::ret (e, 0);
        if (act[e] && b.state == Branch::Idle) b.state = Branch::Running;
        if (! act[e] && b.state == Branch::Running && b.gate.v < 1e-5) { b.state = Branch::Clearing; b.eng->beginClear(); b.deg.reset(); b.phys.reset(); }
        if (b.state == Branch::Clearing && b.eng->clearSome (1024)) b.state = Branch::Idle;
        b.gate.set (act[e] && b.state == Branch::Running ? 1 : 0); b.gate.inc = clampd (b.gate.inc, -1 / (0.03 * fs), 1 / (0.03 * fs));
        const double g = r[Rt::Level] <= -59.5f || r[Rt::Mute] > 0.5f || (solo && r[Rt::Solo] < 0.5f) ? 0.0 : dbToGain (r[Rt::Level]);
        const double pan = r[Rt::Pan] * 0.01, on = v[P::RmA + e] > 0.5f ? md : 0.0;
        b.level.set (g * (mt == 0 ? 1 - on * (1 - mv) : 1.0) * (r[Rt::Phase] > 0.5f ? -1 : 1)); b.width.set (r[Rt::Width] * 0.01); b.panL.set (std::min (1.0, 1 - pan)); b.panR.set (std::min (1.0, 1 + pan));
        b.bypass.set (r[Rt::Bypass] > 0.5f ? 1 : 0);
        for (int f = 0; f < 3; ++f) edgeG[f][e].set (graph.edge[f][e]);
        inGn[e].set (graph.in[e]);
        for (int l = 0; l < kNumLanes; ++l) { ctx.lane[l] = time.lanes (e)[l]; vis.lanes[e][l].store ((float) ctx.lane[l], std::memory_order_relaxed); }
        b.bodyCut.set (0.75 * (1 - ctx.lane[LBody]));
        if (b.state == Branch::Running)
        {
            activeBits |= 1 << e;
            ctx.filterMod = mt == 1 ? on * (0.5 - mv) * 0.9 : 0; ctx.sizeMod = mt == 2 ? on * (mv - 0.5) * 0.5 : 0; ctx.widthMod = mt == 3 ? on * (mv - 0.5) * 2.0 : 0;
            if (! b.sleeping) b.eng->update (ctx);
            b.phys.update (v + P::phys (e + 1, 0), ctx.lane[LBody] * (0.6 + 0.4 * v[P::Body] * 0.02));
            b.deg.update (v + P::deg (e, 0), ctx.lane[LDegrade], mt == 4 ? on * (mv - 0.5) : 0, onset);
        }
    }
    globalPhys.update (v + P::phys (0, 0), 0.6 + 0.4 * v[P::Body] * 0.02);
    body.update (v + P::BdOn, bodyAmt); fx.update (v); fxFull = v[P::FxScope] > 0.5f;

    const double m = clampd (v[P::Mix] * 0.01, 0, 1);
    const std::pair<Ramp*, double> rs[] = { { &inG, dbToGain (v[P::InGain]) }, { &outG, dbToGain (v[P::OutGain]) }, { &dryG, m >= 1 ? 0 : std::cos (m * kPi / 2) }, { &wetG, std::sin (m * kPi / 2) },
                                            { &trim, dbToGain (v[P::WetTrim]) * 1.5 }, { &wetW, v[P::Width_] * 0.01 }, { &bypG, bypassed ? 1.0 : 0.0 } };
    for (auto& r : rs) { if (first) r.first->snap (r.second); r.first->set (r.second); }
    if (first) for (int e = 0; e < 3; ++e) { inGn[e].snap (graph.in[e]); for (int f = 0; f < 3; ++f) edgeG[f][e].snap (graph.edge[f][e]); br[e].width.snap (br[e].width.v + br[e].width.inc * kCtl); }
    first = false;

    int rej = 0; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (graph.rejected[i][j]) rej |= 1 << (i * 3 + j);
    const auto st = [] (auto& a, auto x) { a.store (x, std::memory_order_relaxed); };
    st (vis.time, (float) time.time()); st (vis.inPeak, (float) pk); st (vis.outPeak, (float) outPeak); outPeak *= 0.995; st (vis.gr, (float) fx.gainReductionDb()); st (vis.motion, (float) mv);
    st (vis.seqStep, seq.step()); st (vis.grains, experimental.granular().activeGrains()); st (vis.freezeBits, (int) fzState[0] | (int) fzState[1] << 1 | (int) fzState[2] << 2); st (vis.activeBits, activeBits); st (vis.rejectedBits, rej);
    for (int i = 0; i < kNumSources; ++i) st (vis.source[i], (float) sources.value[i]);
}

void TimeArchEngine::chunk (double* L, double* R, int n)
{
    double dry[2][kCtl], in[2][kCtl], wet[2][kCtl] {}, band[3][2][kCtl], by_[kCtl];
    for (int i = 0; i < n; ++i)
    {
        dry[0][i] = L[i]; dry[1][i] = R[i]; const double g = inG.next(), by = bypG.next();
        L[i] *= g; R[i] *= g; in[0][i] = L[i] * (1 - by); in[1][i] = R[i] * (1 - by); by_[i] = by;
        inPeak = std::max (inPeak, std::max (std::abs (in[0][i]), std::abs (in[1][i])));
    }
    globalPhys.process (in[0], in[1], n);
    if (graph.split) for (int i = 0; i < n; ++i) { double b[3][2]; xover.process (in[0][i], in[1][i], b); for (int e = 0; e < 3; ++e) for (int c = 0; c < 2; ++c) band[e][c][i] = b[e][c]; }

    for (int k = 0; k < 3; ++k)
    {
        const int e = graph.order[k]; Branch& b = br[e]; double x[2][kCtl], byIn[2][kCtl]; double pIn = 0;
        for (int i = 0; i < n; ++i)
        {
            const double g = inGn[e].next(), e0 = edgeG[0][e].next(), e1 = edgeG[1][e].next(), e2 = edgeG[2][e].next();
            for (int c = 0; c < 2; ++c) { x[c][i] = g * (graph.split ? band[e][c][i] : in[c][i]) + e0 * br[0].out[c][i] + e1 * br[1].out[c][i] + e2 * br[2].out[c][i]; pIn = std::max (pIn, std::abs (x[c][i])); }
        }
        if (b.state != Branch::Running) { std::memset (b.out, 0, sizeof b.out); for (int i = 0; i < n; ++i) { b.gate.next(); b.level.next(); b.bypass.next(); b.width.next(); b.panL.next(); b.panR.next(); b.bodyCut.next(); } vis.enginePeak[e].store (0); continue; }
        std::memcpy (byIn, x, sizeof x);
        // An engine that has been silent for longer than any of its internal buffers stops processing until signal returns.
        if (pIn > 1e-7) { b.quiet = 0; b.sleeping = false; }
        else if (! fzState[0] && ! fzState[1] && ! fzState[2]) { if (b.peak > 2e-6) b.quiet = 0; else b.quiet += n / fs; if (b.quiet > (e == EX ? 12.0 : 1.5)) b.sleeping = true; }
        else b.sleeping = false;
        if (! b.sleeping)
        {
            b.phys.process (x[0], x[1], n); b.eng->process (x[0], x[1], n);
            for (int i = 0; i < n; ++i) { const double bc = b.bodyCut.next(); for (int c = 0; c < 2; ++c) x[c][i] -= bc * b.bodyLp[c].lp (x[c][i]); }
            b.deg.process (x[0], x[1], n);
        }
        else std::memset (x, 0, sizeof x);
        double p = 0, chk = 0; for (int i = 0; i < n; ++i) { p = std::max (p, std::max (std::abs (x[0][i]), std::abs (x[1][i]))); chk += x[0][i] + x[1][i]; }
        if (! std::isfinite (chk) || p > 64.0)          // recovery: isolate the branch, restart it from silence
        { b.eng->reset(); b.deg.reset(); b.phys.reset(); for (auto& f : b.bodyLp) f.reset(); b.gate.snap (0); std::memset (x, 0, sizeof x); p = 0; vis.recoveries.fetch_add (1); }
        b.peak = std::max (p, b.peak * 0.999); vis.enginePeak[e].store ((float) b.peak, std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            const double lv = b.level.next(), w = b.width.next(), pl = b.panL.next(), pr = b.panR.next(), bp = b.bypass.next(), ga = b.gate.next();
            const double l = x[0][i] * ga, r = x[1][i] * ga; double a = l * lv, d = r * lv;
            b.out[0][i] = lerp (a, byIn[0][i], bp); b.out[1][i] = lerp (d, byIn[1][i], bp);       // bypassed engines pass their input on to the next one
            midSide (a, d, w); 
            // in a serial/custom chain the signal handed on is not summed again at the output
            const double fwd = std::min (1.0, graph.edge[e][0] + graph.edge[e][1] + graph.edge[e][2]) * ((int) eff[P::RouteMode] == 1 ? 1.0 : 0.0);
            wet[0][i] += a * pl * (1 - bp) * (1 - fwd); wet[1][i] += d * pr * (1 - bp) * (1 - fwd);
        }
    }
    for (int i = 0; i < n; ++i) { const double g = routeFade.next() * presetFade.next(); wet[0][i] *= g; wet[1][i] *= g; }
    body.process (wet[0], wet[1], n);
    for (int i = 0; i < n; ++i) { midSide (wet[0][i], wet[1][i], wetW.next()); const double t = trim.next(); wet[0][i] *= t; wet[1][i] *= t; }
    if (! fxFull) fx.process (wet[0], wet[1], n);
    for (int i = 0; i < n; ++i) { const double d = dryG.next(), w = wetG.next(); L[i] = L[i] * d + wet[0][i] * w; R[i] = R[i] * d + wet[1][i] * w; }
    if (fxFull) fx.process (L, R, n);
    for (int i = 0; i < n; ++i)
    {
        const double g = outG.next(); double o[2] = { L[i] * g, R[i] * g };
        for (int c = 0; c < 2; ++c) { if (! std::isfinite (o[c])) { o[c] = 0; body.reset(); fx.reset(); vis.recoveries.fetch_add (1); } o[c] = lerp (safeLimit (o[c], 4, 4), dry[c][i], by_[i]); }
        L[i] = o[0]; R[i] = o[1]; outPeak = std::max (outPeak, std::max (std::abs (o[0]), std::abs (o[1])));
    }
}

void TimeArchEngine::process (float* const* ch, int nc, int ns)
{
    const ScopedFlushDenormals sfd; double l[kCtl], r[kCtl]; int pos = 0;
    while (pos < ns)
    {
        if (phase == 0) tick();                     // control grid is independent of the host block size
        const int n = std::min (ns - pos, kCtl - phase);
        for (int i = 0; i < n; ++i)
        {
            const float a = ch[0][pos + i], b = nc > 1 ? ch[1][pos + i] : a;
            l[i] = std::isfinite (a) ? clampd (a, -16, 16) : 0; r[i] = std::isfinite (b) ? clampd (b, -16, 16) : 0;
        }
        chunk (l, r, n);
        for (int i = 0; i < n; ++i) { if (nc > 1) { ch[0][pos + i] = (float) l[i]; ch[1][pos + i] = (float) r[i]; } else ch[0][pos + i] = (float) (0.5 * (l[i] + r[i])); }
        pos += n; phase = (phase + n) % kCtl;
    }
}
} // namespace ta
