#include "LookAndFeel.h"
using namespace juce;

Font lcdFont (float h, bool bold) { return Font (FontOptions (Font::getDefaultMonospacedFontName(), h, bold ? Font::bold : Font::plain)); }
Font uiFont (float h, bool bold) { return Font (FontOptions (Font::getDefaultSansSerifFontName(), h, bold ? Font::bold : Font::plain)); }
void drawLcd (Graphics& g, Rectangle<float> r, float rad)
{
    g.setColour (col::edge); g.fillRoundedRectangle (r, rad); g.setColour (Colours::white.withAlpha (0.10f)); g.drawLine (r.getX() + rad, r.getBottom(), r.getRight() - rad, r.getBottom(), 1);
    g.setColour (col::lcd); g.fillRoundedRectangle (r.reduced (1.5f), rad - 1);
}

TimeArchLook::TimeArchLook()
{
    setColour (PopupMenu::backgroundColourId, col::lcd); setColour (PopupMenu::textColourId, col::red); setColour (PopupMenu::highlightedBackgroundColourId, col::redDim); setColour (PopupMenu::highlightedTextColourId, col::cream); setColour (PopupMenu::headerTextColourId, col::creamDim);
    setColour (ComboBox::textColourId, col::red); setColour (Label::textColourId, col::text);
    setColour (TextEditor::backgroundColourId, col::lcd); setColour (TextEditor::textColourId, col::red); setColour (TextEditor::outlineColourId, col::edge); setColour (TextEditor::focusedOutlineColourId, col::redDim); setColour (TextEditor::highlightColourId, col::redDim); setColour (CaretComponent::caretColourId, col::red);
    setColour (AlertWindow::backgroundColourId, col::panel); setColour (AlertWindow::textColourId, col::text); setColour (AlertWindow::outlineColourId, col::silverDark);
    setColour (ListBox::backgroundColourId, col::lcd); setColour (ScrollBar::thumbColourId, col::redDim); setColour (TooltipWindow::backgroundColourId, col::lcd); setColour (TooltipWindow::textColourId, col::red); setColour (TooltipWindow::outlineColourId, col::edge);
}

void TimeArchLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto type = (Knob) (int) s.getProperties().getWithDefault ("knob", 0); const auto area = Rectangle<int> (x, y, w, h).toFloat(); const float d = jmin (area.getWidth(), area.getHeight()) - 6; if (d < 8) return;
    const auto r = area.withSizeKeepingCentre (d, d); const auto c = r.getCentre(); const float ang = a0 + pos * (a1 - a0), R = d / 2;
    for (int i = 0; i <= 10; ++i) { const float a = a0 + (a1 - a0) * (float) i / 10; g.setColour (i / 10.0f <= pos + 0.001f ? col::silver.withAlpha (0.85f) : col::silverDark.withAlpha (0.45f)); g.drawLine (Line<float> (c.getPointOnCircumference (R + 0.5f, a), c.getPointOnCircumference (R + 3, a)), 1.1f); }
    const auto ring = r.reduced (2);
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.45f), c.x, c.y + R * 0.5f, Colours::transparentBlack, c.x, c.y + R * 1.35f, true)); g.fillEllipse (ring.translated (0, d * 0.05f).expanded (d * 0.03f));
    g.setGradientFill (ColourGradient (Colour (0xfff2f4f6), ring.getX(), ring.getY(), Colour (0xff74787d), ring.getRight(), ring.getBottom(), false)); g.fillEllipse (ring);                 // silver ring on every knob
    const float t = type == Knob::Anthracite ? 0.075f : 0.045f; const auto body = ring.reduced (d * t);
    Colour hi, lo, mark;
    switch (type) { case Knob::Cream: hi = Colour (0xfffbf4e3); lo = Colour (0xffd3c7ab); mark = col::ink; break; case Knob::Anthracite: hi = Colour (0xff62666b); lo = Colour (0xff303337); mark = col::silver; break;
                    case Knob::Red: hi = Colour (0xffea3a36); lo = Colour (0xff8d0c10); mark = col::cream; break; case Knob::Black: default: hi = Colour (0xff3a3a3c); lo = Colour (0xff0b0b0c); mark = col::cream; break; }
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (body.expanded (0.8f));
    g.setGradientFill (ColourGradient (hi, c.x, body.getY(), lo, c.x, body.getBottom(), false)); g.fillEllipse (body);
    const auto cap = body.reduced (d * 0.12f); g.setGradientFill (ColourGradient (lo.interpolatedWith (hi, 0.35f), c.x, cap.getY(), lo.interpolatedWith (hi, 0.75f), c.x, cap.getBottom(), false)); g.fillEllipse (cap);
    Path p; const float pw = jmax (2.0f, d * 0.05f); p.addRoundedRectangle (-pw / 2, -R + d * (t + 0.06f), pw, d * 0.24f, pw / 2); g.setColour (mark); g.fillPath (p, AffineTransform::rotation (ang).translated (c));
    if (s.isMouseOverOrDragging()) { g.setColour (col::glow.withAlpha (0.35f)); g.drawEllipse (ring.reduced (0.5f), 1.5f); }
}

