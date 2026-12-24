#pragma once
#include "PresetManager.h"
#include "TimeArchEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>

/** Thin JUCE adapter: buses, parameters, state and MIDI. All sound is made by ta::TimeArchEngine. */
class TimeArchProcessor : public juce::AudioProcessor
{
public:
    TimeArchProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TimeArch"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    /** Applies a full set of plain values. The wet path fades out first, so the change is click-free. */
    void applyValues (const std::vector<float>& plain);
    std::vector<float> currentValues() const;
    juce::RangedAudioParameter* param (int index) const { return params[(size_t) index]; }
    void setParam (int index, float plain);
    void storeMorph (int slot) { engine.storeMorph (slot, currentValues().data()); }

    ta::TimeArchEngine engine;
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { *this };
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::vector<std::atomic<float>*> values; std::vector<juce::RangedAudioParameter*> params; juce::AudioProcessorParameter* bypass = nullptr; std::atomic<bool> changing { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeArchProcessor)
};
