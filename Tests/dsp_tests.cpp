// Automated DSP tests. No JUCE. Usage: dsp_tests [filter]
#include "TimeArchEngine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <new>
#include <string>

static std::atomic<long> gAllocs { 0 }; static std::atomic<bool> gWatch { false };
#if defined(__GNUC__)
 #define TA_NOINLINE __attribute__ ((noinline))
#else
 #define TA_NOINLINE __declspec (noinline)
#endif
TA_NOINLINE void* operator new (size_t n) { if (gWatch) ++gAllocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
TA_NOINLINE void operator delete (void* p) noexcept { std::free (p); }
TA_NOINLINE void operator delete (void* p, size_t) noexcept { std::free (p); }

using namespace ta;
static int fails = 0, checks = 0;
static void check (bool ok, const char* name, const std::string& info = "") { ++checks; if (! ok) ++fails; std::printf ("  [%s] %s %s\n", ok ? "ok" : "FAIL", name, info.c_str()); }
template <class... A> static std::string fmt (const char* f, A... a) { char b[256]; std::snprintf (b, sizeof b, f, a...); return b; }

struct Rig
{
    double fs; std::unique_ptr<TimeArchEngine> e = std::make_unique<TimeArchEngine>();
    explicit Rig (double f = 48000) : fs (f) { wetOnly(); }
    void set (const std::string& id, float v) { const int i = findParam (id); if (i < 0) { std::printf ("unknown %s\n", id.c_str()); std::abort(); } e->setPlain (i, v); }
    void wetOnly() { set ("mix", 100); }
    void solo (int k) { set ("an_on", k == 0); set ("dg_on", k == 1); set ("ex_on", k == 2); }
    void start() { e->prepare (fs); }
    std::vector<float> run (double sec, const std::function<void (int, float&, float&)>& src, int block = 256, const std::function<void (int)>& ev = {})
    {
        const int n = (int) (sec * fs); std::vector<float> l ((size_t) n), r ((size_t) n), o ((size_t) n * 2);
        for (int i = 0; i < n; ++i) if (src) src (i, l[(size_t) i], r[(size_t) i]);
        for (int p = 0; p < n; p += block) { if (ev) ev (p); float* c[2] = { &l[(size_t) p], &r[(size_t) p] }; e->process (c, 2, std::min (block, n - p)); }
        for (int i = 0; i < n; ++i) { o[(size_t) i * 2] = l[(size_t) i]; o[(size_t) i * 2 + 1] = r[(size_t) i]; }
        return o;
    }
};
static double rms (const std::vector<float>& x, double fs, double a, double b)
{ double s = 0; size_t i0 = (size_t) (a * fs) * 2, i1 = std::min (x.size(), (size_t) (b * fs) * 2); for (size_t i = i0; i < i1; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, i1 - i0)); }
static double peak (const std::vector<float>& x) { double p = 0; for (float v : x) p = std::isfinite (v) ? std::max (p, (double) std::abs (v)) : 1e9; return p; }
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
static std::function<void (int, float&, float&)> burst (double fs, double sec = 0.05, float g = 0.5f)
{ auto r = std::make_shared<Rng>(); return [=] (int i, float& l, float& R) { if (i < sec * fs) { l = g * (float) r->bi(); R = g * (float) r->bi(); } }; }
/** Musical test signal: plucks with a noisy attack plus a sustained low tone. */
static std::function<void (int, float&, float&)> music (double fs)
{
    auto r = std::make_shared<Rng>();
    return [=] (int i, float& l, float& R) {
        const double t = i / fs, q = std::fmod (t, 0.5); static const double f[] = { 110, 164.8, 220, 277.2, 329.6 }; const double fr = f[(int) (t / 0.5) % 5];
        const double e = std::exp (-q * 6), s = 0.25 * e * (std::sin (2 * kPi * fr * t) + 0.5 * std::sin (4 * kPi * fr * t) + 0.3 * std::sin (6 * kPi * fr * t)) + 0.2 * std::exp (-q * 120) * r->bi();
        l = (float) (s * 0.9 + 0.05 * std::sin (2 * kPi * 65 * t)); R = (float) (s * 0.7 + 0.05 * std::sin (2 * kPi * 65 * t)); };
}
/** T60 by Schroeder integration, fitted between -5 and -35 dB. */
static double t60 (const std::vector<float>& x, double fs)
{
    std::vector<double> e (x.size() / 2); double s = 0; for (size_t i = e.size(); i-- > 0;) { s += (double) x[2 * i] * x[2 * i] + (double) x[2 * i + 1] * x[2 * i + 1]; e[i] = s; }
    double a = -1, b = -1; for (size_t i = 0; i < e.size(); ++i) { const double d = 10 * std::log10 (e[i] / s + 1e-30); if (a < 0 && d < -5) a = i / fs; if (b < 0 && d < -35) { b = i / fs; break; } }
    return (b - a) * 2;
}

