#include "PresetManager.h"
#include "PluginProcessor.h"

using namespace juce;
static File gFolder;
File PresetManager::userFolder()
{
    if (gFolder != File()) return gFolder;
   #if JUCE_MAC
    return File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Library/Audio/Presets/TimeArch Audio/TimeArch");
   #else
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("TimeArch Audio/TimeArch/Presets");
   #endif
}
void PresetManager::overrideUserFolder (const File& f) { gFolder = f; }
PresetManager::PresetManager (TimeArchProcessor& p) : proc (p) { refresh(); }

void PresetManager::refresh()
{
    list.clear();
    for (auto* const* l = kFactoryPresets; *l != nullptr; ++l) { const auto t = StringArray::fromTokens (String (*l), "|", ""); jassert (t.size() == 3); list.push_back ({ t[1], t[0], true, t[2], {} }); }
    auto files = userFolder().findChildFiles (File::findFiles, false, "*.timearch"); files.sort();
    for (auto& f : files) if (auto x = parseXML (f)) if (x->hasTagName ("TimeArchPreset")) list.push_back ({ x->getStringAttribute ("name", f.getFileNameWithoutExtension()), x->getStringAttribute ("category", "User"), false, {}, f });
}
StringArray PresetManager::categories() const { StringArray a; for (auto& p : list) a.addIfNotAlreadyThere (p.category); return a; }
int PresetManager::numFactory() const { return (int) std::count_if (list.begin(), list.end(), [] (auto& p) { return p.factory; }); }
int PresetManager::currentIndex() const { for (size_t i = 0; i < list.size(); ++i) if (list[i].name == current) return (int) i; return -1; }

std::vector<float> PresetManager::valuesFromRecipe (const String& r, String* err)
{
    const auto& t = ta::paramTable(); std::vector<float> v; for (auto& d : t) v.push_back (d.def);
    const auto put = [&] (const String& id, const String& val) {
        const int i = ta::findParam (id.toStdString()); if (i < 0) { if (err) *err << "unknown " << id << "; "; return; }
        const auto& d = t[(size_t) i]; float x = val.getFloatValue();
        if (d.type == ta::PType::Choice) { if (! val.containsOnly ("0123456789")) x = -1; for (size_t c = 0; c < d.choices.size(); ++c) if (String (d.choices[c]).removeCharacters (" ").equalsIgnoreCase (val)) x = (float) c; }
        if (x < d.min - 1e-4f || x > d.max + 1e-4f) { if (err) *err << id << "=" << val << " out of range; "; }
        v[(size_t) i] = jlimit (d.min, d.max, x); };
    // Positional groups keep the recipes short and readable.
    static const std::map<String, StringArray> groups {
        { "A", { "an_algo","an_decay","an_size","an_density","an_diffusion","an_damping","an_char","an_sat","an_predelay","an_earlylate","an_width" } },
        { "D", { "dg_char","dg_decay","dg_size","dg_density","dg_diffusion","dg_damping","dg_mod","dg_predelay","dg_earlylate","dg_width","dg_depth" } },
        { "X", { "ex_decay","ex_size","ex_density","ex_damping","ex_mod","ex_fdn" } },
        { "G", { "gr_size","gr_density","gr_scatter","gr_position","gr_pitch","gr_mix","gr_feedback" } },
        { "S", { "sp_fft","sp_blur","sp_decay","sp_shift","sp_mix" } },
        { "M", { "mac_mass","mac_density","mac_body","mac_depth","mac_bloom","mac_width" } } };
    put ("an_on", "0");
    for (auto& tok : StringArray::fromTokens (r, " ", ""))
    {
        if (tok.isEmpty()) continue;
        if (tok.containsChar ('='))  { put (tok.upToFirstOccurrenceOf ("=", false, false), tok.fromFirstOccurrenceOf ("=", false, false)); continue; }
        const auto args = StringArray::fromTokens (tok.fromFirstOccurrenceOf ("(", false, false).upToLastOccurrenceOf (")", false, false), ",", ""); const auto key = tok.upToFirstOccurrenceOf ("(", false, false);
        if (key == "T")   // timeline: bloom end, density end, granular start, end, spectral start, end
        {
            put ("ta_on", "1");
            for (String e : { "an", "dg", "ex" }) { put ("tl_" + e + "_bloom_end", args[0]); put ("tl_" + e + "_density_start", "0"); put ("tl_" + e + "_density_end", args[1]); put ("tl_" + e + "_body_start", "0"); put ("tl_" + e + "_body_end", args[1]); }
            put ("tl_ex_granular_start", args[2]); put ("tl_ex_granular_end", args[3]); put ("tl_ex_spectral_start", args[4]); put ("tl_ex_spectral_end", args[5]); continue;
        }
        const auto g = groups.find (key); if (g == groups.end() || g->second.size() != args.size()) { if (err) *err << "bad group " << tok << "; "; continue; }
        if (key == "A") put ("an_on", "1"); if (key == "D") put ("dg_on", "1"); if (key == "X") { put ("ex_on", "1"); put ("gr_mix", "0"); put ("sp_mix", "0"); }
        for (int i = 0; i < args.size(); ++i) put (g->second[i], args[i]);
    }
    return v;
}

