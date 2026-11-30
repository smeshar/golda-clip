#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UI/GoldaLookAndFeel.h"
#include "UI/LevelGraphComponent.h"
#include "UI/ModelKnobComponent.h"
#include "UI/MeterFaderComponent.h"
#include "UI/PresetBarComponent.h"

#include <memory>

class GoldaClipAudioProcessorEditor final
    : public juce::AudioProcessorEditor,
      private juce::Timer
{
public:
    explicit GoldaClipAudioProcessorEditor (GoldaClipAudioProcessor&);
    ~GoldaClipAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showSavePresetOverlay();
    void hideSavePresetOverlay();

    class KnobModule final : public juce::Component
    {
    public:
        KnobModule (juce::AudioProcessorValueTreeState& apvts,
                    const juce::String& paramId,
                    const juce::String& titleText,
                    const juce::String& unitSuffix,
                    int decimals,
                    bool signedPrefix,
                    double defaultVal);

        void resized() override;
        void paint (juce::Graphics& g) override;

    private:
        juce::String title;
        juce::String suffix;
        int numDecimals = 1;
        bool showSign = false;

        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    class LinkToggleButton final : public juce::ToggleButton
    {
    public:
        LinkToggleButton();
        void paintButton (juce::Graphics& g, bool isHighlighted, bool isDown) override;
    };

    class DeltaToggleButton final : public juce::ToggleButton
    {
    public:
        DeltaToggleButton();
        void paintButton (juce::Graphics& g, bool isHighlighted, bool isDown) override;
    };

    class SavePresetOverlay final : public juce::Component
    {
    public:
        SavePresetOverlay (std::function<void(const juce::String&)> onSave,
                           std::function<void()> onCancel);

        void focusInput();
        void paint (juce::Graphics& g) override;
        void resized() override;

    private:
        juce::Label      headingLabel;
        juce::TextEditor nameEditor;
        juce::TextButton confirmButton { "Save Preset" };
        juce::TextButton cancelButton  { "Cancel" };
        std::function<void(const juce::String&)> saveCallback;
        std::function<void()> cancelCallback;
    };

    GoldaClipAudioProcessor& audioProcessor;
    Golda::GoldaLookAndFeel lookAndFeel;

    Golda::PresetBarComponent  presetBar;
    Golda::LevelGraphComponent levelGraph;
    Golda::ModelKnobComponent  modelKnob;

    KnobModule ceilingKnob;
    KnobModule kneeKnob;
    KnobModule transientKnob;
    KnobModule mixKnob;

    Golda::MeterFaderComponent inputFader;
    Golda::MeterFaderComponent outputFader;

    LinkToggleButton  linkButton;
    DeltaToggleButton deltaButton;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAttachment;

    SavePresetOverlay saveOverlay;

    juce::Rectangle<int> mainDeckBounds;
    juce::Rectangle<int> ioPanelBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldaClipAudioProcessorEditor)
};
