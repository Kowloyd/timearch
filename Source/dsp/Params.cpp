#include "Params.h"
#include <cassert>
#include <unordered_map>

namespace ta
{
namespace
{
using Names = std::vector<std::string>;
const Names kDivs { "1/1","1/2","1/4","1/8","1/16","1/32","1/8T","1/16T","1/8D","1/16D" };

struct Builder
{
    std::vector<ParamDef> t;
    std::string pre, preName;
    ParamDef& add (const char* id, const char* name) { t.emplace_back(); auto& d = t.back(); d.id = pre + id; d.name = preName + name; return d; }
    void f (const char* id, const char* n, float lo, float hi, float def, float skew = 1, const char* unit = "")
    { auto& d = add (id, n); d.min = lo; d.max = hi; d.def = def; d.skew = skew; d.unit = unit; }
    void pc (const char* id, const char* n, float def) { f (id, n, 0, 100, def, 1, "%"); }
    void b (const char* id, const char* n, bool def) { auto& d = add (id, n); d.type = PType::Bool; d.def = def ? 1.0f : 0.0f; }
    void c (const char* id, const char* n, Names ch, int def = 0)
    { auto& d = add (id, n); d.type = PType::Choice; d.max = (float) ch.size() - 1; d.def = (float) def; d.choices = std::move (ch); }
    void at (int expected) { assert ((int) t.size() == expected); (void) expected; }
};

std::vector<ParamDef> build()
{
    Builder b;
    b.f ("in_gain", "Input", -24, 12, 0, 1, "dB");
    b.f ("out_gain", "Output", -24, 12, 0, 1, "dB");
    b.pc ("mix", "Mix", 35);
    b.f ("wet_trim", "Wet Trim", -24, 12, 0, 1, "dB");
    b.f ("wet_width", "Wet Width", 0, 200, 100, 1, "%");
    b.pc ("mac_mass", "Mass", 50); b.pc ("mac_density", "Density", 50); b.pc ("mac_body", "Body", 50);
    b.pc ("mac_depth", "Depth", 50); b.pc ("mac_bloom", "Bloom", 50); b.pc ("mac_width", "Width", 50);

    b.at (P::RouteMode);
    b.c ("rt_mode", "Routing", { "Parallel", "Serial", "Split", "Custom" });
    b.c ("rt_order", "Serial Order", { "A-D-X", "A-X-D", "D-A-X", "D-X-A", "X-A-D", "X-D-A" });
    b.f ("rt_xlow", "Split Low", 60, 1000, 250, 2, "Hz");
    b.f ("rt_xhigh", "Split High", 1000, 12000, 3000, 2, "Hz");
    b.c ("rt_slope", "Split Slope", { "12 dB", "24 dB", "48 dB" }, 1);
    b.c ("rt_phase", "Split Phase", { "Normal", "Invert Mid", "Invert High" });
    b.pc ("cs_in_a", "In > Analog", 100); b.pc ("cs_in_d", "In > Digital", 100); b.pc ("cs_in_x", "In > Exper.", 100);
    b.pc ("cs_a_d", "Analog > Digital", 0); b.pc ("cs_a_x", "Analog > Exper.", 0);
    b.pc ("cs_d_a", "Digital > Analog", 0); b.pc ("cs_d_x", "Digital > Exper.", 0);
    b.pc ("cs_x_a", "Exper. > Analog", 0);  b.pc ("cs_x_d", "Exper. > Digital", 0);

    b.at (P::AnOn); b.preName = "Analog ";
    b.b ("an_on", "On", true);
    b.c ("an_algo", "Algorithm", { "Plate", "Spring", "Chamber", "Room" });
    b.f ("an_decay", "Decay", 0.2f, 30, 2.8f, 3, "s");
    b.f ("an_predelay", "Pre-Delay", 0, 250, 12, 2, "ms");
    b.pc ("an_size", "Size", 55); b.pc ("an_density", "Density", 75); b.pc ("an_diffusion", "Diffusion", 75); b.pc ("an_damping", "Damping", 45);
    b.pc ("an_moddepth", "Mod Depth", 25); b.f ("an_modrate", "Mod Rate", 0.05f, 5, 0.6f, 2, "Hz");
    b.c ("an_char", "Character", { "Warm", "Neutral", "Dark" });
    b.pc ("an_sat", "Saturation", 20); b.pc ("an_earlylate", "Early/Late", 65); b.f ("an_width", "Width", 0, 200, 110, 1, "%");

    b.at (P::DgOn); b.preName = "Digital ";
    b.b ("dg_on", "On", false);
    b.c ("dg_char", "Space", { "Small Room", "Large Hall", "Cathedral", "Concert Hall", "Modulated Space", "Infinite Hall" }, 1);
    b.f ("dg_decay", "Decay", 0.2f, 30, 4, 3, "s");
    b.f ("dg_predelay", "Pre-Delay", 0, 250, 20, 2, "ms");
    b.pc ("dg_size", "Size", 60); b.pc ("dg_density", "Density", 80); b.pc ("dg_diffusion", "Diffusion", 80); b.pc ("dg_damping", "Damping", 40);
    b.pc ("dg_mod", "Modulation", 30); b.pc ("dg_earlylate", "Early/Late", 70); b.f ("dg_width", "Width", 0, 200, 120, 1, "%"); b.pc ("dg_depth", "Depth", 50);

    b.at (P::ExOn); b.preName = "Exper. ";
    b.b ("ex_on", "On", false);
    b.f ("ex_decay", "Decay", 0.2f, 30, 7, 3, "s");
    b.f ("ex_predelay", "Pre-Delay", 0, 250, 0, 2, "ms");
    b.pc ("ex_size", "Size", 70); b.pc ("ex_density", "Density", 85); b.pc ("ex_diffusion", "Diffusion", 80); b.pc ("ex_damping", "Damping", 40);
    b.pc ("ex_mod", "Modulation", 35); b.f ("ex_width", "Width", 0, 200, 130, 1, "%"); b.pc ("ex_fdn", "FDN Level", 75);

    b.at (P::GrSize); b.preName = "Grain ";
    b.f ("gr_size", "Size", 5, 500, 140, 2, "ms"); b.f ("gr_density", "Density", 1, 100, 24, 2, "/s");
    b.pc ("gr_scatter", "Scatter", 35); b.pc ("gr_position", "Position", 8); b.f ("gr_pitch", "Pitch", -24, 24, 0, 1, "st");
    b.pc ("gr_pitchrnd", "Pitch Random", 0);
    b.c ("gr_reverse", "Reverse", { "Off", "On", "Probability" }); b.pc ("gr_revprob", "Reverse Prob", 50);
    b.c ("gr_dir", "Direction", { "Forward", "Reverse", "Alternating", "Random" });
    b.f ("gr_feedback", "Feedback", 0, 95, 20, 1, "%"); b.pc ("gr_spread", "Spread", 70); b.pc ("gr_mix", "Mix", 40);
    b.f ("gr_buffer", "Buffer", 1, 10, 6, 1, "s");

    b.at (P::SpSize); b.preName = "Spectral ";
    b.c ("sp_fft", "FFT", { "1024", "2048", "4096", "8192" }, 2);
    b.pc ("sp_blur", "Blur", 25); b.pc ("sp_decay", "Decay", 40); b.f ("sp_feedback", "Feedback", 0, 90, 15, 1, "%");
    b.f ("sp_shift", "Freq Shift", -1000, 1000, 0, 1, "Hz"); b.pc ("sp_spread", "Freq Spread", 0); b.f ("sp_pitch", "Pitch", -24, 24, 0, 1, "st");
    b.pc ("sp_harm", "Harmonics", 0); b.pc ("sp_density", "Density", 100);
    b.f ("sp_lo", "Low Filter", 20, 2000, 20, 2.5f, "Hz"); b.f ("sp_hi", "High Filter", 500, 20000, 16000, 2.5f, "Hz"); b.pc ("sp_mix", "Mix", 35);

    b.at (P::TmReverse); b.preName = "Time ";
    b.pc ("tm_reverse", "Reverse", 0); b.pc ("tm_stretch", "Stretch", 0); b.pc ("tm_warp", "Warp", 0); b.pc ("tm_scatter", "Scatter", 0);
    b.pc ("tm_vardecay", "Variable Decay", 0); b.pc ("tm_drift", "Pitch Drift", 10); b.pc ("tm_blur", "Temporal Blur", 0);

    b.at (P::FzReverb); b.preName = "Freeze ";
    b.b ("fz_reverb", "Reverb", false); b.b ("fz_grain", "Granular", false); b.b ("fz_spectral", "Spectral", false);
    b.c ("fz_mode", "Mode", { "Latching", "Momentary", "Capture" }); b.f ("fz_capture", "Capture Time", 0.1f, 8, 1, 2, "s");

    b.at (P::BdOn); b.preName = "Body Gen ";
    b.b ("bd_on", "On", true); b.pc ("bd_lowmid", "Low-Mid", 25); b.pc ("bd_density", "Density", 60); b.pc ("bd_weight", "Weight", 25);
    b.pc ("bd_bloom", "Low Bloom", 25); b.pc ("bd_sat", "Saturation", 15); b.f ("bd_decay", "Decay", 0.05f, 4, 0.5f, 2, "s");

    b.at (P::TaOn); b.preName = "Timeline ";
    b.b ("ta_on", "On", false);
    b.c ("ta_trigger", "Trigger", { "Input Onset", "MIDI Note", "Transport", "Manual", "Freeze Capture" });
    b.c ("ta_play", "Play Mode", { "Run", "Hold Position" });
    b.f ("ta_position", "Time Position", 0, 60, 0, 1, "s"); b.f ("ta_rate", "Rate", 0.1f, 4, 1, 2, "x");
    b.c ("ta_unit", "Unit", { "Seconds", "Beats" });
    b.f ("ta_threshold", "Threshold", -60, 0, -36, 1, "dB"); b.f ("ta_rearm", "Re-Arm", 0.05f, 5, 0.6f, 2, "s"); b.b ("ta_manual", "Retrigger", false);

    b.at (P::RmOn); b.preName = "Motion ";
    b.b ("rm_on", "On", false); b.b ("rm_sync", "Sync", true); b.f ("rm_rate", "Rate", 0.05f, 20, 2, 3, "Hz"); b.pc ("rm_depth", "Depth", 60);
    b.f ("rm_phase", "Phase", 0, 360, 0, 1, "deg"); b.pc ("rm_swing", "Swing", 0);
    b.c ("rm_shape", "Shape", { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random" }); b.pc ("rm_smooth", "Smooth", 20);
    b.c ("rm_div", "Division", kDivs, 3); b.c ("rm_target", "Target", { "Level", "Filter", "Size", "Width", "Degrade" });
    b.b ("rm_an", "Analog", true); b.b ("rm_dg", "Digital", true); b.b ("rm_ex", "Exper.", true);

    b.at (P::SqOn); b.preName = "Seq ";
    b.b ("sq_on", "On", false); b.c ("sq_mode", "Mode", { "Forward", "Reverse", "Ping-Pong", "Random" }); b.c ("sq_div", "Division", kDivs, 4);
    b.f ("sq_len", "Length", 1, 16, 16); b.pc ("sq_swing", "Swing", 0); b.pc ("sq_human", "Humanize", 0);
    b.b ("sq_retrig", "Retrigger", false); b.b ("sq_reset", "Reset", false);

    b.at (P::EnvAtk); b.preName = "";
    b.f ("env_attack", "Env Attack", 0.5f, 200, 8, 2, "ms"); b.f ("env_release", "Env Release", 10, 3000, 250, 2, "ms");
    b.f ("rnd_rate", "Random Rate", 0.05f, 20, 1, 3, "Hz"); b.pc ("manual_mod", "Manual Mod", 0); b.f ("midi_cc", "MIDI CC", 0, 127, 1);

    b.at (P::EqOn);
    b.b ("eq_on", "EQ On", false); b.f ("eq_ls_f", "Low Shelf", 30, 600, 120, 2, "Hz"); b.f ("eq_ls_g", "Low Gain", -15, 15, 0, 1, "dB");
    b.f ("eq_mid_f", "Mid Freq", 100, 10000, 900, 3, "Hz"); b.f ("eq_mid_g", "Mid Gain", -15, 15, 0, 1, "dB"); b.f ("eq_mid_q", "Mid Q", 0.2f, 8, 0.8f, 2);
    b.f ("eq_hs_f", "High Shelf", 1500, 16000, 7000, 2, "Hz"); b.f ("eq_hs_g", "High Gain", -15, 15, 0, 1, "dB");
    b.f ("eq_lc", "Low Cut", 10, 1000, 10, 3, "Hz"); b.f ("eq_hc", "High Cut", 1000, 20000, 20000, 2, "Hz");
    b.b ("cp_on", "Comp On", false); b.c ("cp_char", "Comp Type", { "Clean", "Vintage", "Glue", "Punch", "Pumping", "Smooth" }, 2);
    b.f ("cp_thr", "Threshold", -50, 0, -20, 1, "dB"); b.f ("cp_ratio", "Ratio", 1, 20, 3, 2, ":1"); b.f ("cp_atk", "Attack", 0.1f, 200, 15, 3, "ms");
    b.f ("cp_rel", "Release", 10, 2000, 180, 2, "ms"); b.f ("cp_knee", "Knee", 0, 24, 6, 1, "dB"); b.f ("cp_make", "Makeup", 0, 24, 0, 1, "dB");
    b.b ("sa_on", "Sat On", false); b.c ("sa_type", "Sat Type", { "Tube", "Tape", "Soft Clip", "Hard Clip" }); b.f ("sa_drive", "Drive", 0, 36, 8, 1, "dB"); b.pc ("sa_mix", "Sat Mix", 100);
    b.b ("sw_on", "Stereo On", false); b.f ("sw_width", "Stereo Width", 0, 200, 100, 1, "%"); b.f ("sw_rot", "Rotation", -45, 45, 0, 1, "deg");
    b.f ("sw_ms", "Mid/Side", -100, 100, 0, 1, "%"); b.f ("sw_mono", "Mono Bass", 0, 400, 0, 1, "Hz");
    b.c ("fx_scope", "FX Scope", { "Wet Only", "Full Mix" });
    b.b ("mo_on", "Morph On", false); b.pc ("mo_pos", "Morph", 0);

    b.at (P::PhysBase);
    const char* pp[] = { "pg", "pa", "pd", "px" }; const char* pn[] = { "Physica ", "Analog Phys ", "Digital Phys ", "Exper. Phys " };
    for (int i = 0; i < 4; ++i)
    {
        b.pre = std::string (pp[i]) + "_"; b.preName = pn[i];
        b.b ("on", "On", false);
        b.c ("material", "Material", { "Metal Plate", "Wooden Body", "Glass", "String", "Tube", "Membrane", "Bell", "Ceramic" });
        b.pc ("resonance", "Resonance", 50); b.f ("decay", "Decay", 0.02f, 8, 1.2f, 2.5f, "s"); b.pc ("damping", "Damping", 40);
        b.pc ("excite", "Excitation", 30); b.f ("transient", "Transient", -100, 100, 0, 1, "%");
        b.f ("tension", "Tension", 40, 880, 146, 2, "Hz"); b.pc ("stiffness", "Stiffness", 20); b.pc ("bright", "Brightness", 50);
        b.pc ("body", "Body", 30); b.pc ("dispersion", "Dispersion", 20); b.pc ("dynamics", "Dynamics", 20); b.pc ("character", "Character", 25); b.pc ("mix", "Mix", 50);
    }
    b.at (P::DegBase);
    const char* ep[] = { "an", "dg", "ex" }; const char* en[] = { "Analog ", "Digital ", "Exper. " };
    for (int e = 0; e < 3; ++e)
    {
        b.pre = std::string ("de_") + ep[e] + "_"; b.preName = std::string (en[e]) + "Deg ";
        b.b ("on", "On", false); b.c ("char", "Character", { "Tape", "Digital", "Broken", "Dust" }, e == 0 ? 0 : e);
        b.pc ("amount", "Amount", 50); b.f ("bits", "Bit Depth", 3, 24, 16); b.f ("rate", "Sample Rate", 1000, 48000, 32000, 2, "Hz");
        b.pc ("sat", "Saturation", 30); b.pc ("noise", "Noise", 15); b.pc ("wow", "Wow", 30); b.pc ("flutter", "Flutter", 25);
        b.pc ("dropout", "Dropout", 20); b.pc ("crackle", "Crackle", 15); b.pc ("env", "Tail Envelope", 50); b.f ("envtime", "Envelope Time", 0.2f, 30, 4, 2, "s"); b.pc ("mix", "Mix", 100);
    }
    b.at (P::RetBase);
    for (int e = 0; e < 3; ++e)
    {
        b.pre = std::string ("rn_") + ep[e] + "_"; b.preName = std::string (en[e]) + "Return ";
        b.f ("level", "Level", -60, 12, 0, 0.5f, "dB"); b.f ("pan", "Pan", -100, 100, 0, 1, "%"); b.f ("width", "Width", 0, 200, 100, 1, "%");
        b.b ("phase", "Phase", false); b.b ("mute", "Mute", false); b.b ("solo", "Solo", false); b.b ("bypass", "Bypass", false);
    }
    b.at (P::LayerBase);
    const char* lp[] = { "early", "core", "tail" }; const char* lnm[] = { "Early Body ", "Dense Core ", "Long Tail " };
    const float ldec[] = { 100, 60, 100 };
    for (int l = 0; l < 3; ++l)
    {
        b.pre = std::string ("ly_") + lp[l] + "_"; b.preName = lnm[l];
        b.f ("level", "Level", -40, 6, 0, 0.5f, "dB"); b.f ("decay", "Decay", 10, 200, ldec[l], 1, "%"); b.f ("damp", "Damping", -100, 100, 0, 1, "%"); b.f ("width", "Width", 0, 200, 100, 1, "%");
    }
    b.at (P::LaneBase);
    const char* tp[] = { "bloom", "body", "density", "degrade", "granular", "spectral" };
    const char* tn[] = { "Bloom ", "Body ", "Density ", "Degrade ", "Granular ", "Spectral " };
    const float ts[] = { 0, 3, 5, 20, 8, 12 }, te[] = { 8, 10, 14, 30, 16, 22 };
    for (int e = 0; e < 3; ++e)
        for (int l = 0; l < lanesFor (e); ++l)
        {
            b.pre = std::string ("tl_") + ep[e] + "_" + tp[l] + "_"; b.preName = std::string (en[e]) + tn[l];
            b.b ("on", "Lane", l != LDegrade); b.f ("start", "Start", 0, 30, ts[l], 1, "s"); b.f ("end", "Max At", 0, 60, te[l], 1, "s"); b.pc ("intensity", "Intensity", 100);
            b.c ("curve", "Curve", { "Linear", "Exponential", "Logarithmic", "S-Curve", "Smooth", "Custom" }, 3); b.f ("smooth", "Smoothing", 0.02f, 4, 0.1f, 2, "s"); b.pc ("shape", "Custom Shape", 25);
        }
    b.at (P::FadeBase);
    for (int e = 0; e < 3; ++e)
    {
        b.pre = std::string ("tl_") + ep[e] + "_fade_"; b.preName = std::string (en[e]) + "Fade ";
        b.b ("on", "On", false); b.f ("start", "Start", 0, 60, 35, 1, "s"); b.f ("release", "Release", 0.1f, 60, 10, 2, "s");
    }
    b.at (P::LfoBase);
    const float lr[] = { 0.12f, 0.5f, 3 };
    for (int i = 0; i < kNumLfos; ++i)
    {
        b.pre = "lfo" + std::to_string (i + 1) + "_"; b.preName = "LFO " + std::to_string (i + 1) + " ";
        b.f ("rate", "Rate", 0.01f, 20, lr[i], 3, "Hz"); b.c ("shape", "Shape", { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random" }); b.b ("sync", "Sync", false); b.c ("div", "Division", kDivs, 2);
    }
    b.at (P::StepBase);
    for (int i = 0; i < kNumSteps; ++i)
    {
        b.pre = "st" + std::to_string (i + 1) + "_"; b.preName = "Step " + std::to_string (i + 1) + " ";
        b.pc ("value", "Value", i % 4 == 0 ? 100.0f : (i % 2 == 0 ? 55.0f : 25.0f)); b.b ("on", "On", true); b.pc ("prob", "Probability", 100); b.pc ("length", "Length", 100); b.pc ("smooth", "Smooth", 10);
    }
    b.at (P::MatBase);
    const Names src { "LFO 1", "LFO 2", "LFO 3", "Sequencer", "Envelope", "Random", "Manual", "MIDI CC", "Motion" };
    const Names dst { "None", "Decay", "Size", "Damping", "Diffusion", "Width", "Grain Size", "Scatter", "Pitch", "Spectral Blur", "Feedback", "Degrade", "Mix", "Density",
                      "Freeze Texture", "Freeze Position", "Mass", "Body", "Bloom", "Depth", "Grain Mix", "Spectral Mix", "Spectral Shift", "Time Position", "Time Rate", "Morph", "Resonance" };
    assert (src.size() == kNumSources && dst.size() == kNumDests);
    for (int i = 0; i < kNumRoutes; ++i)
    {
        b.pre = "mx" + std::to_string (i + 1) + "_"; b.preName = "Route " + std::to_string (i + 1) + " ";
        b.b ("on", "On", false); b.c ("src", "Source", src, std::min (i, 3)); b.c ("dst", "Target", dst, 0); b.f ("amt", "Amount", -100, 100, 25, 1, "%");
        b.pc ("min", "Min", 0); b.pc ("max", "Max", 100); b.c ("pol", "Polarity", { "Unipolar", "Bipolar", "Inverted" }, 1); b.f ("smooth", "Smoothing", 0, 1000, 20, 2, "ms");
    }
    b.at (P::Count);
    // Gesture-like and level parameters stay under direct user control while morphing.
    for (int i : { (int) P::InGain, (int) P::OutGain, (int) P::Mix, (int) P::MorphOn, (int) P::MorphPos, (int) P::FzReverb, (int) P::FzGrain,
                   (int) P::FzSpectral, (int) P::FzMode, (int) P::FzCapture, (int) P::TaManual, (int) P::SqReset, (int) P::MidiCC, (int) P::Manual })
        b.t[(size_t) i].morphable = false;
    return b.t;
}
} // namespace

const std::vector<ParamDef>& paramTable() { static const std::vector<ParamDef> t = build(); return t; }

int findParam (const std::string& id)
{
    static const auto map = [] { std::unordered_map<std::string, int> m; int i = 0; for (auto& p : paramTable()) m[p.id] = i++; return m; }();
    const auto it = map.find (id); return it == map.end() ? -1 : it->second;
}
} // namespace ta
