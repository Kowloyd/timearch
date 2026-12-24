#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout TimeArchProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    std::unique_ptr<AudioProcessorParameterGroup> group; String groupId;
    for (const auto& d : ta::paramTable())
    {
        const String id (d.id), g = id.upToLastOccurrenceOf ("_", false, false);
        if (g != groupId) { if (group) layout.add (std::move (group)); groupId = g; group = std::make_unique<AudioProcessorParameterGroup> ("g_" + g, String (d.name).upToFirstOccurrenceOf (" ", false, false) + " " + g.toUpperCase(), "|"); }
        const ParameterID pid { id, 1 };
        if (d.type == ta::PType::Bool) group->addChild (std::make_unique<AudioParameterBool> (pid, String (d.name), d.def > 0.5f));
        else if (d.type == ta::PType::Choice) { StringArray a; for (auto& c : d.choices) a.add (String (c)); group->addChild (std::make_unique<AudioParameterChoice> (pid, String (d.name), a, (int) d.def)); }
        else
        {
            const auto* p = &d; const NormalisableRange<float> r (d.min, d.max, [p] (float, float, float n) { return p->toPlain (n); }, [p] (float, float, float v) { return p->toNorm (v); });
            const float span = d.max - d.min; const int dec = span > 200 ? 0 : span > 20 ? 1 : 2;
            group->addChild (std::make_unique<AudioParameterFloat> (pid, String (d.name), r, d.def, AudioParameterFloatAttributes().withLabel (String (d.unit))
                .withStringFromValueFunction ([dec] (float v, int) { return dec == 0 ? String (roundToInt (v)) : String (v, dec); }).withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
        }
    }
    layout.add (std::move (group)); return layout;
}

TimeArchProcessor::TimeArchProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TimeArch", createLayout())
{
    for (auto& d : ta::paramTable()) { values.push_back (apvts.getRawParameterValue (String (d.id))); params.push_back (apvts.getParameter (String (d.id))); jassert (values.back() && params.back()); }
    bypass = apvts.getParameter ("bypass");
}

bool TimeArchProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo()) && (out == in || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo()));
}
void TimeArchProcessor::prepareToPlay (double fs, int)
{
    for (size_t i = 0; i < values.size(); ++i) engine.setPlain ((int) i, values[i]->load());
    engine.prepare (fs);
}

void TimeArchProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer& midi)
{
    const ScopedNoDenormals nd; const int n = b.getNumSamples(), in = getTotalNumInputChannels(), out = getTotalNumOutputChannels(); if (n == 0 || out == 0) return;
    for (int c = in; c < out; ++c) { if (in == 1 && c == 1) b.copyFrom (1, 0, b, 0, 0, n); else b.clear (c, 0, n); }

    // Read the flag before the values: when it is clear, the set of values is complete.
    const bool busy = changing.load (std::memory_order_acquire);
    if (busy) engine.beginStateChange();
    for (size_t i = 0; i < values.size(); ++i) engine.setPlain ((int) i, values[i]->load (std::memory_order_relaxed));
    if (! busy) engine.endStateChange();
    engine.setBypassed (bypass->getValue() > 0.5f);

    ta::Transport t;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
    { t.playing = pos->getIsPlaying(); t.bpm = pos->getBpm().orFallback (120.0); const auto s = pos->getTimeInSeconds(); const auto q = pos->getPpqPosition(); t.valid = s.hasValue() && q.hasValue(); t.seconds = s.orFallback (0); t.ppq = q.orFallback (0); }
    engine.setTransport (t);
    for (const auto m : midi) { const auto& d = m.getMessage(); if (d.isNoteOn()) engine.noteOn (d.getNoteNumber()); else if (d.isNoteOff()) engine.noteOff (d.getNoteNumber()); else if (d.isController()) engine.controlChange (d.getControllerNumber(), d.getControllerValue()); }

    float* ch[2] = { b.getWritePointer (0), out > 1 ? b.getWritePointer (1) : nullptr }; engine.process (ch, jmin (2, out), n);
}

void TimeArchProcessor::setParam (int i, float plain) { auto* p = param (i); p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (plain)); p->endChangeGesture(); }
std::vector<float> TimeArchProcessor::currentValues() const { std::vector<float> v; v.reserve (values.size()); for (auto* p : values) v.push_back (p->load()); return v; }
void TimeArchProcessor::applyValues (const std::vector<float>& v)
{
    changing.store (true, std::memory_order_release);
    for (size_t i = 0; i < params.size() && i < v.size(); ++i) { const float n = params[i]->convertTo0to1 (v[i]); if (! approximatelyEqual (n, params[i]->getValue())) params[i]->setValueNotifyingHost (n); }
    changing.store (false, std::memory_order_release);
}

void TimeArchProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState(); state.setProperty ("version", 1, nullptr); state.setProperty ("preset", presets.currentName(), nullptr);
    for (int c = state.getNumChildren(); --c >= 0;) if (state.getChild (c).hasType ("Morph")) state.removeChild (c, nullptr);
    for (int s = 0; s < ta::kMorphSlots; ++s) if (engine.morphFilled (s))
    { StringArray a; for (int i = 0; i < ta::P::Count; ++i) a.add (String (ta::paramTable()[(size_t) i].id) + "=" + String (engine.morphValue (s, i), 6)); ValueTree m ("Morph"); m.setProperty ("slot", s, nullptr); m.setProperty ("v", a.joinIntoString (" "), nullptr); state.appendChild (m, nullptr); }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void TimeArchProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size); if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = ValueTree::fromXml (*xml); for (int s = 0; s < ta::kMorphSlots; ++s) engine.clearMorph (s);
    for (int c = state.getNumChildren(); --c >= 0;) if (const auto m = state.getChild (c); m.hasType ("Morph"))
    {
        std::vector<float> v; for (auto& d : ta::paramTable()) v.push_back (d.def);
        for (auto& t : StringArray::fromTokens (m["v"].toString(), " ", "")) { const int i = ta::findParam (t.upToFirstOccurrenceOf ("=", false, false).toStdString()); if (i >= 0) v[(size_t) i] = ta::paramTable()[(size_t) i].toPlain (t.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
        engine.storeMorph (jlimit (0, ta::kMorphSlots - 1, (int) m["slot"]), v.data()); state.removeChild (c, nullptr);
    }
    changing.store (true, std::memory_order_release); apvts.replaceState (state); changing.store (false, std::memory_order_release);
    presets.setCurrentName (state["preset"].toString());
}
AudioProcessorEditor* TimeArchProcessor::createEditor() { return new TimeArchEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TimeArchProcessor(); }
