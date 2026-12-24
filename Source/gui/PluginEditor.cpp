#include "PluginEditor.h"
using namespace juce; using namespace ta;

// ---------------------------------------------------------------------------------------- ParamPage
static std::vector<int> range (int a, int b) { std::vector<int> v; for (int i = a; i <= b; ++i) v.push_back (i); return v; }
static String shortName (int i)
{
    String n (paramTable()[(size_t) i].name);
    for (auto* p : { "Global Phys ", "Analog Phys ", "Digital Phys ", "Exper. Phys ", "Analog Deg ", "Digital Deg ", "Exper. Deg ", "Analog Return ", "Digital Return ", "Exper. Return ", "Early Body ", "Dense Core ", "Long Tail ", "Physica ", "Body Gen ", "Timeline ", "Motion ", "Spectral ", "Grain ", "Freeze ", "Time ", "Seq ", "Analog ", "Digital ", "Exper. ", "LFO 1 ", "LFO 2 ", "LFO 3 " }) if (n.startsWith (p) && n.length() > String (p).length() && ! n.contains (">")) return n.substring (String (p).length());
    return n;
}
void ParamPage::build()
{
    const int n = (int) rows.size(); if (n == 0) return;
    const int h = jmin (maxRowHeight, (H - topOffset) / n); int y = topOffset;
    for (auto& row : rows)
    {
        float units = 0; for (auto& s : row) for (int p : s.params) units += ParamControl::units (p);
        const float gap = 10, cell = jmin (92.0f, ((float) W - gap * (float) row.size()) / units); float x = 0;
        for (auto& s : row)
        {
            const float x0 = x; for (size_t i = 0; i < s.params.size(); ++i)
            { const float w = cell * ParamControl::units (s.params[i]); auto c = std::make_unique<ParamControl> (proc, s.params[i], s.knob, ParamControl::Auto, true, (int) i < s.labels.size() ? s.labels[(int) i] : shortName (s.params[i])); c->setBounds (Rectangle<float> (x + 2.5f, (float) y + 19, w, (float) h - 25).reduced (2, 0).toNearestInt()); addAndMakeVisible (*c); ctl.push_back (std::move (c)); x += w; }
            const auto box = Rectangle<float> (x0, (float) y, x - x0 + 5, (float) h - 5).toNearestInt(); boxes.push_back (box); captions.push_back ({ s.title, box.withHeight (17).withTrimmedLeft (9), Justification::centredLeft }); x += gap;
        }
        y += h;
    }
}
void ParamPage::addAbsolute (int p, Rectangle<int> r, Knob k, ParamControl::Style s, bool label, const String& t) { auto c = std::make_unique<ParamControl> (proc, p, k, s, label, t.isEmpty() ? shortName (p) : t); c->setBounds (r); addAndMakeVisible (*c); ctl.push_back (std::move (c)); }
void ParamPage::paint (Graphics& g)
{
    for (auto& b : boxes) { g.setColour (col::panel); g.fillRoundedRectangle (b.toFloat(), 5); g.setColour (Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (b.toFloat().reduced (0.5f), 5, 1); }
    for (auto& c : captions) { g.setColour (col::creamDim); g.setFont (uiFont (10.5f)); g.drawFittedText (c.t.toUpperCase(), c.r, c.j, 1, 0.7f); }
}

// ------------------------------------------------------------------------------------------- Editor
enum Page { PAnalog, PDigital, PExper, PPhysica, PTime, PMotion, PSeq, PMatrix, PDegrade, PTail, PRouting, PMaster, PMorph };
StringArray TimeArchEditor::pageNames() { return { "Analog", "Digital", "Experimental", "Physica", "Time", "Motion", "Sequencer", "Matrix", "Degrade", "Tail", "Routing", "Master", "Morph" }; }

void TimeArchEditor::Canvas::paint (Graphics& g)
{
    g.fillAll (col::bg); g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.05f), 0, 0, Colours::black.withAlpha (0.12f), 0, (float) getHeight(), false)); g.fillAll();
    g.setColour (col::cream); g.setFont (uiFont (25).withExtraKerningFactor (0.16f)); g.drawText ("TIMEARCH", 18, 9, 220, 34, Justification::centredLeft); g.setColour (col::silverDark.brighter (0.3f)); g.setFont (uiFont (9.5f, false).withExtraKerningFactor (0.12f)); g.drawText ("TRIPLE ENGINE REVERB", 19, 39, 220, 12, Justification::centredLeft);
    const auto box = [&] (Rectangle<int> r, const String& t) { g.setColour (col::panel); g.fillRoundedRectangle (r.toFloat(), 6); g.setColour (Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6, 1); g.setColour (col::creamDim); g.setFont (uiFont (10.5f)); g.drawText (t, r.withHeight (18).withTrimmedLeft (10), Justification::centredLeft); };
    box ({ 1000, 60, 164, 212 }, "MASTER"); box ({ 16, 280, 560, 104 }, "MASSIVE MACROS"); box ({ 584, 280, 236, 104 }, "ENGINES"); box ({ 828, 280, 336, 104 }, "FREEZE");
}