static void testTable()
{
    std::puts ("Parameter table"); const auto& t = paramTable(); bool ok = true;
    for (auto& p : t) for (float n : { 0.0f, 0.25f, 0.5f, 1.0f }) { const float pl = p.toPlain (n); ok &= std::abs (p.toPlain (p.toNorm (pl)) - pl) <= 1e-3f * (p.max - p.min); ok &= p.def >= p.min && p.def <= p.max; }
    check (ok, "round trip and defaults in range", fmt ("(%zu parameters)", t.size()));
}
static void testDecay()
{
    std::puts ("Decay time and stability");
    for (int en = 0; en < 2; ++en) for (float d : { 0.5f, 2.0f, 8.0f })
    {
        Rig r; r.solo (en); r.set (en ? "dg_decay" : "an_decay", d); r.set (en ? "dg_damping" : "an_damping", 0); r.set ("bd_on", 0); r.set (en ? "dg_earlylate" : "an_earlylate", 100); r.start();
        const double t = t60 (r.run (d * 2 + 1, burst (r.fs)), r.fs); check (t > d * 0.65 && t < d * 1.4 + 0.15, en ? "digital T60" : "analog T60", fmt ("set %.1f s, measured %.2f s", d, t));
    }
    const char* al[] = { "plate", "spring", "chamber", "room" };
    for (int a = 0; a < 4; ++a) { Rig r; r.set ("an_algo", (float) a); r.set ("an_decay", 30); r.set ("an_damping", 0); r.start(); auto x = r.run (20, music (r.fs)); check (peak (x) < 4, "30 s decay under continuous input", fmt ("%s peak %.2f", al[a], peak (x))); }
    for (int a = 0; a < 6; ++a) { Rig r; r.solo (1); r.set ("dg_char", (float) a); r.set ("dg_decay", 30); r.set ("dg_damping", 0); r.start(); auto x = r.run (20, music (r.fs)); check (peak (x) < 4, "30 s decay under continuous input", fmt ("digital %d peak %.2f", a, peak (x))); }
}
static void testDensity()
{
    std::puts ("Echo density (share of samples outside 1 sigma, 1.0 = Gaussian) and stereo");
    for (int en = 0; en < 3; ++en)
    {
        Rig r; r.solo (en); r.start(); auto x = r.run (1.5, [] (int i, float& l, float& R) { if (i == 0) l = R = 1; });
        const auto ned = [&] (double t0) { const size_t a = (size_t) (t0 * r.fs), n = (size_t) (0.02 * r.fs); double s = 0; int c = 0; for (size_t i = a; i < a + n; ++i) s += (double) x[2 * i] * x[2 * i]; s = std::sqrt (s / (double) n); for (size_t i = a; i < a + n; ++i) c += std::abs (x[2 * i]) > s; return c / (double) n / 0.3173; };
        double lr = 0, ll = 0, rr = 0, m = 0; for (size_t i = (size_t) (0.2 * r.fs); i < x.size() / 2; ++i) { const double l = x[2 * i], q = x[2 * i + 1]; lr += l * q; ll += l * l; rr += q * q; m += (l + q) * (l + q) / 4; }
        const double corr = lr / std::sqrt (ll * rr + 1e-30), mono = 10 * std::log10 (m / ((ll + rr) / 2 + 1e-30)), d = (ned (0.12) + ned (0.16) + ned (0.2)) / 3;
        check (d > 0.75, "dense by 120-220 ms", fmt ("engine %d: %.2f", en, d)); check (std::abs (corr) < 0.6 && mono > -8, "wide and mono compatible", fmt ("corr %.2f, mono fold %.1f dB", corr, mono));
    }
}
static void allOn (Rig& r)
{
    for (auto id : { "an_on", "dg_on", "ex_on", "bd_on", "ta_on", "rm_on", "sq_on", "eq_on", "cp_on", "sa_on", "sw_on", "pg_on", "pa_on", "pd_on", "px_on", "de_an_on", "de_dg_on", "de_ex_on" }) r.set (id, 1);
}
static void testBlockInvariance()
{
    std::puts ("Host block size independence"); std::vector<float> ref;
    for (int b : { 512, 1, 33, 64, 1024 }) { Rig r; allOn (r); r.start(); auto x = r.run (2, music (r.fs), b); if (ref.empty()) { ref = x; continue; } double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::abs (x[i] - ref[i])); check (d < 1e-5, "identical output", fmt ("block %d vs 512: max diff %.1e", b, d)); }
}
static void testFreeze()
{
    std::puts ("Freeze");
    const char* fz[] = { "fz_reverb", "fz_grain", "fz_spectral" };
    for (int k = 0; k < 3; ++k)
    {
        Rig r; r.solo (2); if (k == 0) { r.set ("gr_mix", 0); r.set ("sp_mix", 0); } if (k == 1) { r.set ("ex_fdn", 0); r.set ("sp_mix", 0); r.set ("gr_mix", 100); } if (k == 2) { r.set ("ex_fdn", 0); r.set ("gr_mix", 0); r.set ("sp_mix", 100); }
        r.start(); const int on = (int) (2 * r.fs);
        auto x = r.run (62, [m = music (r.fs), &r, k] (int i, float& l, float& R) { const double t = i / r.fs; if (t < 2 || (k == 0 && t > 30 && t < 35)) m (i, l, R); }, 256, [&] (int p) { if (p >= on - 256 && p < on) r.set (fz[k], 1); });
        const double a = rms (x, r.fs, 6, 14), b = rms (x, r.fs, 52, 60), m = rms (x, r.fs, 36, 44); double dc = 0; for (size_t i = (size_t) (52 * r.fs) * 2; i < (size_t) (60 * r.fs) * 2; i += 2) dc += x[i]; dc /= 8 * r.fs;
        check (a > 1e-3 && std::abs (db (b / a)) < 2.0, "sustains for 60 s without gain or loss", fmt ("%s: %.2f dB drift, level %.1f dB", fz[k], db (b / a), db (a)));
        check (std::abs (dc) < 1e-3, "no DC", fmt ("%.1e", dc)); if (k == 0) check (std::abs (db (m / a)) < 2.0, "new input does not accumulate in the frozen tail", fmt ("%.2f dB", db (m / a)));
    }
    { Rig r; r.set ("fz_mode", 2); r.set ("fz_capture", 1); r.start(); r.set ("fz_reverb", 1); r.run (0.8, music (r.fs)); const bool before = r.e->vis.freezeBits & 1; r.run (0.4, music (r.fs)); check (! before && (r.e->vis.freezeBits & 1), "capture freezes after Capture Time"); }
    { Rig r; r.start(); r.run (0.1, {}); r.e->noteOn (36); r.e->noteOff (36); r.run (0.05, {}); const bool l1 = r.e->vis.freezeBits & 1; r.e->noteOn (36); r.run (0.05, {}); const bool l2 = r.e->vis.freezeBits & 1; r.set ("fz_mode", 1); r.run (0.05, {}); r.e->noteOn (36); r.run (0.05, {}); const bool m1 = r.e->vis.freezeBits & 1; r.e->noteOff (36); r.run (0.05, {}); check (l1 && ! l2 && m1 && ! (r.e->vis.freezeBits & 1), "MIDI latching toggles, momentary holds"); }
}
static void testTimeline()
{
    std::puts ("TIME ARCHITECT");
    Rig r; r.solo (2); r.set ("ta_on", 1); r.set ("tl_ex_granular_start", 2); r.set ("tl_ex_granular_end", 4); r.set ("tl_ex_granular_curve", 0); r.set ("tl_ex_granular_smooth", 0.02f); r.start();
    double at2 = 0, at3 = 0, at5 = 0; r.run (6, music (r.fs), 48, [&] (int p) { const double t = p / r.fs; const double v = r.e->vis.lanes[2][LGranular]; if (t < 1.98) at2 = v; if (t < 3) at3 = v; if (t < 5) at5 = v; });
    check (at2 < 0.01 && std::abs (at3 - 0.5) < 0.03 && at5 > 0.99, "lane starts, ramps and peaks on time", fmt ("t=2: %.3f  t=3: %.3f  t=5: %.3f", at2, at3, at5));
    r.set ("ta_play", 1); r.set ("ta_position", 3); r.run (0.5, {}); check (std::abs (r.e->vis.lanes[2][LGranular] - 0.5) < 0.02, "Time Position hold jumps to the 3 s state", fmt ("%.3f", r.e->vis.lanes[2][LGranular].load()));
    // a jump must not add a discontinuity: compare the largest 2nd difference on a pure tone before and at the jump
    Rig q; q.solo (0); q.set ("ta_on", 1); q.set ("ta_play", 1); q.set ("ta_position", 1); q.start(); const int at = (int) (3 * q.fs) / 256 * 256;
    auto x = q.run (4, [&] (int i, float& l, float& R) { l = R = (float) (0.3 * std::sin (2 * kPi * 220 * i / 48000.0)); }, 256, [&] (int p) { if (p == at) q.set ("ta_position", 25); });
    const auto d2 = [&] (int a, int b) { double m = 0; for (int i = a; i < b; ++i) m = std::max (m, (double) std::abs (x[2 * (size_t) i] - 2 * x[2 * (size_t) i - 2] + x[2 * (size_t) i - 4])); return m; };
    check (d2 (at, at + 48000) < d2 (at + 36000, at + 47900) * 1.8 + 1e-4, "time jump is click free", fmt ("max 2nd difference %.1e at jump, %.1e steady", d2 (at, at + 9000), d2 (at + 36000, at + 47900)));
    std::vector<float> a, b; for (auto* o : { &a, &b }) { Rig s; allOn (s); s.set ("ta_trigger", 2); s.start(); Transport t; t.playing = t.valid = true; t.seconds = 7; t.ppq = 14; s.e->setTransport (t); *o = s.run (2, music (s.fs)); } check (a == b, "transport mode renders bit-identical passes");
}
static void testAllParams()
{
    std::puts ("Every parameter has an audible effect"); const auto& t = paramTable(); int dead = 0; std::string names;
    const auto render = [&] (int idx, float val, const std::function<void (Rig&)>& pre) {
        Rig r (24000); allOn (r); r.set ("mix", 80); r.set ("sq_len", 16); r.set ("sq_div", 5); r.set ("tm_reverse", 20); r.set ("gr_mix", 70); r.set ("sp_mix", 60); r.set ("ta_rate", 4); r.set ("sp_fft", 1);
        r.set ("mx1_on", 1); r.set ("mx1_src", MsSeq); r.set ("mx1_dst", MdMix); r.set ("cp_thr", -40); r.set ("gr_revprob", 50); r.set ("ta_threshold", -30);
        for (int e = 0; e < 3; ++e) { const std::string p = std::string ("tl_") + (e == 0 ? "an" : e == 1 ? "dg" : "ex"); r.set (p + "_fade_on", 1); r.set (p + "_fade_start", 6); r.set (p + "_fade_release", 4); r.set (p + "_degrade_on", 1); for (const char* l : { "bloom", "body", "density", "degrade", "granular", "spectral" }) if (e == 2 || l[0] != 'g') if (e == 2 || l[0] != 's') { r.set (p + "_" + l + "_start", 1); r.set (p + "_" + l + "_end", 5); } }
        if (pre) pre (r); if (idx >= 0) r.e->setPlain (idx, val); r.start(); r.e->controlChange (1, 90);
        return r.run (2.6, [m = music (24000)] (int i, float& l, float& R) { if (i < 24000 || i > 45000) m (i, l, R); else if (i > 40000) l = R = 0.004f; }, 256, [&] (int p) { if (p == 256 * 40) r.e->controlChange (1, 90); if (idx == P::TaManual) r.e->setPlain (idx, p >= 256 * 100 ? val : 0); });
    };
    std::vector<std::pair<std::string, std::vector<float>>> cache;
    for (size_t i = 0; i < t.size(); ++i)
    {
        const auto& p = t[i]; std::string key; std::function<void (Rig&)> pre; const std::string& id = p.id; const auto has = [&] (const char* s) { return id.find (s) != std::string::npos; };
        // context in which the parameter is meant to act
        if (has ("rt_order")) { key = "serial"; pre = [] (Rig& r) { r.set ("rt_mode", 1); }; }
        else if (has ("rt_x") || has ("rt_slope") || has ("rt_phase")) { key = "split"; pre = [] (Rig& r) { r.set ("rt_mode", 2); }; }
        else if (id.rfind ("cs_", 0) == 0) { key = "custom"; pre = [] (Rig& r) { r.set ("rt_mode", 3); }; }
        else if (id == "an_modrate") { key = "x"; pre = [] (Rig& r) { r.set ("an_moddepth", 100); }; }
        else if (id == "gr_revprob") { key = "rev"; pre = [] (Rig& r) { r.set ("gr_reverse", 2); }; }
        else if (id == "fz_capture") { key = "cap"; pre = [] (Rig& r) { r.set ("fz_mode", 2); r.set ("fz_reverb", 1); }; }
        else if (id == "fz_mode") { key = "fz"; pre = [] (Rig& r) { r.set ("fz_reverb", 1); }; }
        else if (id == "ta_position") { key = "hold"; pre = [] (Rig& r) { r.set ("ta_play", 1); for (auto q : { "an", "dg", "ex" }) r.set (std::string ("tl_") + q + "_fade_on", 0); }; }
        else if (id.rfind ("eq_", 0) == 0 && id != "eq_on") { key = "eq"; pre = [] (Rig& r) { for (auto q : { "eq_ls_g", "eq_mid_g", "eq_hs_g" }) r.set (q, 9); }; }
        else if (id == "sw_on") { key = "sw"; pre = [] (Rig& r) { r.set ("sw_width", 180); }; }
        else if (has ("_dropout")) { key = "drop"; pre = [] (Rig& r) { for (auto q : { "an", "dg", "ex" }) { r.set (std::string ("de_") + q + "_env", 0); r.set (std::string ("de_") + q + "_amount", 100); } }; }
        else if (id == "rm_rate") { key = "rmfree"; pre = [] (Rig& r) { r.set ("rm_sync", 0); }; }
        else if (id.rfind ("lfo", 0) == 0) { const int k = id[3] - '1'; const bool dv = has ("_div"), sy = has ("_sync"); key = "lfo" + std::to_string (k) + (dv ? "s" : sy ? "y" : ""); pre = [k, dv, sy] (Rig& r) { if (sy) r.set ("lfo" + std::to_string (k + 1) + "_rate", 1.7f); r.set ("mx1_src", (float) k); r.set ("mx1_amt", 60); if (dv) r.set ("lfo" + std::to_string (k + 1) + "_sync", 1); }; }
        else if (has ("env_attack") || has ("env_release")) { key = "env"; pre = [] (Rig& r) { r.set ("mx1_src", MsEnv); }; }
        else if (id == "rnd_rate") { key = "rnd"; pre = [] (Rig& r) { r.set ("mx1_src", MsRandom); }; }
        else if (id == "manual_mod") { key = "man"; pre = [] (Rig& r) { r.set ("mx1_src", MsManual); }; }
        else if (id == "midi_cc") { key = "cc"; pre = [] (Rig& r) { r.set ("mx1_src", MsMidi); }; }
        else if (id.rfind ("mo_", 0) == 0) { key = id; const bool on = id == "mo_pos"; pre = [on] (Rig& r) { std::vector<float> s; for (auto& q : paramTable()) s.push_back (q.def); r.e->storeMorph (0, s.data()); s[P::AnDecay] = 20; s[P::AnAlgo] = 1; r.e->storeMorph (1, s.data()); r.set ("mo_on", on); }; }
        else if (has ("_shape") && id.rfind ("tl_", 0) == 0) { const std::string c = id.substr (0, id.size() - 5) + "curve"; key = c; pre = [c] (Rig& r) { r.set (c, 5); }; }
        else if (id.rfind ("mx", 0) == 0) { const std::string q = id.substr (0, id.find ('_') + 1); key = q; const bool on = ! has ("_on"); pre = [q, on] (Rig& r) { r.set (q + "on", on); r.set (q + "src", MsSeq); r.set (q + "dst", MdDecay); r.set (q + "amt", 40); }; }
        const std::vector<float>* base = nullptr; for (auto& c : cache) if (c.first == key) base = &c.second;
        if (! base) { cache.emplace_back (key, render (-1, 0, pre)); base = &cache.back().second; }
        double best = 0; Rig probe (24000); allOn (probe);
        for (float n : { 0.0f, 1.0f, 0.4f }) { if (best > 1e-3) break; const auto x = render ((int) i, id == "midi_cc" ? 50 : p.toPlain (n), pre); double d = 0, s = 0; for (size_t k = 0; k < x.size(); ++k) { d += std::pow (x[k] - (*base)[k], 2.0); s += std::pow ((*base)[k], 2.0f); } best = std::max (best, std::sqrt (d / (s + 1e-12))); }
        if (best <= 1e-4) { ++dead; names += id + " "; }
    }
    check (dead == 0, "all parameters change the output", fmt ("(%d without effect) ", dead) + names);
}
static void testRobustness()
{
    std::puts ("Robustness");
    for (double fs : { 44100.0, 88200.0, 96000.0, 192000.0 }) { Rig r (fs); allOn (r); r.start(); auto x = r.run (1.5, music (fs)); check (peak (x) < 4 && rms (x, fs, 0.5, 1.5) > 1e-3 && r.e->vis.recoveries == 0, "sample rate", fmt ("%.1f kHz peak %.2f", fs / 1000, peak (x))); }
    { Rig r; allOn (r); r.start(); Rng g; g.seed (4242); const auto& t = paramTable(); long al = 0;
      auto x = r.run (60, music (r.fs), 128, [&] (int) { for (int k = 0; k < 6; ++k) { const int i = (int) (g.uni() * (double) P::Count); if (i != P::OutGain && i != P::InGain && i != P::WetTrim) r.e->setPlain (i, t[(size_t) i].toPlain ((float) g.uni())); } });
      (void) al; check (peak (x) < 16 && r.e->vis.recoveries == 0, "60 s of random automation on all parameters", fmt ("peak %.2f, recoveries %d", peak (x), r.e->vis.recoveries.load())); }
    { Rig r; allOn (r); r.start(); r.set ("gr_feedback", 95); r.set ("sp_feedback", 90); r.set ("ex_decay", 30); r.set ("sp_decay", 100); r.set ("gr_mix", 100); r.set ("sp_mix", 100); r.set ("ex_fdn", 100); auto x = r.run (60, [m = music (r.fs), &r] (int i, float& l, float& R) { if (i < 20 * r.fs) m (i, l, R); });
      check (peak (x) < 6 && rms (x, r.fs, 55, 60) < rms (x, r.fs, 15, 20) * 1.05, "maximum feedback everywhere stays bounded", fmt ("peak %.2f, 15-20 s %.1f dB, 55-60 s %.1f dB", peak (x), db (rms (x, r.fs, 15, 20)), db (rms (x, r.fs, 55, 60)))); }
    { Rig r; r.set ("ex_on", 1); r.set ("dg_on", 1); r.start(); r.run (1, music (r.fs)); std::vector<float> l (64, NAN), R (64, INFINITY); float* c[2] = { l.data(), R.data() }; r.e->process (c, 2, 64); auto x = r.run (1, music (r.fs)); check (peak (x) < 4 && rms (x, r.fs, 0.5, 1) > 1e-3, "NaN/Inf input is rejected and audio continues"); }
    { Rig r; allOn (r); r.start(); r.run (0.5, music (r.fs)); gAllocs = 0; gWatch = true; float l[128] {}, R[128] {}; float* c[2] = { l, R }; const int al = findParam ("an_algo"), fft = findParam ("sp_fft"), dg = findParam ("dg_on"); for (int b = 0; b < 3000; ++b) { if (b % 100 == 0) { r.e->setPlain (al, (float) (b / 100 % 4)); r.e->setPlain (fft, (float) (b / 100 % 4)); r.e->setPlain (dg, (float) (b / 100 % 2)); } l[0] = 0.3f; r.e->process (c, 2, 128); } gWatch = false; check (gAllocs == 0, "no heap allocation in process()", fmt ("(%ld)", gAllocs.load())); }
    { Rig r; allOn (r); r.start(); auto x = r.run (3, {}); check (peak (x) < 1e-6, "silence in, silence out", fmt ("%.1e", peak (x))); }
    { Rig r; r.set ("mix", 0); r.start(); double d = 0; const auto m = music (r.fs), m2 = music (r.fs); auto x = r.run (1, m); for (int i = 200; i < (int) r.fs; ++i) { float a = 0, b = 0; if (i == 200) for (int k = 0; k < 200; ++k) m2 (k, a, b); m2 (i, a, b); d = std::max (d, (double) std::abs (a - x[2 * (size_t) i])); } check (d < 1e-6, "mix 0 % is bit-transparent dry", fmt ("%.1e", d)); }
    { Rig r; r.start(); std::vector<float> m (48000); const auto s = music (r.fs); float b; for (int i = 0; i < 48000; ++i) s (i, m[(size_t) i], b); float* c[1] = { m.data() }; r.e->process (c, 1, 48000); double p = 0; for (float v : m) p = std::max (p, (double) std::abs (v)); check (p > 0.05 && p < 4, "mono in / mono out", fmt ("peak %.2f", p)); }
    { Rig r; r.start(); int bad = 0; double worst = 0; auto x = r.run (6, [] (int i, float& l, float& R) { l = R = (float) (0.3 * std::sin (2 * kPi * 220 * i / 48000.0)); }, 256, [&] (int p) { const int k = p / 256; if (k > 300 && k % 150 == 0) r.set ("an_algo", (float) ((k / 150) % 4)); if (k % 220 == 110) { r.e->beginStateChange(); r.set ("dg_on", (float) (k / 220 % 2)); r.set ("an_size", (float) (k % 90)); r.e->endStateChange(); } });
      for (size_t i = 2; i < x.size() / 2; ++i) { const double d = std::abs (x[2 * i] - 2 * x[2 * i - 2] + x[2 * i - 4]); if (std::getenv ("TA_DEBUG") && d > 0.01) std::printf ("    %zu (block %.2f) %.3f\n", i, i / 256.0, d); worst = std::max (worst, d); bad += d > 0.02; } check (bad == 0, "algorithm and preset switching is click free", fmt ("max 2nd difference %.1e", worst)); }
    { float v[P::Count]; const auto& t = paramTable(); for (size_t i = 0; i < P::Count; ++i) v[i] = t[i].def; v[P::RouteMode] = 3; v[P::SAD] = v[P::SDX] = v[P::SXA] = v[P::SDA] = 100; const bool on[3] = { true, true, true }; const auto g = RoutingGraph::build (v, on); check (g.edge[0][1] == 1 && g.edge[1][2] == 1 && g.rejected[1][0] && g.rejected[2][0] && g.order[0] == 0 && g.order[2] == 2, "custom routing rejects cycles"); }
    { Spectral s; s.prepare (48000); for (int o = 10; o <= 13; ++o) { SpectralParams p; p.order = o; for (int k = 0; k < 400; ++k) { double a[kCtl] {}, b[kCtl] {}, c[kCtl], d[kCtl]; s.update (p); s.process (a, b, c, d, kCtl); } const int N = 1 << o; std::vector<double> in, out; Rng g; Biquad hp; hp.set (Biquad::HP, 400, 0.7, 0, 48000); for (int k = 0; k < 40000 / kCtl; ++k) { double a[kCtl], c[kCtl], d[kCtl]; for (auto& q : a) { q = hp.process (g.bi()); in.push_back (q); } s.update (p); s.process (a, a, c, d, kCtl); for (double q : c) out.push_back (q); } double e = 0, q = 0; for (size_t i = 24000; i < 38000; ++i) { e += std::pow (out[i] - in[i - (size_t) N], 2); q += in[i] * in[i]; } check (e / q < 1e-4, "STFT reconstruction", fmt ("FFT %d error %.0f dB", N, 10 * std::log10 (e / q + 1e-20))); } }
}
static void bench()
{
    std::puts ("CPU (one core of this build machine, 48 kHz, block 128; only relative cost is meaningful elsewhere)");
    struct C { const char* n; std::function<void (Rig&)> f; };
    const C cs[] = { { "analog plate", [] (Rig& r) { r.solo (0); } }, { "analog spring", [] (Rig& r) { r.solo (0); r.set ("an_algo", 1); } }, { "digital", [] (Rig& r) { r.solo (1); } }, { "experimental", [] (Rig& r) { r.solo (2); } }, { "experimental, dense grains, FFT 8192", [] (Rig& r) { r.solo (2); r.set ("gr_density", 100); r.set ("gr_size", 500); r.set ("sp_fft", 3); } }, { "three engines", [] (Rig& r) { r.set ("dg_on", 1); r.set ("ex_on", 1); } }, { "everything on", allOn }, { "all engines off", [] (Rig& r) { r.solo (-1); } } };
    for (auto& c : cs)
    {
        Rig r; c.f (r); r.start(); r.run (1, music (r.fs)); std::vector<float> l (128), R (128); float* ch[2] = { l.data(), R.data() }; const auto m = music (r.fs); double tot = 0; std::vector<double> ts; int k = 0; const int B = 3000;
        for (int b = 0; b < B; ++b) { for (int i = 0; i < 128; ++i) m (k++, l[(size_t) i], R[(size_t) i]); const auto t0 = std::chrono::steady_clock::now(); r.e->process (ch, 2, 128); const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); tot += t; ts.push_back (t); }
        std::sort (ts.begin(), ts.end()); std::printf ("  %-40s %5.1f %% average, %5.1f %% 99.5th percentile block\n", c.n, 100 * tot / (B * 128 / r.fs), 100 * ts[(size_t) (B * 0.995)] / (128 / r.fs));
    }
}
int main (int c, char** v)
{
    const std::string f = c > 1 ? v[1] : ""; const std::pair<const char*, void (*)()> ts[] = { { "table", testTable }, { "decay", testDecay }, { "density", testDensity }, { "block", testBlockInvariance }, { "freeze", testFreeze }, { "timeline", testTimeline }, { "robust", testRobustness }, { "params", testAllParams }, { "bench", bench } };
    for (auto& t : ts) if (f.empty() || f == t.first) t.second();
    std::printf ("\n%d checks, %d failed\n", checks, fails); return fails != 0;
}
