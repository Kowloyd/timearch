#include "Displays.h"
using namespace juce; using namespace ta;
static const char* const kEng[] = { "ANALOG", "DIGITAL", "EXPERIMENTAL" };
static const char* const kLane[] = { "BLOOM", "BODY", "DENSITY", "DEGRADE", "GRANULAR", "SPECTRAL" };

MainDisplay::MainDisplay (TimeArchProcessor& p) : proc (p) { startTimerHz (30); }
void MainDisplay::timerCallback()
{
    for (int i = 0; i < kNumSources; ++i) hist[(size_t) i][(size_t) histPos] = proc.engine.vis.source[i].load();
    histPos = (histPos + 1) % 200; if (dragLane < 0) { double e = 10; for (int l = 0; l < lanesFor (engine); ++l) if (value (P::lane (engine, l, Ln::On)) > 0.5f) e = jmax (e, (double) value (P::lane (engine, l, Ln::End))); if (value (P::fade (engine, Fd::On)) > 0.5f) e = jmax (e, (double) value (P::fade (engine, Fd::Start)) + value (P::fade (engine, Fd::Release))); span = jmin (120.0, e * 1.15); }
    if (isShowing()) repaint();
}
Rectangle<int> MainDisplay::plot() const { return getLocalBounds().withTrimmedLeft (92).withTrimmedRight (196).withTrimmedTop (30).withTrimmedBottom (22); }
float MainDisplay::xOf (double t) const { const auto r = plot().toFloat(); return r.getX() + r.getWidth() * (float) (t / span); }
double MainDisplay::tOf (float x) const { const auto r = plot().toFloat(); return jlimit (0.0, span, (double) (x - r.getX()) / r.getWidth() * span); }
int MainDisplay::laneAt (int y) const { const auto r = plot(); const int n = lanesFor (engine); const int l = (y - r.getY()) * n / jmax (1, r.getHeight()); return y >= r.getY() && l < n ? l : -1; }

void MainDisplay::paint (Graphics& g)
{
    drawLcd (g, getLocalBounds().toFloat(), 6); if (view == Modulation) paintModulation (g); else if (view == Routing) paintRouting (g); else paintTimeline (g);
    paintSide (g, getLocalBounds().removeFromRight (188).reduced (12, 10));
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.035f), 0, 0, Colours::transparentWhite, 0, (float) getHeight() * 0.5f, false)); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2), 5);
}
void MainDisplay::paintSide (Graphics& g, Rectangle<int> r)
{
    auto& v = proc.engine.vis; g.setColour (col::redFaint.brighter (0.2f)); g.drawVerticalLine (r.getX() - 10, 10, (float) getHeight() - 10);
    auto top = r.removeFromTop (46); g.setFont (lcdFont (40)); g.setColour (value (P::TaOn) > 0.5f ? col::red : col::redDim); g.drawText (String (v.time.load(), 1), top, Justification::centredRight);
    g.setFont (lcdFont (11)); g.setColour (col::redDim.brighter (0.5f)); g.drawText (value (P::TaOn) > 0.5f ? (value (P::TaUnit) > 0.5f ? "TIMELINE  BEATS" : "TIMELINE  SECONDS") : "TIMELINE OFF", r.removeFromTop (16), Justification::centredRight); r.removeFromTop (6);
    const auto meter = [&] (const char* n, float pk, bool on) {
        auto l = r.removeFromTop (15); g.setColour (on ? col::red : col::redDim); g.setFont (lcdFont (11)); g.drawText (n, l.removeFromLeft (62), Justification::centredLeft); const float x = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (pk, -60.0f) + 60) / 66); const int seg = 18; const float w = (float) l.getWidth() / seg;
        for (int i = 0; i < seg; ++i) { g.setColour ((float) i < x * seg && on ? col::red : col::redFaint); g.fillRect ((float) l.getX() + (float) i * w, (float) l.getY() + 4, w - 1.5f, 7.0f); } };
    const int act = v.activeBits.load(); meter ("IN", v.inPeak, true); meter ("ANALOG", v.enginePeak[0], act & 1); meter ("DIGITAL", v.enginePeak[1], act & 2); meter ("EXPER.", v.enginePeak[2], act & 4); meter ("OUT", v.outPeak, true); r.removeFromTop (5);
    const int fz = v.freezeBits.load(); g.setFont (lcdFont (11)); auto l = r.removeFromTop (15); const char* f[] = { "FZ REV", "FZ GRN", "FZ SPC" }; const int w = l.getWidth() / 3; for (int i = 0; i < 3; ++i) { g.setColour (fz & (1 << i) ? col::red : col::redDim.darker (0.3f)); g.drawText (f[i], l.removeFromLeft (w), Justification::centredLeft); }
    g.setColour (col::redDim.brighter (0.5f)); g.drawText ("GRAINS " + String (v.grains.load()) + "   GR " + String (v.gr.load(), 1), r.removeFromTop (15), Justification::centredLeft);
}