TimeArchEditor::TimeArchEditor (TimeArchProcessor& p) : AudioProcessorEditor (p), proc (p), display (p), browser (p)
{
    setLookAndFeel (&look); addAndMakeVisible (canvas); canvas.setSize (W, H);
    const auto place = [this] (Component* c, Rectangle<int> r) { fixed.add (c); canvas.addAndMakeVisible (c); c->setBounds (r); };
    canvas.addAndMakeVisible (display); display.setBounds (16, 60, 976, 212); canvas.addChildComponent (browser); browser.setBounds (display.getBounds());
    presetName.setComponentID ("preset"); for (auto* b : { &bPrev, &bNext, &bSave, &bBrowse }) canvas.addAndMakeVisible (b);
    struct Lcd : Component { TimeArchProcessor& p; std::function<void()> click; explicit Lcd (TimeArchProcessor& q) : p (q) {} void paint (Graphics& g) override { drawLcd (g, getLocalBounds().toFloat(), 4); g.setColour (col::red); g.setFont (lcdFont (19)); g.drawFittedText (p.presets.currentName().toUpperCase(), getLocalBounds().reduced (12, 0), Justification::centredLeft, 1, 0.6f); const int i = p.presets.currentIndex(); if (i >= 0) { g.setColour (col::redDim.brighter (0.4f)); g.setFont (lcdFont (12)); g.drawText (String (i + 1).paddedLeft ('0', 3) + "/" + String ((int) p.presets.all().size()), getLocalBounds().reduced (12, 0), Justification::centredRight); } } void mouseUp (const MouseEvent&) override { click(); } };
    auto* lcd = new Lcd (proc); lcd->click = [this] { showBrowser (! browser.isVisible()); }; place (lcd, { 300, 12, 460, 38 });
    bPrev.setBounds (252, 12, 44, 38); bNext.setBounds (764, 12, 44, 38); bBrowse.setBounds (822, 12, 84, 38); bSave.setBounds (908, 12, 84, 38);
    bPrev.onClick = [this] { proc.presets.step (-1); browser.refresh(); }; bNext.onClick = [this] { proc.presets.step (1); browser.refresh(); }; bBrowse.onClick = [this] { showBrowser (! browser.isVisible()); }; bSave.onClick = [this] { browser.askSave(); };
    auto* by = new TextButton ("Bypass"); by->setClickingTogglesState (true); place (by, { 1080, 12, 84, 38 }); by->onClick = [this, by] { auto* b = proc.getBypassParameter(); b->beginChangeGesture(); b->setValueNotifyingHost (by->getToggleState() ? 1.0f : 0.0f); b->endChangeGesture(); }; by->setComponentID ("bypass");
    place (new ParamControl (proc, P::Mix, Knob::Red), { 1022, 78, 120, 122 }); place (new ParamControl (proc, P::InGain, Knob::Black), { 1008, 200, 72, 68 }); place (new ParamControl (proc, P::OutGain, Knob::Red), { 1084, 200, 72, 68 });
    for (int i = 0; i < 6; ++i) place (new ParamControl (proc, P::Mass + i, Knob::Black, ParamControl::Auto, true, shortName (P::Mass + i)), { 24 + i * 91, 296, 86, 86 });
    const int on[] = { P::AnOn, P::DgOn, P::ExOn }; const char* nm[] = { "Analog", "Digital", "Exper." }; for (int i = 0; i < 3; ++i) place (new ParamControl (proc, on[i], Knob::Black, ParamControl::Auto, false, nm[i]), { 592 + i * 74, 306, 72, 44 });
    place (new ParamControl (proc, P::TaOn, Knob::Black, ParamControl::Auto, false, "Timeline"), { 592, 350, 109, 28 }); auto* rt = new TextButton ("Retrigger"); place (rt, { 703, 350, 109, 28 });
    rt->onStateChange = [this, rt] { const bool d = rt->isDown(); if (d != (proc.param (P::TaManual)->getValue() > 0.5f)) proc.setParam (P::TaManual, d ? 1.0f : 0.0f); };
    const char* fz[] = { "Reverb", "Granular", "Spectral" }; for (int i = 0; i < 3; ++i) place (new FreezeButton (proc, P::FzReverb + i, fz[i]), { 836 + i * 80, 306, 78, 44 });
    place (new ParamControl (proc, P::FzMode, Knob::Black, ParamControl::Auto, false), { 840, 353, 232, 26 }); place (new ParamControl (proc, P::FzCapture, Knob::Black, ParamControl::Auto, true, "Capture"), { 1080, 294, 80, 86 });
    const auto names = pageNames(); const int tw = 1148 / names.size(); for (int i = 0; i < names.size(); ++i) { auto* t = tabs.add (new TextButton (names[i])); canvas.addAndMakeVisible (t); t->setBounds (16 + i * tw, 391, tw - 1, 32); t->onClick = [this, i] { showPage (i); }; }
    display.onEngine = [this] (int e) { sub[PTime] = e; if (current == PTime) rebuild(); }; browser.onLoaded = [this] { repaint(); };
    showPage (0); setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2); setSize (W, H); startTimerHz (8);
}
TimeArchEditor::~TimeArchEditor() { setLookAndFeel (nullptr); }
void TimeArchEditor::resized() { canvas.setTransform (AffineTransform::scale ((float) getWidth() / W)); }
void TimeArchEditor::paint (Graphics& g) { g.fillAll (col::bg); }
void TimeArchEditor::timerCallback() { for (auto* c : fixed) { if (c->getComponentID() == "bypass") static_cast<TextButton*> (c)->setToggleState (proc.getBypassParameter()->getValue() > 0.5f, dontSendNotification); else if (c->getY() < 50) c->repaint(); } }
void TimeArchEditor::showBrowser (bool b) { browser.setVisible (b); display.setVisible (! b); bBrowse.setToggleState (b, dontSendNotification); if (b) browser.refresh(); }
void TimeArchEditor::showPage (int i)
{
    current = i; for (int k = 0; k < tabs.size(); ++k) tabs[k]->setToggleState (k == i, dontSendNotification);
    display.setView (i == PMotion || i == PSeq || i == PMatrix ? MainDisplay::Modulation : i == PRouting ? MainDisplay::Routing : MainDisplay::Timeline); if (i <= PExper) display.setEngine (i); if (i == PTime) display.setEngine (sub[PTime]); rebuild();
}
TextButton& TimeArchEditor::tab (const String& t, Rectangle<int> r, bool on, std::function<void()> fn) { auto b = std::make_unique<TextButton> (t); b->setToggleState (on, dontSendNotification); b->onClick = std::move (fn); return static_cast<TextButton&> (page->own (std::move (b), r)); }

