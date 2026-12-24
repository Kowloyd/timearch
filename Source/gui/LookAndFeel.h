#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace col
{
const juce::Colour bg { 0xff2c2e31 }, panel { 0xff35383c }, edge { 0xff1d1f21 }, silver { 0xffc9ccd0 }, silverDark { 0xff6f7377 }, cream { 0xfff1e8d2 }, creamDim { 0xffb9b09b },
    glow { 0xffffc94a }, lcd { 0xff060506 }, red { 0xffff2d20 }, redDim { 0xff7a1710 }, redFaint { 0xff2c0906 }, knobRed { 0xffc4161a }, text { 0xffe3ddcf }, ink { 0xff2a2520 };
}
enum class Knob { Black, Cream, Anthracite, Red };
juce::Font lcdFont (float h, bool bold = true); juce::Font uiFont (float h, bool bold = true);
void drawLcd (juce::Graphics&, juce::Rectangle<float>, float radius = 4);

class TimeArchLook : public juce::LookAndFeel_V4
{
public:
    TimeArchLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override; void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return lcdFont (14); }
};
