#pragma once
#include "Controls.h"

/** Main LCD. Content follows the active page; the timeline draws with the same functions as the DSP and its lanes can be dragged. */
class MainDisplay : public juce::Component, private juce::Timer
{
public:
    enum View { Timeline, Modulation, Routing, Meters };
    explicit MainDisplay (TimeArchProcessor&);
    void setView (View v) { view = v; repaint(); } void setEngine (int e) { engine = e; repaint(); } int getEngine() const { return engine; }
    std::function<void (int)> onEngine;
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
private:
    void timerCallback() override; void paintTimeline (juce::Graphics&); void paintModulation (juce::Graphics&); void paintRouting (juce::Graphics&); void paintSide (juce::Graphics&, juce::Rectangle<int>);
    juce::Rectangle<int> plot() const; float value (int i) const { const auto* p = proc.param (i); return p->convertFrom0to1 (p->getValue()); }
    float xOf (double t) const; double tOf (float x) const; int laneAt (int y) const; void hit (juce::Point<int>, int& lane, int& par) const;
    TimeArchProcessor& proc; View view = Timeline; int engine = 0; double span = 40; int dragLane = -1, dragPar = -1; std::array<std::array<float, 200>, ta::kNumSources> hist {}; int histPos = 0;
};

/** Preset browser shown inside the main LCD area. */
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (TimeArchProcessor&);
    void refresh(); void resized() override; void paint (juce::Graphics&) override; std::function<void()> onLoaded;
    void askSave();
private:
    int getNumRows() override { return (int) shown.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked (int, const juce::MouseEvent&) override; void returnKeyPressed (int row) override;
    int selected() const { const int r = list.getSelectedRow(); return juce::isPositiveAndBelow (r, (int) shown.size()) ? shown[(size_t) r] : -1; }
    void ask (const juce::String& title, const juce::String& initial, std::function<void (juce::String)>); void message (const juce::String&);
    TimeArchProcessor& proc; std::vector<int> shown; juce::ListBox list; juce::TextEditor search; juce::ComboBox cat; juce::TextButton bSaveAs { "Save as" }, bRename { "Rename" }, bDelete { "Delete" }, bImport { "Import" }, bExport { "Export" };
    std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> dialog;
};
