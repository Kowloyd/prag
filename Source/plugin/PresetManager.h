#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

struct PresetEntry
{
    juce::String name, category;
    bool factory = true;
    int factoryIndex = -1;
    juce::File file;
};

class PresetManager
{
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state);

    static juce::File userDirectory();
    void refresh();

    const std::vector<PresetEntry>& entries() const { return list; }
    int  getCurrent() const { return current; }
    juce::String currentName() const;

    void load(int index);
    void loadNext() { if (! list.empty()) load((current + 1) % (int)list.size()); }
    void loadPrev() { if (! list.empty()) load((current - 1 + (int)list.size()) % (int)list.size()); }
    bool saveUser(const juce::String& name);
    bool deleteUser(int index);
    void setCurrentByName(const juce::String& name);
    void resetToDefaults();

    std::function<void()> onChange;

private:
    void setParam(const juce::String& id, float realValue);
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<PresetEntry> list;
    int current = 0;
};
