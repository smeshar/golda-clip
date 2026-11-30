#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "GoldaLookAndFeel.h"

#include <array>

namespace Golda
{

// 5-position tactile rotary selector switch for Model (Diode, Tube, BJT, XFMR, Tape)
class ModelKnobComponent final : public juce::Component
{
public:
    static constexpr int kNumModels = 5;

    explicit ModelKnobComponent (juce::AudioProcessorValueTreeState& apvts)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange (0.0, 4.0, 1.0);
        slider.setRotaryParameters (kStartAngle, kEndAngle, true);
        slider.setDoubleClickReturnValue (true, 0.0);
        slider.setMouseDragSensitivity (120);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);

        // Hide default slider rendering — we paint the custom 5-stop rotary selector & labels
        slider.setAlpha (0.0f);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "model", slider);
    }

    void resized() override
    {
        const auto area = getLocalBounds();
        // Place invisible interactive rotary slider over the knob center
        auto dialArea = area.withTrimmedTop (20).withTrimmedBottom (18);
        const int side = std::min (dialArea.getWidth(), dialArea.getHeight());
        slider.setBounds (dialArea.withSizeKeepingCentre (side, side));
    }

    void paint (juce::Graphics& g) override
    {
        static constexpr std::array<const char*, kNumModels> kNames { "Diode", "Tube", "BJT", "XFMR", "Tape" };

        const auto bounds = getLocalBounds().toFloat();

        // Title at top
        g.setColour (Palette::textMuted);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("MODEL", bounds.withHeight (18.0f), juce::Justification::centred, false);

        const int currentIdx = juce::jlimit (0, kNumModels - 1, static_cast<int> (std::round (slider.getValue())));
        const auto dialArea = bounds.withTrimmedTop (22.0f).withTrimmedBottom (20.0f);
        const auto centre = dialArea.getCentre();
        const float outerRadius = std::min (dialArea.getWidth(), dialArea.getHeight()) * 0.48f;
        const float capRadius   = outerRadius * 0.56f;

        // Draw 5 stepped detent dots + clickable model labels around the perimeter
        for (int i = 0; i < kNumModels; ++i)
        {
            const float prop  = static_cast<float> (i) / static_cast<float> (kNumModels - 1);
            const float angle = kStartAngle + prop * (kEndAngle - kStartAngle);
            const bool active = (i == currentIdx);

            // Detent LED dot
            const float dotR = capRadius + 6.5f;
            const float dx = centre.x + std::sin (angle) * dotR;
            const float dy = centre.y - std::cos (angle) * dotR;

            g.setColour (active ? Palette::goldBright : Palette::borderLight);
            const float dotSize = active ? 5.6f : 3.6f;
            g.fillEllipse (dx - dotSize * 0.5f, dy - dotSize * 0.5f, dotSize, dotSize);

            // Model label around dial
            const auto labelRect = getLabelRectForIndex (i, centre, outerRadius);
            g.setFont (juce::FontOptions (active ? 10.5f : 9.8f, active ? juce::Font::bold : juce::Font::plain));
            g.setColour (active ? Palette::goldBright : Palette::textMuted);
            g.drawText (kNames[static_cast<size_t> (i)], labelRect, juce::Justification::centred, false);
        }

        // Knob cap shadow
        g.setColour (juce::Colours::black.withAlpha (0.48f));
        g.fillEllipse (centre.x - capRadius, centre.y - capRadius + 2.5f, capRadius * 2.0f, capRadius * 2.0f);

        // Knurled dark metallic switch body
        juce::ColourGradient capGrad (juce::Colour (0xff313643), centre.x - capRadius * 0.5f, centre.y - capRadius * 0.7f,
                                      juce::Colour (0xff15171d), centre.x + capRadius * 0.5f, centre.y + capRadius * 0.8f,
                                      false);
        g.setGradientFill (capGrad);
        g.fillEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

        g.setColour (Palette::goldDim.withAlpha (0.85f));
        g.drawEllipse (centre.x - capRadius + 0.75f, centre.y - capRadius + 0.75f,
                       (capRadius - 0.75f) * 2.0f, (capRadius - 0.75f) * 2.0f, 1.3f);

        // Pointer notch
        const float activeProp  = static_cast<float> (currentIdx) / static_cast<float> (kNumModels - 1);
        const float activeAngle = kStartAngle + activeProp * (kEndAngle - kStartAngle);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -capRadius + 3.0f, 3.0f, capRadius * 0.65f, 1.5f);
        pointer.applyTransform (juce::AffineTransform::rotation (activeAngle).translated (centre.x, centre.y));
        g.setColour (Palette::goldBright);
        g.fillPath (pointer);

        // Active value readout pill at bottom
        const auto pill = bounds.withTop (bounds.getBottom() - 19.0f).withSizeKeepingCentre (68.0f, 18.0f);
        g.setColour (Palette::graphBg);
        g.fillRoundedRectangle (pill, 4.0f);
        g.setColour (Palette::goldDim);
        g.drawRoundedRectangle (pill, 4.0f, 1.0f);
        g.setColour (Palette::goldBright);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (kNames[static_cast<size_t> (currentIdx)], pill, juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto dialArea = bounds.withTrimmedTop (22.0f).withTrimmedBottom (20.0f);
        const auto centre = dialArea.getCentre();
        const float outerRadius = std::min (dialArea.getWidth(), dialArea.getHeight()) * 0.48f;

        // Allow direct clicking on any of the 5 labels around the switch
        for (int i = 0; i < kNumModels; ++i)
        {
            if (getLabelRectForIndex (i, centre, outerRadius).expanded (4.0f).contains (e.position))
            {
                slider.setValue (static_cast<double> (i), juce::sendNotificationSync);
                return;
            }
        }
    }

private:
    static constexpr float kStartAngle = -2.20f;
    static constexpr float kEndAngle   =  2.20f;

    static juce::Rectangle<float> getLabelRectForIndex (int i, juce::Point<float> centre, float outerRadius) noexcept
    {
        const float prop  = static_cast<float> (i) / static_cast<float> (kNumModels - 1);
        const float angle = kStartAngle + prop * (kEndAngle - kStartAngle);
        const float labelR = outerRadius * 0.96f;

        float lx = centre.x + std::sin (angle) * labelR;
        float ly = centre.y - std::cos (angle) * labelR;

        // Slight visual breathing room for side labels
        if (i == 0) { lx -= 6.0f; ly += 4.0f; }
        if (i == 1) { lx -= 8.0f; }
        if (i == 2) { ly -= 4.0f; }
        if (i == 3) { lx += 8.0f; }
        if (i == 4) { lx += 6.0f; ly += 4.0f; }

        return { lx - 22.0f, ly - 7.0f, 44.0f, 14.0f };
    }

    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace Golda
