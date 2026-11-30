#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace Golda
{

namespace Palette
{
    inline const juce::Colour bgDark       { 0xff101114 };
    inline const juce::Colour panelBg      { 0xff17191f };
    inline const juce::Colour panelLight   { 0xff1f222a };
    inline const juce::Colour graphBg      { 0xff090a0d };
    inline const juce::Colour border       { 0xff2b2f3a };
    inline const juce::Colour borderLight  { 0xff3b404e };

    inline const juce::Colour gold         { 0xffe2b94b };
    inline const juce::Colour goldBright   { 0xfff5d473 };
    inline const juce::Colour goldDim      { 0xff8b6f26 };

    inline const juce::Colour clipRed      { 0xffff3b30 };
    inline const juce::Colour clipRedGlow  { 0xffff5e57 };

    inline const juce::Colour textPrimary  { 0xffedeff5 };
    inline const juce::Colour textMuted    { 0xff8d94a6 };
    inline const juce::Colour textDim      { 0xff5a6070 };
}

class GoldaLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    GoldaLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Palette::bgDark);
        setColour (juce::Label::textColourId, Palette::textPrimary);
        setColour (juce::ComboBox::backgroundColourId, Palette::panelLight);
        setColour (juce::ComboBox::outlineColourId, Palette::border);
        setColour (juce::ComboBox::textColourId, Palette::textPrimary);
        setColour (juce::ComboBox::arrowColourId, Palette::gold);
        setColour (juce::PopupMenu::backgroundColourId, Palette::panelBg);
        setColour (juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::gold.withAlpha (0.22f));
        setColour (juce::PopupMenu::highlightedTextColourId, Palette::goldBright);
        setColour (juce::TextButton::buttonColourId, Palette::panelLight);
        setColour (juce::TextButton::buttonOnColourId, Palette::gold);
        setColour (juce::TextButton::textColourOffId, Palette::textPrimary);
        setColour (juce::TextButton::textColourOnId, Palette::bgDark);
        setColour (juce::TextEditor::backgroundColourId, Palette::graphBg);
        setColour (juce::TextEditor::outlineColourId, Palette::borderLight);
        setColour (juce::TextEditor::focusedOutlineColourId, Palette::gold);
        setColour (juce::TextEditor::textColourId, Palette::textPrimary);
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float> (static_cast<float> (x),
                                                    static_cast<float> (y),
                                                    static_cast<float> (width),
                                                    static_cast<float> (height)).reduced (6.0f);
        const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre  = bounds.getCentre();
        const float angle  = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Background track arc
        const float arcRadius = radius - 3.0f;
        const float arcThickness = 3.5f;

        juce::Path bgArc;
        bgArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (Palette::border);
        g.strokePath (bgArc, juce::PathStrokeType (arcThickness,
                                                   juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        // Active value arc (bipolar when min < 0 < max, e.g. Transient)
        const bool isBipolar = (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0);
        const float zeroProp = isBipolar
            ? static_cast<float> ((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum()))
            : 0.0f;
        const float startArcAngle = rotaryStartAngle + zeroProp * (rotaryEndAngle - rotaryStartAngle);

        if (std::abs (angle - startArcAngle) > 0.005f)
        {
            juce::Path valArc;
            valArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                  std::min (startArcAngle, angle),
                                  std::max (startArcAngle, angle),
                                  true);
            g.setColour (Palette::gold);
            g.strokePath (valArc, juce::PathStrokeType (arcThickness,
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        }

        // Knob cap with subtle metallic gradient & shadow
        const float capRadius = radius * 0.72f;
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (centre.x - capRadius, centre.y - capRadius + 2.5f, capRadius * 2.0f, capRadius * 2.0f);

        juce::ColourGradient capGrad (juce::Colour (0xff2e323d), centre.x - capRadius * 0.5f, centre.y - capRadius * 0.7f,
                                      juce::Colour (0xff15171c), centre.x + capRadius * 0.5f, centre.y + capRadius * 0.8f,
                                      false);
        g.setGradientFill (capGrad);
        g.fillEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

        // Inner bevel ring
        g.setColour (Palette::borderLight.withAlpha (0.7f));
        g.drawEllipse (centre.x - capRadius + 0.75f, centre.y - capRadius + 0.75f,
                       (capRadius - 0.75f) * 2.0f, (capRadius - 0.75f) * 2.0f, 1.1f);

        // Gold indicator pointer line
        juce::Path pointer;
        const float ptrLen = capRadius * 0.62f;
        const float ptrThick = 2.6f;
        pointer.addRoundedRectangle (-ptrThick * 0.5f, -capRadius + 3.5f, ptrThick, ptrLen, 1.3f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));

        g.setColour (Palette::goldBright);
        g.fillPath (pointer);
    }

    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos,
                           float /*minSliderPos*/,
                           float /*maxSliderPos*/,
                           juce::Slider::SliderStyle style,
                           juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
            return;
        }

        const float trackX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float topY   = static_cast<float> (y) + 8.0f;
        const float botY   = static_cast<float> (y + height) - 8.0f;
        const float trackW = 5.0f;

        // Recessed fader slot
        g.setColour (Palette::graphBg);
        g.fillRoundedRectangle (trackX - trackW * 0.5f, topY, trackW, botY - topY, 2.5f);
        g.setColour (Palette::border);
        g.drawRoundedRectangle (trackX - trackW * 0.5f, topY, trackW, botY - topY, 2.5f, 1.0f);

        // Zero dB midpoint fill
        const float zeroProp = static_cast<float> ((0.0 - slider.getMinimum())
                                                   / (slider.getMaximum() - slider.getMinimum()));
        const float zeroY = botY - zeroProp * (botY - topY);

        const float clampedPos = juce::jlimit (topY, botY, sliderPos);
        const float fillTop = std::min (zeroY, clampedPos);
        const float fillBot = std::max (zeroY, clampedPos);

        if (fillBot - fillTop > 1.0f)
        {
            g.setColour (Palette::gold.withAlpha (0.85f));
            g.fillRoundedRectangle (trackX - 1.5f, fillTop, 3.0f, fillBot - fillTop, 1.5f);
        }

        // 0 dB reference tick across slot
        g.setColour (Palette::textMuted.withAlpha (0.6f));
        g.drawHorizontalLine (static_cast<int> (std::round (zeroY)), trackX - 10.0f, trackX + 10.0f);

        // Machined fader thumb cap
        const float thumbW = 24.0f;
        const float thumbH = 14.0f;
        const juce::Rectangle<float> thumbRect (trackX - thumbW * 0.5f, clampedPos - thumbH * 0.5f, thumbW, thumbH);

        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (thumbRect.translated (0.0f, 2.0f), 3.0f);

        juce::ColourGradient thumbGrad (juce::Colour (0xff3c414f), thumbRect.getTopLeft(),
                                        juce::Colour (0xff1e2129), thumbRect.getBottomLeft(),
                                        false);
        g.setGradientFill (thumbGrad);
        g.fillRoundedRectangle (thumbRect, 3.0f);

        g.setColour (Palette::borderLight);
        g.drawRoundedRectangle (thumbRect, 3.0f, 1.0f);

        // Gold center notch on thumb
        g.setColour (Palette::goldBright);
        g.fillRoundedRectangle (thumbRect.getX() + 3.0f, clampedPos - 1.0f, thumbW - 6.0f, 2.0f, 1.0f);
    }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto base = backgroundColour;

        if (shouldDrawButtonAsDown)
            base = base.darker (0.15f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter (0.12f);

        g.setColour (base);
        g.fillRoundedRectangle (bounds, 5.0f);

        const bool isOn = button.getToggleState();
        g.setColour (isOn ? base.brighter (0.25f) : Palette::borderLight);
        g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.0f, 0.0f,
                                                    static_cast<float> (width),
                                                    static_cast<float> (height)).reduced (0.5f);

        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (bounds, 5.0f);

        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

        // Dropdown chevron
        juce::Path arrow;
        const float cx = static_cast<float> (width) - 14.0f;
        const float cy = static_cast<float> (height) * 0.5f;
        arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
        arrow.lineTo (cx, cy + 2.5f);
        arrow.lineTo (cx + 4.0f, cy - 2.0f);

        g.setColour (Palette::gold);
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

} // namespace Golda