void MainDisplay::paintTimeline (Graphics& g)
{
    const auto r = plot(); const int n = lanesFor (engine); const bool on = value (P::TaOn) > 0.5f; g.setFont (lcdFont (13));
    int x = r.getX(); for (int e = 0; e < 3; ++e) { const int w = e == 2 ? 110 : 76; g.setColour (e == engine ? col::red : col::redDim); g.drawText (kEng[e], x, 9, w, 16, Justification::centredLeft); if (e == engine) g.fillRect (x, 25, w - 14, 1); x += w; }
    g.setColour (col::redDim); g.drawText ("EVOLUTION", 12, 9, 80, 16, Justification::centredLeft);
    const double stepT = span > 60 ? 20 : span > 24 ? 5 : span > 12 ? 2 : 1; g.setFont (lcdFont (10.5f));
    for (double t = 0; t <= span; t += stepT) { const float px = xOf (t); g.setColour (col::redFaint); g.drawVerticalLine ((int) px, (float) r.getY(), (float) r.getBottom()); g.setColour (col::redDim); g.drawText (String (t, 0), (int) px - 16, r.getBottom() + 4, 32, 12, Justification::centred); }
    const float h = (float) r.getHeight() / (float) n; float fd[3]; for (int i = 0; i < 3; ++i) fd[i] = value (P::fade (engine, i));
    const double now = proc.engine.vis.time.load();
    for (int l = 0; l < n; ++l)
    {
        const auto v = [&] (int p) { return value (P::lane (engine, l, p)); }; const bool lon = v (Ln::On) > 0.5f; const float y0 = (float) r.getY() + h * (float) (l + 1) - 2, hh = h - 5;
        g.setColour (lon ? col::red : col::redDim.darker (0.2f)); g.setFont (lcdFont (11.5f)); g.drawText (kLane[l], 12, (int) (y0 - h * 0.5f) - 7, 74, 14, Justification::centredLeft); g.setColour (col::redFaint.brighter (0.15f)); g.drawHorizontalLine ((int) y0 + 1, (float) r.getX(), (float) r.getRight()); if (! lon) continue;
        Path p; p.startNewSubPath ((float) r.getX(), y0); for (int px = 0; px <= r.getWidth(); px += 2) { const double t = span * px / r.getWidth(); p.lineTo ((float) (r.getX() + px), y0 - hh * (float) (laneValue (t, v (Ln::Start), v (Ln::End), v (Ln::Intensity) * 0.01, (int) v (Ln::Curve), v (Ln::Shape) * 0.01) * fadeValue (t, fd))); }
        Path fill (p); fill.lineTo ((float) r.getRight(), y0); fill.closeSubPath(); g.setColour (col::red.withAlpha (on ? 0.20f : 0.08f)); g.fillPath (fill); g.setColour (on ? col::red : col::redDim); g.strokePath (p, PathStrokeType (1.5f));
        for (int q : { (int) Ln::Start, (int) Ln::End }) { const float px = xOf (v (q)); g.setColour (l == dragLane && q == dragPar ? col::cream : col::red); g.fillRect (px - 2.5f, y0 - 5, 5.0f, 5.0f); }
        if (on) { const float a = proc.engine.vis.lanes[engine][l].load(), px = xOf (jmin (now, span)); g.setColour (col::cream); g.fillEllipse (px - 2.5f, y0 - hh * a - 2.5f, 5, 5); }
    }
    if (on) { g.setColour (col::red); g.drawVerticalLine ((int) xOf (jmin (now, span)), (float) r.getY() - 2, (float) r.getBottom() + 2); }
}
void MainDisplay::paintModulation (Graphics& g)
{
    const char* nm[] = { "LFO 1", "LFO 2", "LFO 3", "SEQ", "ENVELOPE", "RANDOM", "MANUAL", "MIDI CC", "MOTION" }; auto r = getLocalBounds().withTrimmedRight (200).reduced (12, 8); const int cw = r.getWidth() / 3, ch = r.getHeight() / 3;
    for (int i = 0; i < kNumSources; ++i)
    {
        const auto c = Rectangle<int> (r.getX() + i % 3 * cw, r.getY() + i / 3 * ch, cw, ch).reduced (5, 3); g.setColour (col::redDim.brighter (0.4f)); g.setFont (lcdFont (11)); g.drawText (nm[i], c.withHeight (13), Justification::centredLeft);
        g.setColour (col::red); g.drawText (String (roundToInt (proc.engine.vis.source[i].load() * 100)), c.withHeight (13), Justification::centredRight); const auto b = c.withTrimmedTop (15).toFloat(); g.setColour (col::redFaint); g.drawRect (b, 1);
        Path p; for (int k = 0; k < 200; ++k) { const float x = b.getX() + b.getWidth() * (float) k / 199, y = b.getBottom() - 2 - (b.getHeight() - 4) * hist[(size_t) i][(size_t) ((histPos + k) % 200)]; if (k) p.lineTo (x, y); else p.startNewSubPath (x, y); } g.setColour (col::red); g.strokePath (p, PathStrokeType (1.4f));
    }
}
void MainDisplay::paintRouting (Graphics& g)
{
    std::vector<float> v; v.reserve (P::Count); for (int i = 0; i < P::Count; ++i) v.push_back (value (i));
    bool act[3] = { v[P::AnOn] > 0.5f, v[P::DgOn] > 0.5f, v[P::ExOn] > 0.5f }, chain[3]; for (int e = 0; e < 3; ++e) chain[e] = act[e] && ! ((int) v[P::RouteMode] == 1 && v[(size_t) P::ret (e, Rt::Bypass)] > 0.5f);
    const auto gr = RoutingGraph::build (v.data(), chain); const auto r = getLocalBounds().withTrimmedRight (200).reduced (16, 12).toFloat(); g.setFont (lcdFont (13)); g.setColour (col::redDim.brighter (0.4f)); g.drawText ("ROUTING  " + String (paramTable()[P::RouteMode].choices[(size_t) v[P::RouteMode]]).toUpperCase(), r.withHeight (16), Justification::centredLeft);
    int col3[3] = { 1, 1, 1 }; for (int k = 0; k < 3; ++k) for (int e : gr.order) for (int f = 0; f < 3; ++f) if (gr.edge[f][e] > 0) col3[e] = jmax (col3[e], col3[f] + 1);
    const auto box = [&] (float cx, float cy, float w = 124.0f) { return Rectangle<float> (w, 30).withCentre ({ r.getX() + r.getWidth() * cx, r.getY() + 18 + (r.getHeight() - 18) * cy }); }; const auto in = box (0.05f, 0.5f, 56), out = box (0.95f, 0.5f, 56); Rectangle<float> b[3]; for (int e = 0; e < 3; ++e) b[e] = box (0.10f + 0.215f * (float) col3[e], 0.17f + 0.33f * (float) e);
    const auto wire = [&] (Rectangle<float> a, Rectangle<float> c, float gain, bool bad) { Path p; const auto s = Point<float> (a.getRight(), a.getCentreY()), t = Point<float> (c.getX(), c.getCentreY()); p.startNewSubPath (s); p.cubicTo (s.translated (30, 0), t.translated (-30, 0), t); g.setColour (bad ? col::creamDim.withAlpha (0.5f) : col::red.withAlpha (0.25f + 0.75f * jlimit (0.0f, 1.0f, gain))); if (bad) { Path d; const float ds[] = { 4, 4 }; PathStrokeType (1.2f).createDashedStroke (d, p, ds, 2); g.fillPath (d); } else g.strokePath (p, PathStrokeType (1.6f)); };
    for (int e = 0; e < 3; ++e) { if (! chain[e]) continue; if (gr.in[e] > 0) wire (in, b[e], (float) gr.in[e], false); bool fwd = false; for (int f = 0; f < 3; ++f) if (chain[f]) { if (gr.edge[e][f] > 0) { wire (b[e], b[f], (float) gr.edge[e][f], false); fwd = true; } if (gr.rejected[e][f]) wire (b[e], b[f], 1, true); } if (! (fwd && (int) v[P::RouteMode] == 1)) wire (b[e], out, 1, false); }
    const auto draw = [&] (Rectangle<float> q, const String& t, bool on) { g.setColour (col::lcd); g.fillRect (q); g.setColour (on ? col::red : col::redDim); g.drawRect (q, 1.4f); g.drawFittedText (t, q.toNearestInt(), Justification::centred, 1, 0.8f); }; draw (in, "IN", true); draw (out, "OUT", true);
    const String lo (roundToInt (v[P::XLow])), hi (roundToInt (v[P::XHigh])); for (int e = 0; e < 3; ++e) draw (b[e], gr.split ? (e == 0 ? "ANALOG <" + lo : e == 1 ? String ("DIGITAL MID") : "EXPER. >" + hi) : String (kEng[e]), chain[e]);
    if (proc.engine.vis.rejectedBits.load()) { g.setColour (col::creamDim); g.setFont (lcdFont (11)); g.drawText ("DASHED: BLOCKED, WOULD CREATE A LOOP", r, Justification::bottomLeft); }
}
void MainDisplay::hit (Point<int> p, int& lane, int& par) const { lane = view == Timeline || view == Meters ? laneAt (p.y) : -1; par = -1; if (lane < 0) return; float best = 9; for (int q : { (int) Ln::Start, (int) Ln::End }) { const float d = std::abs (xOf (value (P::lane (engine, lane, q))) - (float) p.x); if (d < best) { best = d; par = q; } } }
void MainDisplay::mouseMove (const MouseEvent& e) { int l, p; hit (e.getPosition(), l, p); setMouseCursor (p >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor); }
void MainDisplay::mouseDown (const MouseEvent& e)
{
    if (view == Modulation || view == Routing) return;
    if (e.y < 28) { int x = plot().getX(); for (int k = 0; k < 3; ++k) { const int w = k == 2 ? 110 : 76; if (e.x >= x && e.x < x + w) { setEngine (k); if (onEngine) onEngine (k); return; } x += w; } }
    hit (e.getPosition(), dragLane, dragPar); if (dragPar >= 0) proc.param (P::lane (engine, dragLane, dragPar))->beginChangeGesture(); else { if (e.x < plot().getX() && dragLane >= 0) { const int i = P::lane (engine, dragLane, Ln::On); proc.setParam (i, value (i) > 0.5f ? 0.0f : 1.0f); } dragLane = -1; }
}
void MainDisplay::mouseDrag (const MouseEvent& e) { if (dragLane >= 0 && dragPar >= 0) { auto* p = proc.param (P::lane (engine, dragLane, dragPar)); const auto& d = paramTable()[(size_t) P::lane (engine, dragLane, dragPar)]; p->setValueNotifyingHost (d.toNorm (jlimit (d.min, d.max, (float) tOf ((float) e.x)))); } }
void MainDisplay::mouseUp (const MouseEvent&) { if (dragLane >= 0 && dragPar >= 0) proc.param (P::lane (engine, dragLane, dragPar))->endChangeGesture(); dragLane = dragPar = -1; }

