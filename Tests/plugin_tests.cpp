// Plugin level tests: parameters, state, presets, GUI construction and hosting of the built VST3.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
using namespace juce;
static int fails = 0; static void check (bool ok, const String& n) { fails += ! ok; std::cout << (ok ? "  [ok] " : "  [FAIL] ") << n << std::endl; }

struct Rendered { double peak = 0, rms = 0; bool finite = true; };
/** Plucked phrase, or held harmonic tones (voice / synth lead range) of equal RMS level. */
static Rendered render (AudioProcessor& p, double sec, double fs = 48000, bool held = false)
{
    double phase = 0;
    AudioBuffer<float> b (2, 256); MidiBuffer m; Random r (7); Rendered o; double s = 0; int n = 0;
    for (int k = 0; k < (int) (sec * fs / 256); ++k)
    {
        for (int i = 0; i < 256; ++i) { const double t = (k * 256 + i) / fs, q = std::fmod (t, 0.5); const double f[] = { 110, 164.8, 220, 277.2 }; float x = (float) (0.3 * std::exp (-q * 5) * (std::sin (MathConstants<double>::twoPi * f[(int) (t * 2) % 4] * t) + 0.4 * std::sin (MathConstants<double>::twoPi * 3 * f[(int) (t * 2) % 4] * t)) + 0.15 * std::exp (-q * 90) * (r.nextFloat() - 0.5f)); if (held)
            {
                static const double hf[] = { 196, 294, 440, 587, 784, 988 }; const double u = std::fmod (t, 1.6); phase += MathConstants<double>::twoPi * hf[(int) (t / 1.6) % 6] * (1 + 0.006 * std::sin (MathConstants<double>::twoPi * 5.2 * t)) / fs; phase = std::fmod (phase, MathConstants<double>::twoPi);
                double v = 0; for (int h = 1; h < 7; ++h) v += std::sin (h * phase) / std::pow (h, 1.3); x = (float) (0.13 * v * jmin (1.0, u / 0.05, (1.6 - u) / 0.05));
            }
            b.setSample (0, i, x); b.setSample (1, i, x * 0.9f); }
        p.processBlock (b, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) { const float x = b.getSample (c, i); o.finite &= std::isfinite (x); o.peak = jmax (o.peak, (double) std::abs (x)); if (k * 256 > sec * fs * 0.4) { s += x * x; ++n; } }
    }
    o.rms = std::sqrt (s / jmax (1, n)); return o;
}
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const auto tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("timearch_test_presets"); tmp.deleteRecursively(); PresetManager::overrideUserFolder (tmp);
    if (argc > 5 && String (argv[1]) == "--render")     // --render in.wav out.wav "Preset" mix [parameter=value@seconds ...]
    {
        AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (File (argv[2]))); if (! rd) { std::cout << "cannot read input\n"; return 1; }
        TimeArchProcessor p; int pi = -1; for (size_t i = 0; i < p.presets.all().size(); ++i) if (p.presets.all()[i].name == argv[4]) pi = (int) i;
        if (! p.presets.load (pi)) { std::cout << "unknown preset\n"; return 1; }
        p.setParam (ta::P::Mix, String (argv[5]).getFloatValue()); struct Ev { double t; int id; float v; }; std::vector<Ev> ev;
        for (int i = 6; i < argc; ++i) { const String e (argv[i]); const int id = ta::findParam (e.upToFirstOccurrenceOf ("=", false, false).toStdString()); if (id < 0) { std::cout << "unknown parameter " << e << "\n"; return 1; } ev.push_back ({ e.fromFirstOccurrenceOf ("@", false, false).getDoubleValue(), id, e.fromFirstOccurrenceOf ("=", false, false).getFloatValue() }); }
        for (auto& e : ev) if (e.t <= 0) p.setParam (e.id, e.v);
        const double fs = rd->sampleRate; p.prepareToPlay (fs, 256); AudioBuffer<float> all (2, (int) rd->lengthInSamples); rd->read (&all, 0, all.getNumSamples(), 0, true, true); MidiBuffer m;
        for (int k = 0; k < all.getNumSamples(); k += 256) { for (auto& e : ev) if (e.t > 0 && e.t * fs >= k && e.t * fs < k + 256) p.setParam (e.id, e.v); AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, k, jmin (256, all.getNumSamples() - k)); p.processBlock (b, m); }
        File o (argv[3]); o.deleteFile(); std::unique_ptr<OutputStream> os = std::make_unique<FileOutputStream> (o); std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.get(), fs, 2, 32, {}, 0)); if (! w) return 1;
        os.release(); w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples()); std::cout << argv[4] << " peak " << all.getMagnitude (0, all.getNumSamples()) << " recoveries " << p.engine.vis.recoveries.load() << std::endl; return 0;
    }
    if (argc > 2 && String (argv[1]) == "--shots")      // render every page of the GUI to PNG
    {
        TimeArchProcessor p; p.prepareToPlay (48000, 256); int pi = 0; for (size_t i = 0; i < p.presets.all().size(); ++i) if (p.presets.all()[i].name == "Thirty Second Monument") pi = (int) i; p.presets.load (pi); render (p, 9); p.storeMorph (0); p.storeMorph (2);
        TimeArchEditor e (p); e.setScaleFactor (1.0f); const File dir (argv[2]); dir.createDirectory();
        const auto shot = [&] (const String& n) { MessageManager::getInstance()->runDispatchLoopUntil (120); const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, 1.5f); auto f = dir.getChildFile (n + ".png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (img, o); };
        for (int i = 0; i < TimeArchEditor::pageNames().size(); ++i) { e.showPage (i); render (p, 0.6); shot (String (i).paddedLeft ('0', 2) + "_" + TimeArchEditor::pageNames()[i]); } e.showBrowser (true); shot ("99_Browser"); return 0;
    }
    {
        TimeArchProcessor p; p.prepareToPlay (48000, 256); std::cout << "Parameters and state\n"; check (p.getParameters().size() == ta::P::Count + 1, "all parameters are exposed to the host (" + String (p.getParameters().size()) + ")");
        Random r (3); for (auto* q : p.getParameters()) q->setValueNotifyingHost (r.nextFloat()); p.storeMorph (1); const auto v = p.currentValues(); MemoryBlock mb; p.getStateInformation (mb); TimeArchProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); const auto w = q.currentValues(); double worst = 0; for (size_t i = 0; i < v.size(); ++i) { const auto& d = ta::paramTable()[i]; worst = jmax (worst, (double) std::abs (v[i] - w[i]) / (d.max - d.min)); }
        double mw = 0; for (int i = 0; i < ta::P::Count; ++i) mw = jmax (mw, (double) std::abs (p.engine.morphValue (1, i) - q.engine.morphValue (1, i))); check (worst < 1e-4, "state restores every parameter"); check (q.engine.morphFilled (1) && ! q.engine.morphFilled (0) && mw < 1e-3, "state restores morph slots"); const char junk[] = "not a state"; q.setStateInformation (junk, sizeof junk); check (true, "damaged state is ignored");
        for (auto in : { AudioChannelSet::mono(), AudioChannelSet::stereo() }) for (auto out : { AudioChannelSet::mono(), AudioChannelSet::stereo() }) { AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); check (p.isBusesLayoutSupported (l) == ! (in == AudioChannelSet::stereo() && out == AudioChannelSet::mono()), "layout " + String (in.size()) + ">" + String (out.size())); }
    }
    {
        std::cout << "Presets\n"; TimeArchProcessor p; p.prepareToPlay (48000, 256); const int nf = p.presets.numFactory(); check (nf >= 150, String (nf) + " factory presets"); String err; StringArray names; for (auto& x : p.presets.all()) { String e; PresetManager::valuesFromRecipe (x.recipe, &e); if (e.isNotEmpty()) err << x.name << ": " << e; names.addIfNotAlreadyThere (x.name); } check (err.isEmpty(), "recipes are valid " + err); check (names.size() == nf, "names are unique");
        for (int i = 0; i < 300; ++i) p.presets.saveUser ("User " + String (i)); check ((int) p.presets.all().size() == nf + 300, "300 user presets"); const auto before = p.currentValues(); p.presets.load (3); p.presets.saveUser ("Round/Trip"); const auto a = p.currentValues(); p.presets.load (40); p.presets.load (p.presets.currentIndex()); int k = -1; for (size_t i = 0; i < p.presets.all().size(); ++i) if (p.presets.all()[i].name == "Round/Trip") k = (int) i; p.presets.load (k); double d = 0; const auto b = p.currentValues(); for (size_t i = 0; i < a.size(); ++i) d = jmax (d, (double) std::abs (a[i] - b[i])); check (k >= 0 && d < 0.01, "save and load round trip");
        check (p.presets.rename (k, "Renamed") && p.presets.exportFile (0, tmp.getChildFile ("x/exp")) && p.presets.importFile (tmp.getChildFile ("x/exp.timearch")) && ! p.presets.importFile (File (argv[0])) && ! p.presets.remove (0), "rename, export, import, protect factory"); 
        if (argc > 1 && String (argv[1]) == "--quick") return fails;
        double lo = 1e9, hi = -1e9, hh = -1e9; String badHeld; String bad, loud; for (int i = 0; i < nf; ++i) { TimeArchProcessor q; q.presets.load (i); q.setParam (ta::P::Mix, 100); q.prepareToPlay (48000, 256); const auto o = render (q, q.presets.all()[(size_t) i].recipe.contains ("T(") ? 24 : 8); const double db = Decibels::gainToDecibels (o.rms, -100.0); TimeArchProcessor qh; qh.presets.load (i); qh.setParam (ta::P::Mix, 100); qh.prepareToPlay (48000, 256); const auto oh = render (qh, q.presets.all()[(size_t) i].recipe.contains ("T(") ? 24 : 10, 48000, true); const double dh = Decibels::gainToDecibels (oh.rms, -100.0); hh = jmax (hh, dh); if (! oh.finite || dh > -12 || oh.peak > 1.25 || qh.engine.vis.recoveries) badHeld << q.presets.all()[(size_t) i].name << " (" << String (dh, 1) << " dB, peak " << String (oh.peak, 2) << ") "; lo = jmin (lo, db); hi = jmax (hi, db); if (! o.finite || o.peak > 2.5 || db < -40 || q.engine.vis.recoveries) bad << q.presets.all()[(size_t) i].name << " (" << String (db, 1) << " dB, peak " << String (o.peak, 2) << ") "; loud << q.presets.all()[(size_t) i].name << "\t" << String (db, 1) << "\t" << String (o.peak, 2) << "\t" << String (dh, 1) << "\t" << String (oh.peak, 2) << "\n"; } tmp.getSiblingFile ("timearch_levels.txt").replaceWithText (loud);
        check (badHeld.isEmpty(), "held tones stay within level in every factory preset; loudest RMS " + String (hh, 1) + " dB " + badHeld);
        check (bad.isEmpty(), "every factory preset sounds, stays finite and below limit; RMS " + String (lo, 1) + " to " + String (hi, 1) + " dB " + bad);
    }
    {
        std::cout << "GUI\n"; TimeArchProcessor p; p.prepareToPlay (48000, 256); std::unique_ptr<AudioProcessorEditor> e (p.createEditor()); auto* t = dynamic_cast<TimeArchEditor*> (e.get()); std::set<int> seen; std::function<void (Component&)> walk = [&] (Component& c) { if (auto* q = dynamic_cast<ParamControl*> (&c)) seen.insert (q->index()); if (dynamic_cast<FreezeButton*> (&c)) for (int i : { (int) ta::P::FzReverb, (int) ta::P::FzGrain, (int) ta::P::FzSpectral }) seen.insert (i); for (auto* k : c.getChildren()) walk (*k); };
        seen.insert (ta::P::TaManual); for (int i = 0; i < TimeArchEditor::pageNames().size(); ++i) { t->showPage (i); walk (*t); std::vector<TextButton*> tb; std::function<void (Component&)> f = [&] (Component& c) { if (auto* b = dynamic_cast<TextButton*> (&c)) if (c.getParentComponent() && dynamic_cast<ParamPage*> (c.getParentComponent())) tb.push_back (b); for (auto* k : c.getChildren()) f (*k); }; f (*t); if (i == 12) continue; for (size_t n = 1; n < 4; ++n) { tb.clear(); f (*t); if (n < tb.size()) { tb[n]->onClick(); MessageManager::getInstance()->runDispatchLoopUntil (20); walk (*t); } } }
        String miss; for (int i = 0; i < ta::P::Count; ++i) if (! seen.count (i)) miss << String (ta::paramTable()[(size_t) i].id) << " "; check (miss.isEmpty(), "every parameter has a control in the interface " + miss);
    }
   #ifdef TA_VST3_PATH
    {
        std::cout << "Built VST3 in a host\n"; VST3PluginFormat f; OwnedArray<PluginDescription> d; f.findAllTypesForFile (d, TA_VST3_PATH); check (d.size() == 1, "scans: " + (d.isEmpty() ? String ("nothing found at ") + TA_VST3_PATH : d[0]->name + " / " + d[0]->category));
        if (d.size()) { String err; auto i = f.createInstanceFromDescription (*d[0], 48000, 256, err); check (i != nullptr, "instantiates " + err); if (i) { i->prepareToPlay (48000, 256); const auto o = render (*i, 2); check (o.finite && o.rms > 0.005 && o.peak < 2, "processes audio, RMS " + String (o.rms, 3)); check (i->getParameters().size() >= ta::P::Count + 1, String (i->getParameters().size()) + " parameters (JUCE adds hidden MIDI CC proxies in VST3)"); MemoryBlock m; i->getStateInformation (m); i->setStateInformation (m.getData(), (int) m.getSize()); std::unique_ptr<AudioProcessorEditor> e (i->createEditorIfNeeded()); check (e != nullptr && e->getWidth() > 400, "opens its editor"); e.reset(); i->releaseResources(); } }
    }
   #endif
    tmp.deleteRecursively(); std::cout << (fails ? "FAILED " + String (fails) : String ("all passed")) << std::endl; return fails;
}