void TimeArchEditor::rebuild()
{
    page = std::make_unique<ParamPage> (proc); auto& pg = *page; canvas.addAndMakeVisible (pg); pg.setBounds (16, 430, ParamPage::W, ParamPage::H);
    const Knob A = Knob::Cream, D = Knob::Black, X = Knob::Anthracite; const Knob ek[] = { A, D, X }; const char* en[] = { "Analog", "Digital", "Experimental" };
    const auto selector = [&] (StringArray n) { for (int i = 0; i < n.size(); ++i) tab (n[i], { i * 126, 0, 124, 30 }, sub[current] == i, [this, i] { Component::SafePointer<TimeArchEditor> s (this); MessageManager::callAsync ([s, i] { if (s) { s->sub[s->current] = i; if (s->current == PTime) s->display.setEngine (i); s->rebuild(); } }); }); };
    const int s = sub[current];
    switch (current)
    {
        case PAnalog: pg.maxRowHeight = 150; pg.addRow ({ { "Analog reverb", A, range (P::AnAlgo, P::AnDamp) }, { "Colour", A, { P::AnChar, P::AnSat } } }); pg.addRow ({ { "Movement and space", A, range (P::AnModD, P::AnModR) }, { "Output", A, { P::AnEL, P::AnWidth, P::ret (0, Rt::Level), P::ret (0, Rt::Pan) }, { "Early/Late", "Width", "Level", "Pan" } } }); break;
        case PDigital: pg.maxRowHeight = 150; pg.addRow ({ { "Digital reverb", D, range (P::DgChar, P::DgDamp) } }); pg.addRow ({ { "Movement and space", D, range (P::DgMod, P::DgDepth) }, { "Output", D, { P::ret (1, Rt::Level), P::ret (1, Rt::Pan) } } }); break;
        case PExper: pg.addRow ({ { "FDN core", X, range (P::ExDecay, P::ExFdn) }, { "Time manipulation", X, range (P::TmReverse, P::TmBlur) } }); pg.addRow ({ { "Granular", X, range (P::GrSize, P::GrBuffer) } }); pg.addRow ({ { "Spectral", X, range (P::SpSize, P::SpMix) } }); break;
        case PPhysica: { selector ({ "Global", "Analog", "Digital", "Experimental" }); pg.topOffset = 38; pg.maxRowHeight = 148; const Knob k = s == 0 ? D : ek[s - 1]; const auto q = [s] (std::initializer_list<int> l) { std::vector<int> v; for (int i : l) v.push_back (P::phys (s, i)); return v; };
            pg.addRow ({ { "Physica", k, q ({ Ph::On, Ph::Mix }) }, { "Exciter", k, q ({ Ph::Excite, Ph::Transient }) }, { "Resonator", k, q ({ Ph::Material, Ph::Resonance, Ph::Decay, Ph::Damping, Ph::Tension, Ph::Stiffness }) } }); pg.addRow ({ { "Body and tone", k, q ({ Ph::Body, Ph::Bright, Ph::Disperse }) }, { "Dynamics and character", k, q ({ Ph::Dynamics, Ph::Character }) } }); break; }
        case PTime:
        {
            selector ({ "Analog", "Digital", "Experimental" }); const char* ln[] = { "Bloom", "Body", "Density", "Degrade", "Granular", "Spectral" }; const char* hd[] = { "Lane", "Start", "Maximum at", "Intensity", "Curve", "Smoothing", "Custom shape" }; const int cx[] = { 0, 110, 216, 322, 428, 558, 664 }, cw[] = { 104, 100, 100, 100, 124, 100, 100 };
            for (int c = 0; c < 7; ++c) pg.addCaption (hd[c], { cx[c], 34, cw[c], 14 });
            for (int l = 0; l < lanesFor (s); ++l) for (int c = 0; c < 7; ++c) pg.addAbsolute (P::lane (s, l, c), { cx[c], 50 + l * 33, cw[c], 31 }, ek[s], c == 0 || c == 4 ? ParamControl::Auto : ParamControl::Box, false, c == 0 ? ln[l] : "");
            const int fy = 50 + lanesFor (s) * 33 + 4; pg.addAbsolute (P::fade (s, Fd::On), { 0, fy, 104, 31 }, ek[s], ParamControl::Auto, false, "Fade"); pg.addAbsolute (P::fade (s, Fd::Start), { 110, fy, 100, 31 }, ek[s], ParamControl::Box, false); pg.addAbsolute (P::fade (s, Fd::Release), { 216, fy, 100, 31 }, ek[s], ParamControl::Box, false); pg.addCaption ("start / release", { 326, fy, 110, 31 }, Justification::centredLeft);
            pg.addCaption ("Clock", { 790, 4, 200, 16 }, Justification::centredLeft); pg.addAbsolute (P::TaPos, { 790, 24, 150, 146 }, Knob::Red, ParamControl::Auto, true, "Time position"); pg.addAbsolute (P::TaTrigger, { 960, 24, 180, 40 }, D, ParamControl::Auto, true); pg.addAbsolute (P::TaPlay, { 960, 70, 180, 40 }, D, ParamControl::Auto, true); pg.addAbsolute (P::TaUnit, { 960, 116, 180, 40 }, D, ParamControl::Auto, true);
            pg.addAbsolute (P::TaRate, { 790, 190, 100, 100 }, D, ParamControl::Auto, true); pg.addAbsolute (P::TaThresh, { 900, 190, 100, 100 }, D, ParamControl::Auto, true); pg.addAbsolute (P::TaRearm, { 1010, 190, 100, 100 }, D, ParamControl::Auto, true); break;
        }
        case PMotion: { pg.addRow ({ { "Rhythmic motion", D, range (P::RmOn, P::RmX) } }); std::vector<int> l[3]; for (int i = 0; i < 3; ++i) l[i] = range (P::lfo (i, 0), P::lfo (i, Lf::N - 1)); pg.addRow ({ { "LFO 1", X, l[0] }, { "LFO 2", X, l[1] }, { "LFO 3", X, l[2] } }); pg.addRow ({ { "Envelope follower", A, { P::EnvAtk, P::EnvRel }, { "Attack", "Release" } }, { "Random", A, { P::RndRate }, { "Rate" } }, { "Manual / MIDI", A, { P::Manual, P::MidiCC } } }); break; }
        case PSeq:
        {
            const int w = 66; const char* rn[] = { "Value", "On", "Prob", "Length", "Smooth" }; const int y[] = { 0, 104, 132, 158, 184 }, h[] = { 102, 28, 25, 25, 25 };
            for (int q = 0; q < 5; ++q) { pg.addCaption (rn[q], { 0, y[q], 56, h[q] }, Justification::centredLeft); for (int i = 0; i < kNumSteps; ++i) pg.addAbsolute (P::step (i, q), { 60 + i * (w + 2), y[q], w, h[q] }, D, q == 0 ? ParamControl::Bar : q == 1 ? ParamControl::Auto : ParamControl::Box, false, String (i + 1)); }
            pg.topOffset = 222; pg.addRow ({ { "16-step sequencer (assign it as a source in Matrix)", D, range (P::SqOn, P::SqReset) } }); break;
        }
        case PMatrix:
        {
            selector ({ "Routes 1-8", "Routes 9-16" }); const char* hd[] = { "Route", "Source", "Target", "Amount", "Minimum", "Maximum", "Polarity", "Smoothing" }; const int o[] = { Mx::On, Mx::Source, Mx::Dest, Mx::Amount, Mx::Min, Mx::Max, Mx::Polarity, Mx::Smooth }, cw[] = { 74, 170, 190, 170, 120, 120, 150, 140 };
            for (int r = 0; r < 8; ++r) { int x = 0; for (int c = 0; c < 8; ++c) { if (r == 0) pg.addCaption (hd[c], { x, 36, cw[c], 14 }); const bool box = c == 3 || c == 4 || c == 5 || c == 7; pg.addAbsolute (P::route (s * 8 + r, o[c]), { x, 52 + r * 35, cw[c], 32 }, D, box ? ParamControl::Box : ParamControl::Auto, false, c == 0 ? String (s * 8 + r + 1) : ""); x += cw[c] + 2; } }
            break;
        }
        case PDegrade: { selector ({ "Analog", "Digital", "Experimental" }); pg.topOffset = 38; pg.maxRowHeight = 148; const auto q = [s] (std::initializer_list<int> l) { std::vector<int> v; for (int i : l) v.push_back (P::deg (s, i)); return v; };
            pg.addRow ({ { "Degradation", ek[s], q ({ Dg::On, Dg::Char, Dg::Amount, Dg::Mix }) }, { "Tail envelope", ek[s], q ({ Dg::Env, Dg::EnvTime }), { "Depth", "Time" } }, { "Digital", ek[s], q ({ Dg::Bits, Dg::Rate }) } }); pg.addRow ({ { "Tape", ek[s], q ({ Dg::Sat, Dg::Wow, Dg::Flutter, Dg::Dropout }) }, { "Dust", ek[s], q ({ Dg::Noise, Dg::Crackle }) } }); break; }
        case PTail: pg.maxRowHeight = 150; pg.addRow ({ { "Early body", A, range (P::layer (0, 0), P::layer (0, 3)) }, { "Dense core", D, range (P::layer (1, 0), P::layer (1, 3)) }, { "Long tail", X, range (P::layer (2, 0), P::layer (2, 3)) } }); pg.addRow ({ { "Body generator", D, range (P::BdOn, P::BdDecay) } }); break;
        case PRouting: { pg.addRow ({ { "Routing", D, range (P::RouteMode, P::XPhase) }, { "Wet bus", D, { P::WetTrim, P::Width_ }, { "Trim", "Width" } } }); pg.addRow ({ { "Custom sends", D, range (P::SInA, P::SXD) } }); std::vector<ParamPage::Section> r; for (int e = 0; e < 3; ++e) r.push_back ({ String (en[e]) + " return", ek[e], range (P::ret (e, 0), P::ret (e, Rt::N - 1)), { "Level", "Pan", "Width", "Phase", "Mute", "Solo", "Byp" } }); pg.addRow (r); break; }
        case PMaster: pg.addRow ({ { "Equaliser", D, range (P::EqOn, P::EqHc), { "EQ" } }, { "Scope", D, { P::FxScope }, { "Apply to" } } }); pg.addRow ({ { "Compressor", A, range (P::CpOn, P::CpMake), { "Comp", "Type" } } }); pg.addRow ({ { "Saturation", X, range (P::SaOn, P::SaMix), { "Sat", "Type", "Drive", "Mix" } }, { "Stereo", X, range (P::SwOn, P::SwMono), { "Stereo", "Width", "Rotation", "Mid/Side", "Mono bass" } } }); break;
        case PMorph:
        {
            pg.addCaption ("Store the current sound in two or more slots, switch Morph on and move the red knob", { 10, 8, 700, 18 }, Justification::centredLeft); pg.addAbsolute (P::MorphOn, { 10, 60, 110, 46 }, D, ParamControl::Auto, false, "Morph"); pg.addAbsolute (P::MorphPos, { 150, 36, 200, 220 }, Knob::Red, ParamControl::Auto, true, "Position");
            for (int i = 0; i < kMorphSlots; ++i)
            {
                pg.addCaption ("State " + String::charToString ((juce_wchar) ('A' + i)), { 400 + i * 146, 40, 134, 16 }); auto again = [this] { Component::SafePointer<TimeArchEditor> q (this); MessageManager::callAsync ([q] { if (q) q->rebuild(); }); }; const bool f = proc.engine.morphFilled (i);
                tab (f ? "Stored" : "Store", { 400 + i * 146, 60, 134, 46 }, f, [this, i, again] { proc.storeMorph (i); again(); }); auto& c = tab ("Clear", { 400 + i * 146, 110, 134, 34 }, false, [this, i, again] { proc.engine.clearMorph (i); again(); }); c.setEnabled (f);
                auto& l = tab ("Recall", { 400 + i * 146, 148, 134, 34 }, false, [this, i] { std::vector<float> v; for (int k = 0; k < P::Count; ++k) v.push_back (paramTable()[(size_t) k].morphable ? paramTable()[(size_t) k].toPlain (proc.engine.morphValue (i, k)) : proc.param (k)->convertFrom0to1 (proc.param (k)->getValue())); proc.applyValues (v); }); l.setEnabled (f);
            }
            break;
        }
        default: break;
    }
    pg.build();
}