// ------------------------------------------------------------------------------------------------
PresetBrowser::PresetBrowser (TimeArchProcessor& p) : proc (p)
{
    list.setModel (this); list.setRowHeight (20); for (auto* c : std::initializer_list<Component*> { &list, &search, &cat, &bSaveAs, &bRename, &bDelete, &bImport, &bExport }) addAndMakeVisible (c);
    search.setTextToShowWhenEmpty ("SEARCH", col::redDim); search.setFont (lcdFont (13)); search.onTextChange = [this] { refresh(); }; cat.onChange = [this] { refresh(); }; bSaveAs.onClick = [this] { askSave(); };
    bRename.onClick = [this] { const int i = selected(); if (i < 0 || proc.presets.all()[(size_t) i].factory) { message ("Only user presets can be renamed."); return; } ask ("Rename preset", proc.presets.all()[(size_t) i].name, [this, i] (String n) { if (! proc.presets.rename (i, n)) message ("Rename failed: the name is empty or already used."); refresh(); }); };
    bDelete.onClick = [this] { const int i = selected(); if (i < 0 || proc.presets.all()[(size_t) i].factory) { message ("Only user presets can be deleted."); return; } dialog = std::make_unique<AlertWindow> ("Delete preset", "Delete \"" + proc.presets.all()[(size_t) i].name + "\"? This cannot be undone.", MessageBoxIconType::NoIcon, this); dialog->addButton ("Delete", 1); dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey)); dialog->enterModalState (true, ModalCallbackFunction::create ([this, i] (int r) { if (r == 1) { proc.presets.remove (i); refresh(); } dialog.reset(); })); };
    bImport.onClick = [this] { chooser = std::make_unique<FileChooser> ("Import preset", File(), "*.timearch"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& f) { int bad = 0; for (auto& x : f.getResults()) bad += ! proc.presets.importFile (x); if (bad) message (String (bad) + " file(s) are not TimeArch presets."); refresh(); }); };
    bExport.onClick = [this] { const int i = selected(); if (i < 0) { message ("Select a preset first."); return; } chooser = std::make_unique<FileChooser> ("Export preset", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (File::createLegalFileName (proc.presets.all()[(size_t) i].name) + ".timearch"), "*.timearch"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this, i] (const FileChooser& f) { if (f.getResult() != File() && ! proc.presets.exportFile (i, f.getResult())) message ("Export failed."); }); };
    refresh();
}
void PresetBrowser::message (const String& t) { dialog = std::make_unique<AlertWindow> ("TimeArch", t, MessageBoxIconType::NoIcon, this); dialog->addButton ("OK", 0, KeyPress (KeyPress::returnKey)); dialog->enterModalState (true, ModalCallbackFunction::create ([this] (int) { dialog.reset(); })); }
void PresetBrowser::ask (const String& title, const String& init, std::function<void (String)> fn)
{
    dialog = std::make_unique<AlertWindow> (title, "", MessageBoxIconType::NoIcon, this); dialog->addTextEditor ("n", init, "Name"); dialog->addButton ("OK", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([this, fn] (int r) { const auto n = dialog->getTextEditorContents ("n"); dialog.reset(); if (r == 1) fn (n); }));
}
void PresetBrowser::askSave() { ask ("Save preset as", proc.presets.currentName(), [this] (String n) { if (! proc.presets.saveUser (n)) message ("The preset could not be saved."); refresh(); if (onLoaded) onLoaded(); }); }
void PresetBrowser::refresh()
{
    const auto old = cat.getText(); cat.clear (dontSendNotification); cat.addItem ("ALL", 1); int id = 2; for (auto& c : proc.presets.categories()) cat.addItem (c.toUpperCase(), id++); cat.setSelectedId (1, dontSendNotification); for (int i = 0; i < cat.getNumItems(); ++i) if (cat.getItemText (i) == old) cat.setSelectedItemIndex (i, dontSendNotification);
    shown.clear(); const auto q = search.getText().trim(), c = cat.getText(); const auto& a = proc.presets.all(); for (size_t i = 0; i < a.size(); ++i) if ((q.isEmpty() || a[i].name.containsIgnoreCase (q) || a[i].category.containsIgnoreCase (q)) && (cat.getSelectedId() == 1 || a[i].category.equalsIgnoreCase (c))) shown.push_back ((int) i);
    list.updateContent(); for (size_t i = 0; i < shown.size(); ++i) if (a[(size_t) shown[i]].name == proc.presets.currentName()) list.selectRow ((int) i); repaint();
}
void PresetBrowser::paint (Graphics& g) { drawLcd (g, getLocalBounds().toFloat(), 6); g.setColour (col::redDim.brighter (0.4f)); g.setFont (lcdFont (11)); g.drawText (String (shown.size()) + " PRESETS", getLocalBounds().removeFromLeft (196).removeFromBottom (24).reduced (12, 2), Justification::centredLeft); }
void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (10); auto l = r.removeFromLeft (180); r.removeFromLeft (10); list.setBounds (r); search.setBounds (l.removeFromTop (26)); l.removeFromTop (5); cat.setBounds (l.removeFromTop (24)); l.removeFromTop (6); bSaveAs.setBounds (l.removeFromTop (30));
    auto a = l.removeFromTop (30); bRename.setBounds (a.removeFromLeft (90)); bDelete.setBounds (a); a = l.removeFromTop (30); bImport.setBounds (a.removeFromLeft (90)); bExport.setBounds (a);
}
void PresetBrowser::paintListBoxItem (int row, Graphics& g, int w, int h, bool sel)
{
    if (! isPositiveAndBelow (row, (int) shown.size())) return;
    const auto& p = proc.presets.all()[(size_t) shown[(size_t) row]]; if (sel) { g.setColour (col::redDim); g.fillRect (0, 0, w, h); }
    g.setFont (lcdFont (13.5f)); g.setColour (sel ? col::cream : col::red); g.drawText (p.name, 8, 0, w / 2, h, Justification::centredLeft); g.setColour (sel ? col::creamDim : col::redDim.brighter (0.4f)); g.setFont (lcdFont (11.5f)); g.drawText (p.category.toUpperCase() + (p.factory ? "" : "  USER"), w / 2, 0, w / 2 - 14, h, Justification::centredRight);
}
void PresetBrowser::listBoxItemClicked (int row, const MouseEvent&) { returnKeyPressed (row); }
void PresetBrowser::returnKeyPressed (int row) { if (isPositiveAndBelow (row, (int) shown.size())) { proc.presets.load (shown[(size_t) row]); if (onLoaded) onLoaded(); repaint(); } }