std::vector<float> PresetManager::valuesOf (const Preset& p) const
{
    if (p.factory) return valuesFromRecipe (p.recipe);
    std::vector<float> v; for (auto& d : ta::paramTable()) v.push_back (d.def);
    if (auto x = parseXML (p.file)) for (auto* e : x->getChildWithTagNameIterator ("P")) { const int i = ta::findParam (e->getStringAttribute ("id").toStdString()); if (i >= 0) { const auto& d = ta::paramTable()[(size_t) i]; const float f = (float) e->getDoubleAttribute ("v", d.def); v[(size_t) i] = std::isfinite (f) ? jlimit (d.min, d.max, f) : d.def; } }
    return v;
}
bool PresetManager::load (int i)
{
    if (! isPositiveAndBelow (i, (int) list.size())) return false;
    auto v = valuesOf (list[(size_t) i]); const auto now = proc.currentValues();
    for (int k : { (int) ta::P::InGain, (int) ta::P::OutGain, (int) ta::P::MidiCC }) v[(size_t) k] = now[(size_t) k];      // session gain staging and MIDI set-up are not part of a sound
    current = list[(size_t) i].name; proc.applyValues (v); return true;
}
void PresetManager::step (int d) { const int n = (int) list.size(); if (n == 0) return; const int c = currentIndex(); load (c < 0 ? 0 : (c + d + n) % n); }

bool PresetManager::write (const File& f, const String& name, const String& cat, const std::vector<float>& v)
{
    XmlElement x ("TimeArchPreset"); x.setAttribute ("name", name); x.setAttribute ("category", cat); x.setAttribute ("version", 1);
    for (size_t i = 0; i < v.size(); ++i) { auto* e = x.createNewChildElement ("P"); e->setAttribute ("id", String (ta::paramTable()[i].id)); e->setAttribute ("v", String (v[i], 6)); }
    f.getParentDirectory().createDirectory(); return x.writeTo (f);
}
bool PresetManager::saveUser (const String& name, const String& cat)
{
    const auto n = name.trim(), safe = File::createLegalFileName (n); if (safe.isEmpty()) return false;
    if (! write (userFolder().getChildFile (safe + ".timearch"), n, cat, proc.currentValues())) return false;
    current = n; refresh(); return true;
}
bool PresetManager::rename (int i, const String& nn)
{
    if (! isPositiveAndBelow (i, (int) list.size()) || list[(size_t) i].factory || nn.trim().isEmpty()) return false;
    const auto p = list[(size_t) i]; const auto t = userFolder().getChildFile (File::createLegalFileName (nn.trim()) + ".timearch"); if (t.exists() && t != p.file) return false;
    if (! write (t, nn.trim(), p.category, valuesOf (p))) return false;
    if (t != p.file) p.file.deleteFile();
    if (current == p.name) current = nn.trim();
    refresh(); return true;
}
bool PresetManager::remove (int i) { if (! isPositiveAndBelow (i, (int) list.size()) || list[(size_t) i].factory) return false; const bool ok = list[(size_t) i].file.deleteFile(); refresh(); return ok; }
bool PresetManager::importFile (const File& f)
{
    const auto x = parseXML (f); if (! x || ! x->hasTagName ("TimeArchPreset")) return false;
    userFolder().createDirectory(); const bool ok = f.copyFileTo (userFolder().getNonexistentChildFile (f.getFileNameWithoutExtension(), ".timearch")); refresh(); return ok;
}
bool PresetManager::exportFile (int i, const File& f) { return isPositiveAndBelow (i, (int) list.size()) && write (f.withFileExtension ("timearch"), list[(size_t) i].name, list[(size_t) i].category, valuesOf (list[(size_t) i])); }
