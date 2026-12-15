#include "PresetManager.h"
#include "FactoryPresets.h"
#include "ParamDefs.h"

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s) : apvts(s) { refresh(); }

juce::File PresetManager::userDirectory()
{
    auto d = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("PRAG").getChildFile("Presets");
    if (! d.exists()) d.createDirectory();
    return d;
}

void PresetManager::refresh()
{
    const auto keepName = list.empty() ? juce::String() : currentName();
    list.clear();
    const auto& f = prag::factoryPresets();
    static const char* order[] = { "DFAM Classics", "Percussion", "Sequences", "Bass", "Leads", "Poly Keys", "Textures" };
    for (auto* cat : order)
        for (int i = 0; i < (int)f.size(); ++i)
            if (juce::String(f[(size_t)i].category) == cat)
                list.push_back({ f[(size_t)i].name, f[(size_t)i].category, true, i, {} });

    auto files = userDirectory().findChildFiles(juce::File::findFiles, false, "*.pragpreset");
    files.sort();
    for (auto& file : files)
        list.push_back({ file.getFileNameWithoutExtension(), "User", false, -1, file });

    if (keepName.isNotEmpty()) setCurrentByName(keepName);
}

juce::String PresetManager::currentName() const
{
    return juce::isPositiveAndBelow(current, (int)list.size()) ? list[(size_t)current].name : juce::String("Init");
}

void PresetManager::setCurrentByName(const juce::String& name)
{
    for (int i = 0; i < (int)list.size(); ++i)
        if (list[(size_t)i].name == name) { current = i; return; }
}

void PresetManager::setParam(const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
}

void PresetManager::resetToDefaults()
{
    for (int i = 0; i < prag::NUM_PARAMS; ++i)
        if (auto* p = apvts.getParameter(prag::kParams[i].id))
            p->setValueNotifyingHost(p->getDefaultValue());
}

void PresetManager::load(int index)
{
    if (! juce::isPositiveAndBelow(index, (int)list.size())) return;
    const auto& e = list[(size_t)index];

    if (e.factory)
    {
        const auto& fp = prag::factoryPresets()[(size_t)e.factoryIndex];
        resetToDefaults();
        for (int k = 0; k < 8; ++k)
        {
            setParam("seqPitch" + juce::String(k + 1), fp.pitch[(size_t)k]);
            setParam("seqVel" + juce::String(k + 1), fp.vel[(size_t)k]);
        }
        for (auto& kv : fp.v) setParam(kv.first, kv.second);
    }
    else
    {
        auto xml = juce::XmlDocument::parse(e.file);
        if (xml == nullptr || ! xml->hasTagName("PRAGPRESET")) return;
        resetToDefaults();
        for (auto* p : xml->getChildWithTagNameIterator("PARAM"))
            setParam(p->getStringAttribute("id"), (float)p->getDoubleAttribute("value"));
    }
    current = index;
    if (onChange) onChange();
}

bool PresetManager::saveUser(const juce::String& rawName)
{
    auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;

    juce::XmlElement xml("PRAGPRESET");
    xml.setAttribute("name", name);
    xml.setAttribute("version", 1);
    for (int i = 0; i < prag::NUM_PARAMS; ++i)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(prag::kParams[i].id)))
        {
            auto* c = xml.createNewChildElement("PARAM");
            c->setAttribute("id", prag::kParams[i].id);
            c->setAttribute("value", (double)p->convertFrom0to1(p->getValue()));
        }

    const auto file = userDirectory().getChildFile(name + ".pragpreset");
    if (! xml.writeTo(file)) return false;
    refresh();
    setCurrentByName(name);
    if (onChange) onChange();
    return true;
}

bool PresetManager::deleteUser(int index)
{
    if (! juce::isPositiveAndBelow(index, (int)list.size()) || list[(size_t)index].factory) return false;
    const bool ok = list[(size_t)index].file.deleteFile();
    refresh();
    current = juce::jlimit(0, (int)list.size() - 1, index - 1);
    if (onChange) onChange();
    return ok;
}