void TimeArchLook::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle st, Slider& s)
{
    const auto r = Rectangle<int> (x, y, w, h).toFloat(); drawLcd (g, r, 3); const auto in = r.reduced (3); const bool on = s.isEnabled();
    g.setColour (on ? col::redDim.withAlpha (0.75f) : col::redFaint);
    const float zero = (float) s.valueToProportionOfLength (jlimit (s.getMinimum(), s.getMaximum(), 0.0)), v = (float) s.valueToProportionOfLength (s.getValue()); ignoreUnused (pos);
    if (st == Slider::LinearBarVertical) { g.fillRect (in.withTop (in.getBottom() - in.getHeight() * v)); g.setColour (col::red); g.fillRect (in.withTop (in.getBottom() - in.getHeight() * v).withHeight (2)); }
    else { g.fillRect (in.withX (in.getX() + in.getWidth() * jmin (zero, v)).withWidth (jmax (1.0f, in.getWidth() * std::abs (v - zero)))); }
    if (st != Slider::LinearBarVertical) { g.setColour (on ? col::red : col::redDim); g.setFont (lcdFont (jmin (13.0f, r.getHeight() * 0.62f))); g.drawFittedText (s.getTextFromValue (s.getValue()), r.toNearestInt(), Justification::centred, 1, 0.7f); }
}

void TimeArchLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (3); const bool on = b.getToggleState() || (down && ! b.getClickingTogglesState()); const float rad = jmin (5.0f, r.getHeight() * 0.25f);
    if (on) for (int i = 3; i > 0; --i) { g.setColour (col::glow.withAlpha (0.16f)); g.fillRoundedRectangle (r.expanded ((float) i), rad + (float) i); }          // yellowish back light
    else { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 1.5f), rad); }
    const Colour top = on ? Colour (0xfffff3c4) : Colour (over ? 0xfffffaec : 0xfff6efdd), bot = on ? Colour (0xffffcf5c) : Colour (0xffd9cfb8);
    g.setGradientFill (ColourGradient (top, 0, r.getY(), bot, 0, r.getBottom(), false)); g.fillRoundedRectangle (r, rad); g.setColour (Colours::white.withAlpha (on ? 0.8f : 0.4f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 0.8f);
    if (! b.isEnabled()) { g.setColour (col::bg.withAlpha (0.5f)); g.fillRoundedRectangle (r, rad); }
}
void TimeArchLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? Colour (0xff3a2400) : col::ink); g.setFont (uiFont (jlimit (8.5f, 12.5f, (float) b.getHeight() * 0.42f))); g.drawFittedText (b.getButtonText().toUpperCase(), b.getLocalBounds().reduced (5, 2), Justification::centred, 2, 0.75f);
}
void TimeArchLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&) { drawLcd (g, Rectangle<int> (w, h).toFloat(), 3); Path p; const float cx = (float) w - 9, cy = (float) h / 2; p.addTriangle (cx - 3.5f, cy - 2, cx + 3.5f, cy - 2, cx, cy + 3); g.setColour (col::redDim.brighter (0.4f)); g.fillPath (p); }
Font TimeArchLook::getComboBoxFont (ComboBox& b) { return lcdFont (jmin (12.5f, (float) b.getHeight() * 0.6f)); }
void TimeArchLook::positionComboBoxText (ComboBox& b, Label& l) { l.setBounds (3, 0, b.getWidth() - 16, b.getHeight()); l.setFont (getComboBoxFont (b)); l.setMinimumHorizontalScale (0.65f); l.setJustificationType (Justification::centred); }
