#include "Controls.h"
using namespace juce;

ParamControl::ParamControl (TimeArchProcessor& p, int i, Knob k, Style st, bool lab, const String& label) : proc (p), idx (i), style (st), showLabel (lab)
{
    const auto& d = ta::paramTable()[(size_t) i]; name = label.isNotEmpty() ? label : String (d.name);
    if (d.type == ta::PType::Bool)
    { button = std::make_unique<TextButton> (name); button->setClickingTogglesState (true); addAndMakeVisible (*button); ba = std::make_unique<ButtonParameterAttachment> (*p.param (i), *button); }
    else if (d.type == ta::PType::Choice)
    { combo = std::make_unique<ComboBox>(); for (size_t c = 0; c < d.choices.size(); ++c) combo->addItem (String (d.choices[c]).toUpperCase(), (int) c + 1); addAndMakeVisible (*combo); ca = std::make_unique<ComboBoxParameterAttachment> (*p.param (i), *combo); }
    else
    {
        slider = std::make_unique<Slider> (st == Box ? Slider::LinearBar : st == Bar ? Slider::LinearBarVertical : Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox); slider->getProperties().set ("knob", (int) k);
        slider->setRotaryParameters (degreesToRadians (-140.0f), degreesToRadians (140.0f), true); addAndMakeVisible (*slider); sa = std::make_unique<SliderParameterAttachment> (*p.param (i), *slider);
        const auto unit = String (d.unit); slider->textFromValueFunction = [this, unit, pp = &p] (double v) { return pp->param (idx)->getText (pp->param (idx)->convertTo0to1 ((float) v), 0) + (unit.isEmpty() ? "" : unit == "%" || unit == "x" || unit == ":1" ? unit : " " + unit); };
        slider->setDoubleClickReturnValue (true, d.def); slider->onValueChange = [this] { repaint (valueBox); }; slider->addMouseListener (this, false); slider->setScrollWheelEnabled (false); slider->setPopupMenuEnabled (false);
    }
}
void ParamControl::resized()
{
    auto r = getLocalBounds(); const bool knob = slider && style == Auto;
    if (button) { button->setBounds (showLabel && r.getHeight() > 40 ? r.withSizeKeepingCentre (r.getWidth(), jmin (34, r.getHeight())) : r); return; }
    if (showLabel) r.removeFromTop (13);
    if (combo) { combo->setBounds (r.getHeight() > 34 ? r.withSizeKeepingCentre (r.getWidth() - 4, 24) : r.reduced (1)); return; }
    if (knob) { valueBox = r.removeFromBottom (16).reduced (jmax (1, (r.getWidth() - 74) / 2), 0); r.removeFromBottom (1); slider->setBounds (r); } else slider->setBounds (r.reduced (1));
}
void ParamControl::paint (Graphics& g)
{
    if (button) return;
    if (showLabel) { g.setColour (isEnabled() ? col::text : col::text.withAlpha (0.4f)); g.setFont (uiFont (10.5f)); g.drawFittedText (name.toUpperCase(), 0, 0, getWidth(), 13, Justification::centred, 1, 0.6f); }
    if (slider && style == Auto) { drawLcd (g, valueBox.toFloat(), 2.5f); g.setColour (col::red); g.setFont (lcdFont (11.5f)); g.drawFittedText (slider->getTextFromValue (slider->getValue()), valueBox, Justification::centred, 1, 0.6f); }
}
void ParamControl::mouseDown (const MouseEvent& e) { if (slider && e.mods.isPopupMenu()) modMenu(); }
void ParamControl::modMenu()
{
    int dest = 0; for (int d = 1; d < ta::kNumDests && ! dest; ++d) for (int t : ta::ModMatrix::targets (d)) if (t == idx) { dest = d; break; }
    PopupMenu m; m.addSectionHeader (name.toUpperCase());
    if (dest == 0) m.addItem (999, "NOT A MODULATION TARGET", false);
    else for (int s = 0; s < ta::kNumSources; ++s) m.addItem (s + 1, "MODULATE WITH " + String (ta::paramTable()[(size_t) ta::P::route (0, ta::Mx::Source)].choices[(size_t) s]).toUpperCase());
    m.addSeparator(); m.addItem (500, "RESET TO DEFAULT");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (slider.get()), [safe = Component::SafePointer<ParamControl> (this), dest] (int r) {
        if (! safe || r == 0) return;
        auto& p = safe->proc; if (r == 500) { p.setParam (safe->idx, ta::paramTable()[(size_t) safe->idx].def); return; }
        if (r > ta::kNumSources) return;
        for (int i = 0; i < ta::kNumRoutes; ++i) if (p.param (ta::P::route (i, ta::Mx::On))->getValue() < 0.5f)
        { p.setParam (ta::P::route (i, ta::Mx::Source), (float) (r - 1)); p.setParam (ta::P::route (i, ta::Mx::Dest), (float) dest); p.setParam (ta::P::route (i, ta::Mx::On), 1); return; } });
}
