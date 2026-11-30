#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <vector>

namespace Golda
{

struct PresetEntry
{
    juce::String name;
    bool isFactory = false;
    juce::File file; // only valid when !isFactory
};

class PresetManager
{
public:
    static inline const juce::String kExtension { ".gclip" };

    PresetManager (juce::AudioProcessorValueTreeState& apvts,
                   std::function<void(std::function<void()>)> safeStateLoader);

    juce::File getUserPresetsDirectory() const;

    void refreshPresets();
    const std::vector<PresetEntry>& getPresets() const noexcept { return presets; }

    int getCurrentPresetIndex() const noexcept { return currentPresetIndex; }
    juce::String getCurrentPresetName() const;
    bool isCurrentPresetFactory() const noexcept;

    bool loadPresetByIndex (int index);
    bool loadNextPreset();
    bool loadPreviousPreset();

    bool saveUserPreset (const juce::String& name);
    bool deleteCurrentUserPreset();

    void notifyPresetChanged();
    std::function<void()> onPresetListChanged;

private:
    struct FactoryPresetData
    {
        const char* name;
        float inputGain;
        float outputGain;
        bool gainLink;
        float ceiling;
        float knee;
        float transient;
        float mix;
        int model;
        bool delta;
    };

    static const std::vector<FactoryPresetData>& getFactoryPresets();
    void applyFactoryPreset (const FactoryPresetData& data);

    juce::AudioProcessorValueTreeState& valueTreeState;
    std::function<void(std::function<void()>)> withStateLoadingGuard;

    std::vector<PresetEntry> presets;
    int currentPresetIndex = 0;
};

} // namespace Golda
