#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "../Presets/PresetManager.h"
#include "GoldaLookAndFeel.h"

#include <functional>

namespace Golda
{

class PresetBarComponent final : public juce::Component
{
public:
    explicit PresetBarComponent (PresetManager& manager)
        : presetManager (manager)
    {
        prevButton.setButtonText ("<");
        prevButton.setTooltip ("Previous Preset");
        prevButton.onClick = [this] { presetManager.loadPreviousPreset(); };
        addAndMakeVisible (prevButton);

        nextButton.setButtonText (">");
        nextButton.setTooltip ("Next Preset");
        nextButton.onClick = [this] { presetManager.loadNextPreset(); };
        addAndMakeVisible (nextButton);

        presetBox.setJustificationType (juce::Justification::centredLeft);
        presetBox.onChange = [this] {
            if (isSyncingCombo)
                return;
            const int id = presetBox.getSelectedId();
            if (id > 0)
                presetManager.loadPresetByIndex (id - 1);
        };
        addAndMakeVisible (presetBox);

        saveButton.setButtonText ("Save");
        saveButton.setTooltip ("Save Current Settings as New Preset");
        saveButton.onClick = [this] {
            if (onRequestSavePreset)
                onRequestSavePreset();
        };
        addAndMakeVisible (saveButton);

        deleteButton.setButtonText ("Del");
        deleteButton.setTooltip ("Delete Selected User Preset");
        deleteButton.onClick = [this] {
            if (! presetManager.isCurrentPresetFactory())
                presetManager.deleteCurrentUserPreset();
        };
        addAndMakeVisible (deleteButton);

        presetManager.onPresetListChanged = [this] { syncFromManager(); };
        syncFromManager();
    }

    ~PresetBarComponent() override
    {
        presetManager.onPresetListChanged = nullptr;
    }

    void syncFromManager()
    {
        isSyncingCombo = true;
        presetBox.clear (juce::dontSendNotification);

        const auto& list = presetManager.getPresets();
        bool addedFactoryHeader = false;
        bool addedUserHeader = false;

        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto& entry = list[i];
            if (entry.isFactory && ! addedFactoryHeader)
            {
                presetBox.addSectionHeading ("Factory Presets");
                addedFactoryHeader = true;
            }
            else if (! entry.isFactory && ! addedUserHeader)
            {
                presetBox.addSeparator();
                presetBox.addSectionHeading ("User Presets");
                addedUserHeader = true;
            }

            presetBox.addItem (entry.name, static_cast<int> (i) + 1);
        }

        const int curIdx = presetManager.getCurrentPresetIndex();
        if (curIdx >= 0 && curIdx < static_cast<int> (list.size()))
            presetBox.setSelectedId (curIdx + 1, juce::dontSendNotification);

        deleteButton.setEnabled (! presetManager.isCurrentPresetFactory());
        deleteButton.setAlpha (presetManager.isCurrentPresetFactory() ? 0.4f : 1.0f);

        isSyncingCombo = false;
    }

    void resized() override
    {
        auto area = getLocalBounds();
        const int h = area.getHeight();

        prevButton.setBounds (area.removeFromLeft (26));
        area.removeFromLeft (4);

        deleteButton.setBounds (area.removeFromRight (44));
        area.removeFromRight (4);

        saveButton.setBounds (area.removeFromRight (52));
        area.removeFromRight (6);

        nextButton.setBounds (area.removeFromRight (26));
        area.removeFromRight (4);

        presetBox.setBounds (area.withHeight (h));
    }

    std::function<void()> onRequestSavePreset;

private:
    PresetManager& presetManager;
    bool isSyncingCombo = false;

    juce::TextButton prevButton;
    juce::TextButton nextButton;
    juce::ComboBox   presetBox;
    juce::TextButton saveButton;
    juce::TextButton deleteButton;
};

} // namespace Golda
