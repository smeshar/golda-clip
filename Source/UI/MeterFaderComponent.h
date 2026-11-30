#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "GoldaLookAndFeel.h"

namespace Golda
{

class MeterFaderComponent final : public juce::Component
{
public:
    MeterFaderComponent (juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& paramId,
                         const juce::String& titleText,
                         bool meterOnLeftSide)
        : title (titleText), meterOnLeft (meterOnLeftSide)
    {
        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        fader.setDoubleClickReturnValue (true, 0.0);
        fader.onValueChange = [this] { repaint(); };
        addAndMakeVisible (fader);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, fader);
    }

    void setMeterLevelDb (float peakDb)
    {
        if (peakDb >= displayLevelDb)
            displayLevelDb = peakDb;
        else
            displayLevelDb = std::max (-60.0f, displayLevelDb - 1.3f);

        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        area.removeFromTop (22);    // Title
        area.removeFromBottom (24); // Value readout

        if (meterOnLeft)
            area.removeFromLeft (14);
        else
            area.removeFromRight (14);

        fader.setBounds (area);
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Title
        g.setColour (Palette::textMuted);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, bounds.removeFromTop (20.0f), juce::Justification::centred, false);

        // Value readout pill at bottom
        const auto valArea = bounds.removeFromBottom (22.0f).withSizeKeepingCentre (58.0f, 19.0f);
        const double val = fader.getValue();
        const juce::String valStr = (val > 0.05 ? "+" : "") + juce::String (val, 1) + " dB";

        g.setColour (Palette::graphBg);
        g.fillRoundedRectangle (valArea, 4.0f);
        g.setColour (Palette::border);
        g.drawRoundedRectangle (valArea, 4.0f, 1.0f);
        g.setColour (Palette::textPrimary);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (valStr, valArea, juce::Justification::centred, false);

        // Meter bar
        const auto meterBounds = meterOnLeft
            ? juce::Rectangle<float> (4.0f, bounds.getY() + 8.0f, 7.0f, bounds.getHeight() - 16.0f)
            : juce::Rectangle<float> (getWidth() - 11.0f, bounds.getY() + 8.0f, 7.0f, bounds.getHeight() - 16.0f);

        g.setColour (Palette::graphBg);
        g.fillRoundedRectangle (meterBounds, 3.0f);

        const float norm = juce::jlimit (0.0f, 1.0f, (displayLevelDb - (-48.0f)) / (6.0f - (-48.0f)));
        const float fillH = meterBounds.getHeight() * norm;

        if (fillH > 1.0f)
        {
            const juce::Rectangle<float> fillRect (meterBounds.getX(),
                                                   meterBounds.getBottom() - fillH,
                                                   meterBounds.getWidth(),
                                                   fillH);

            juce::ColourGradient grad (Palette::clipRed, meterBounds.getTopLeft(),
                                       Palette::gold, meterBounds.getBottomLeft(),
                                       false);
            grad.addColour (0.14, Palette::clipRed);
            grad.addColour (0.20, Palette::goldBright);
            grad.addColour (1.0,  Palette::goldDim);

            g.setGradientFill (grad);
            g.fillRoundedRectangle (fillRect, 3.0f);
        }

        g.setColour (Palette::border);
        g.drawRoundedRectangle (meterBounds, 3.0f, 0.8f);
    }

private:
    juce::String title;
    bool meterOnLeft = true;
    float displayLevelDb = -60.0f;

    juce::Slider fader;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace Golda
