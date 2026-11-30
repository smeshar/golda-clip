#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/ClipperEngine.h"
#include "Presets/PresetManager.h"

#include <atomic>
#include <memory>

class GoldaClipAudioProcessor final
    : public juce::AudioProcessor,
      private juce::AudioProcessorValueTreeState::Listener
{
public:
    GoldaClipAudioProcessor();
    ~GoldaClipAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    Golda::PresetManager& getPresetManager() noexcept { return presetManager; }
    const Golda::ClipperEngine& getClipperEngine() const noexcept { return engine; }

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void runWithStateLoadingGuard (std::function<void()> fn);
    void syncLinkBaseline();

    juce::AudioProcessorValueTreeState apvts;
    Golda::PresetManager presetManager;
    Golda::ClipperEngine engine;

    std::atomic<float>* inputGainParam  = nullptr;
    std::atomic<float>* outputGainParam = nullptr;
    std::atomic<float>* gainLinkParam   = nullptr;
    std::atomic<float>* ceilingParam    = nullptr;
    std::atomic<float>* kneeParam       = nullptr;
    std::atomic<float>* transientParam  = nullptr;
    std::atomic<float>* mixParam        = nullptr;
    std::atomic<float>* modelParam      = nullptr;
    std::atomic<float>* deltaParam      = nullptr;

    std::atomic<bool> isUpdatingLink { false };
    std::atomic<bool> isLoadingState { false };
    std::atomic<float> lastInputDb   { 0.0f };
    std::atomic<float> lastOutputDb  { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldaClipAudioProcessor)
};
