#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class TimeArchProcessor;

struct Preset { juce::String name, category; bool factory = false; juce::String recipe; juce::File file; };

/** Factory presets are compact recipes compiled into the binary; user presets are XML files. Message thread only. */
class PresetManager
{
public:
    explicit PresetManager (TimeArchProcessor&);
    const std::vector<Preset>& all() const { return list; }
    juce::StringArray categories() const;
    int  numFactory() const;
    void refresh();
    bool load (int index); void step (int delta);
    bool saveUser (const juce::String& name, const juce::String& category = "User");
    bool rename (int index, const juce::String& newName); bool remove (int index);
    bool importFile (const juce::File&); bool exportFile (int index, const juce::File&);
    juce::String currentName() const { return current; } void setCurrentName (const juce::String& n) { current = n; }
    int currentIndex() const;
    static juce::File userFolder(); static void overrideUserFolder (const juce::File& f);
    static std::vector<float> valuesFromRecipe (const juce::String& recipe, juce::String* error = nullptr);
private:
    std::vector<float> valuesOf (const Preset&) const; static bool write (const juce::File&, const juce::String&, const juce::String&, const std::vector<float>&);
    TimeArchProcessor& proc; std::vector<Preset> list; juce::String current { "Init" };
};
/** "Category|Name|recipe" lines, null terminated. */
extern const char* const kFactoryPresets[];
