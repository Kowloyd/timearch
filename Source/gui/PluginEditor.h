#pragma once
#include "Displays.h"

/** Lays out rows of parameter controls; also used for table pages (timeline lanes, sequencer, matrix). */
class ParamPage : public juce::Component
{
public:
    explicit ParamPage (TimeArchProcessor& p) : proc (p) {}
    struct Section { juce::String title; Knob knob; std::vector<int> params; juce::StringArray labels; };
    void addRow (std::vector<Section> s) { rows.push_back (std::move (s)); }
    void build(); void addAbsolute (int param, juce::Rectangle<int>, Knob, ParamControl::Style, bool label, const juce::String& text = {}); void addCaption (const juce::String& t, juce::Rectangle<int> r, juce::Justification j = juce::Justification::centred) { captions.push_back ({ t, r, j }); }
    juce::Component& own (std::unique_ptr<juce::Component> c, juce::Rectangle<int> r) { addAndMakeVisible (*c); c->setBounds (r); extra.push_back (std::move (c)); return *extra.back(); }
    void paint (juce::Graphics&) override;
    static constexpr int W = 1148, H = 336; int topOffset = 0; int maxRowHeight = 112;
private:
    struct Cap { juce::String t; juce::Rectangle<int> r; juce::Justification j; };
    TimeArchProcessor& proc; std::vector<std::vector<Section>> rows; std::vector<std::unique_ptr<ParamControl>> ctl; std::vector<std::unique_ptr<juce::Component>> extra; std::vector<Cap> captions; std::vector<juce::Rectangle<int>> boxes;
};

class TimeArchEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TimeArchEditor (TimeArchProcessor&); ~TimeArchEditor() override;
    void resized() override; void paint (juce::Graphics&) override;
    void showPage (int); void showBrowser (bool); static juce::StringArray pageNames();
    static constexpr int W = 1180, H = 772;
private:
    void timerCallback() override; void rebuild(); juce::TextButton& tab (const juce::String&, juce::Rectangle<int>, bool on, std::function<void()>);
    struct Canvas : juce::Component { void paint (juce::Graphics&) override; } canvas;
    TimeArchProcessor& proc; TimeArchLook look; juce::TooltipWindow tips { this, 700 }; MainDisplay display; PresetBrowser browser; std::unique_ptr<ParamPage> page; int current = 0, sub[16] {};
    juce::OwnedArray<juce::TextButton> tabs; juce::OwnedArray<juce::Component> fixed; juce::TextButton bPrev { "<" }, bNext { ">" }, bSave { "Save" }, bBrowse { "Browse" }, presetName;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeArchEditor)
};
