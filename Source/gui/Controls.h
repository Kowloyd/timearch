#pragma once
#include "LookAndFeel.h"
#include "PluginProcessor.h"

/** One parameter, bound to the host: knob with LCD read-out, LCD number box, cream button or LCD menu, chosen from the parameter type.
    Right-click a continuous control to assign a modulation source. */
class ParamControl : public juce::Component
{
public:
    enum Style { Auto, Box, Bar };
    ParamControl (TimeArchProcessor&, int index, Knob = Knob::Black, Style = Auto, bool showLabel = true, const juce::String& label = {});
    void resized() override; void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    static float units (int index) { const auto& d = ta::paramTable()[(size_t) index]; return d.type == ta::PType::Choice ? 1.35f : 1.0f; }
    int index() const { return idx; }
private:
    void modMenu();
    TimeArchProcessor& proc; int idx; Style style; bool showLabel; juce::String name;
    std::unique_ptr<juce::Slider> slider; std::unique_ptr<juce::TextButton> button; std::unique_ptr<juce::ComboBox> combo; juce::Rectangle<int> valueBox;
    std::unique_ptr<juce::SliderParameterAttachment> sa; std::unique_ptr<juce::ButtonParameterAttachment> ba; std::unique_ptr<juce::ComboBoxParameterAttachment> ca;
};

/** Freeze gesture button: toggles in Latching/Capture mode, holds in Momentary mode. */
class FreezeButton : public juce::TextButton
{
public:
    FreezeButton (TimeArchProcessor& p, int index, const juce::String& t) : juce::TextButton (t), proc (p), idx (index), att (*p.param (index), [this] (float v) { setToggleState (v > 0.5f, juce::dontSendNotification); }) { att.sendInitialUpdate(); }
    void mouseDown (const juce::MouseEvent& e) override { juce::TextButton::mouseDown (e); const bool on = proc.param (idx)->getValue() > 0.5f; proc.setParam (idx, momentary() ? 1.0f : on ? 0.0f : 1.0f); }
    void mouseUp (const juce::MouseEvent& e) override { juce::TextButton::mouseUp (e); if (momentary()) proc.setParam (idx, 0.0f); }
private:
    bool momentary() const { return (int) proc.param (ta::P::FzMode)->convertFrom0to1 (proc.param (ta::P::FzMode)->getValue()) == 1; }
    TimeArchProcessor& proc; int idx; juce::ParameterAttachment att;
};
