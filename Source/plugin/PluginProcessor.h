#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PragEngine.h"
#include "PresetManager.h"

class PragProcessor : public juce::AudioProcessor
{
public:
    PragProcessor();
    ~PragProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PRAG"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return juce::jmax(1, (int)presets.entries().size()); }
    int getCurrentProgram() override { return presets.getCurrent(); }
    void setCurrentProgram(int index) override { presets.load(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- used by the editor
    void randomize();
    void startMidiLearn(int paramIndex) { learnParam.store(paramIndex); }
    void cancelMidiLearn() { learnParam.store(-1); }
    int  learningParam() const { return learnParam.load(); }
    int  ccForParam(int paramIndex) const;
    void clearMidiLearn(int paramIndex);

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    std::atomic<bool> trigRequest { false }, advRequest { false };
    std::atomic<int> currentStep { 0 };
    std::atomic<float> effectiveBpm { 120.f };
    std::atomic<bool> hostHasTempo { false };
    std::atomic<float> meterL { 0 }, meterR { 0 };
    std::atomic<float> uiScale { 1.0f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleMidi(const juce::MidiMessage& m);

    prag::Engine engine;
    std::array<std::atomic<float>*, prag::NUM_PARAMS> raw {};
    std::array<juce::RangedAudioParameter*, prag::NUM_PARAMS> params {};
    float vals[prag::NUM_PARAMS] = {};
    std::vector<float> extL, extR, monoScratch;

    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnParam { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PragProcessor)
};
