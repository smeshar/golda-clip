#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "../DSP/ClipperEngine.h"
#include "GoldaLookAndFeel.h"

#include <array>

namespace Golda
{

class LevelGraphComponent final : public juce::Component
{
public:
    static constexpr float kMinDb = -48.0f;
    static constexpr float kMaxDb =  12.0f;
    static constexpr size_t kDisplayPoints = 400; // 400 * 10 ms = 4.0 seconds

    LevelGraphComponent (const ClipperEngine& eng, juce::AudioProcessorValueTreeState& state)
        : engine (eng), apvts (state)
    {
        ceilingParam = apvts.getRawParameterValue ("ceiling");
        modelParam   = apvts.getRawParameterValue ("model");
        deltaParam   = apvts.getRawParameterValue ("delta");
    }

    void refresh()
    {
        engine.getHistory().copyLatest (points.data(), kDisplayPoints);

        // Smooth visual decay for GR readout
        const float rawGr = engine.getGainReductionDb();
        if (rawGr >= displayGrDb)
            displayGrDb = rawGr;
        else
            displayGrDb = std::max (0.0f, displayGrDb - 0.18f);

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        // Outer recessed display panel
        g.setColour (Palette::graphBg);
        g.fillRoundedRectangle (bounds, 8.0f);

        const auto plot = getPlotBounds();
        const float ceilingDb = (ceilingParam != nullptr) ? ceilingParam->load() : 0.0f;
        const float ceilingY  = dbToY (ceilingDb, plot);

        // Subtle danger zone tint above ceiling
        {
            juce::ColourGradient dangerBg (Palette::clipRed.withAlpha (0.08f), plot.getX(), plot.getY(),
                                           Palette::clipRed.withAlpha (0.015f), plot.getX(), ceilingY,
                                           false);
            g.setGradientFill (dangerBg);
            g.fillRect (plot.getX(), plot.getY(), plot.getWidth(), std::max (0.0f, ceilingY - plot.getY()));
        }

        // Horizontal dB grid lines & labels
        static constexpr std::array<float, 9> dbTicks { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f };
        g.setFont (juce::FontOptions (10.5f));

        for (float db : dbTicks)
        {
            const float y = dbToY (db, plot);
            const bool isZero = (std::abs (db) < 0.01f);

            g.setColour (isZero ? Palette::borderLight.withAlpha (0.75f)
                                : Palette::border.withAlpha (0.45f));
            g.drawHorizontalLine (static_cast<int> (std::round (y)), plot.getX(), plot.getRight());

            g.setColour (isZero ? Palette::textPrimary.withAlpha (0.85f) : Palette::textDim);
            juce::String label = (db > 0.0f ? "+" : "") + juce::String (static_cast<int> (db));
            g.drawText (label,
                        juce::Rectangle<float> (bounds.getX() + 4.0f, y - 7.0f, plot.getX() - bounds.getX() - 9.0f, 14.0f),
                        juce::Justification::centredRight, false);
        }

        // Vertical time grid lines (-4s .. 0s)
        for (int sec = 0; sec <= 4; ++sec)
        {
            const float normX = static_cast<float> (sec) / 4.0f;
            const float x = plot.getX() + normX * plot.getWidth();

            g.setColour (Palette::border.withAlpha (0.35f));
            g.drawVerticalLine (static_cast<int> (std::round (x)), plot.getY(), plot.getBottom());

            const int relSec = sec - 4;
            const juce::String timeStr = (relSec == 0) ? "0s" : (juce::String (relSec) + "s");
            g.setColour (Palette::textDim);
            g.drawText (timeStr,
                        juce::Rectangle<float> (x - 16.0f, plot.getBottom() + 3.0f, 32.0f, 14.0f),
                        juce::Justification::centred, false);
        }

        // Axis titles
        g.setColour (Palette::textMuted.withAlpha (0.75f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText ("dB", juce::Rectangle<float> (bounds.getX() + 6.0f, bounds.getY() + 4.0f, 28.0f, 14.0f),
                    juce::Justification::centredLeft, false);
        g.drawText ("TIME", juce::Rectangle<float> (plot.getRight() - 46.0f, plot.getBottom() + 3.0f, 44.0f, 14.0f),
                    juce::Justification::centredRight, false);

        // Build scrolling track volume paths (stroke + filled area)
        juce::Path strokePath;
        juce::Path fillPath;

        const float dx = plot.getWidth() / static_cast<float> (kDisplayPoints - 1);

        for (size_t i = 0; i < kDisplayPoints; ++i)
        {
            const float x = plot.getX() + static_cast<float> (i) * dx;
            const float y = dbToY (points[i].inputPeakDb, plot);

            if (i == 0)
            {
                strokePath.startNewSubPath (x, y);
                fillPath.startNewSubPath (x, plot.getBottom());
                fillPath.lineTo (x, y);
            }
            else
            {
                strokePath.lineTo (x, y);
                fillPath.lineTo (x, y);
            }
        }
        fillPath.lineTo (plot.getRight(), plot.getBottom());
        fillPath.closeSubPath();

        // 1) Draw volume AT OR BELOW ceiling in warm GOLD
        {
            juce::Graphics::ScopedSaveState ss (g);
            const auto belowRect = juce::Rectangle<float> (plot.getX(), ceilingY,
                                                           plot.getWidth(),
                                                           std::max (0.0f, plot.getBottom() - ceilingY));
            g.reduceClipRegion (belowRect.toNearestInt());

            juce::ColourGradient goldFill (Palette::gold.withAlpha (0.42f), plot.getX(), ceilingY,
                                           Palette::gold.withAlpha (0.04f), plot.getX(), plot.getBottom(),
                                           false);
            g.setGradientFill (goldFill);
            g.fillPath (fillPath);

            g.setColour (Palette::goldBright);
            g.strokePath (strokePath, juce::PathStrokeType (1.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // 2) Draw EVERYTHING ABOVE ceiling in vivid RED
        {
            juce::Graphics::ScopedSaveState ss (g);
            const auto aboveRect = juce::Rectangle<float> (plot.getX(), plot.getY(),
                                                           plot.getWidth(),
                                                           std::max (0.0f, ceilingY - plot.getY()));
            g.reduceClipRegion (aboveRect.toNearestInt());

            juce::ColourGradient redFill (Palette::clipRed.withAlpha (0.68f), plot.getX(), plot.getY(),
                                          Palette::clipRed.withAlpha (0.30f), plot.getX(), ceilingY,
                                          false);
            g.setGradientFill (redFill);
            g.fillPath (fillPath);

            g.setColour (Palette::clipRedGlow);
            g.strokePath (strokePath, juce::PathStrokeType (2.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Horizontal CEILING line parallel to X axis
        {
            const bool activeLine = isDraggingCeiling || isHoveringCeiling;

            // Soft glow behind line
            g.setColour (Palette::gold.withAlpha (activeLine ? 0.35f : 0.16f));
            g.fillRect (plot.getX(), ceilingY - 3.0f, plot.getWidth(), 6.0f);

            g.setColour (activeLine ? Palette::goldBright : Palette::gold);
            g.drawLine (plot.getX(), ceilingY, plot.getRight(), ceilingY, activeLine ? 2.4f : 1.8f);

            // Ceiling pill readout on right side of the line
            const juce::String ceilText = "CEIL " + juce::String (ceilingDb, 1) + " dB";
            const float pillW = 86.0f;
            const float pillH = 18.0f;
            const float pillY = juce::jlimit (plot.getY() + 2.0f, plot.getBottom() - pillH - 2.0f, ceilingY - pillH * 0.5f);
            const juce::Rectangle<float> pill (plot.getRight() - pillW - 6.0f, pillY, pillW, pillH);

            g.setColour (Palette::bgDark.withAlpha (0.90f));
            g.fillRoundedRectangle (pill, 4.0f);
            g.setColour (activeLine ? Palette::goldBright : Palette::gold);
            g.drawRoundedRectangle (pill, 4.0f, 1.1f);

            g.setColour (Palette::goldBright);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (ceilText, pill, juce::Justification::centred, false);
        }

        // Top-left HUD badges: Active Model + Live Gain Reduction + DELTA warning
        drawHudBadges (g, plot);

        // Plot inner frame & outer border
        g.setColour (Palette::border);
        g.drawRect (plot, 1.0f);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool over = isNearCeilingLine (e.position);
        if (over != isHoveringCeiling)
        {
            isHoveringCeiling = over;
            setMouseCursor (over ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (isHoveringCeiling && ! isDraggingCeiling)
        {
            isHoveringCeiling = false;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isNearCeilingLine (e.position))
        {
            isDraggingCeiling = true;
            if (auto* param = apvts.getParameter ("ceiling"))
                param->beginChangeGesture();
            updateCeilingFromY (e.position.y);
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isDraggingCeiling)
            updateCeilingFromY (e.position.y);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (isDraggingCeiling)
        {
            isDraggingCeiling = false;
            if (auto* param = apvts.getParameter ("ceiling"))
                param->endChangeGesture();
            repaint();
        }
    }

private:
    juce::Rectangle<float> getPlotBounds() const noexcept
    {
        auto b = getLocalBounds().toFloat();
        return b.withTrimmedLeft (40.0f)
                .withTrimmedRight (12.0f)
                .withTrimmedTop (14.0f)
                .withTrimmedBottom (22.0f);
    }

    static float dbToY (float db, const juce::Rectangle<float>& plot) noexcept
    {
        const float clamped = juce::jlimit (kMinDb, kMaxDb, db);
        const float norm = (clamped - kMinDb) / (kMaxDb - kMinDb);
        return plot.getBottom() - norm * plot.getHeight();
    }

    static float yToDb (float y, const juce::Rectangle<float>& plot) noexcept
    {
        const float norm = juce::jlimit (0.0f, 1.0f, (plot.getBottom() - y) / std::max (1.0f, plot.getHeight()));
        return kMinDb + norm * (kMaxDb - kMinDb);
    }

    bool isNearCeilingLine (juce::Point<float> pos) const noexcept
    {
        const auto plot = getPlotBounds();
        if (! plot.expanded (4.0f, 8.0f).contains (pos))
            return false;

        const float ceilingDb = (ceilingParam != nullptr) ? ceilingParam->load() : 0.0f;
        const float ceilingY  = dbToY (ceilingDb, plot);
        return std::abs (pos.y - ceilingY) <= 8.0f;
    }

    void updateCeilingFromY (float y)
    {
        if (auto* param = apvts.getParameter ("ceiling"))
        {
            const float rawDb = juce::jlimit (-24.0f, 0.0f, yToDb (y, getPlotBounds()));
            const float snapped = std::round (rawDb * 10.0f) * 0.1f;
            param->setValueNotifyingHost (param->convertTo0to1 (snapped));
        }
    }

    void drawHudBadges (juce::Graphics& g, const juce::Rectangle<float>& plot)
    {
        static const char* kModelNames[5] = { "DIODE", "TUBE", "BJT", "XFMR", "TAPE" };
        const int mIdx = (modelParam != nullptr)
            ? juce::jlimit (0, 4, static_cast<int> (std::round (modelParam->load())))
            : 0;
        const bool isDelta = (deltaParam != nullptr) && (deltaParam->load() >= 0.5f);

        float x = plot.getX() + 8.0f;
        const float y = plot.getY() + 7.0f;
        const float h = 20.0f;

        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));

        // Model pill
        {
            const juce::String txt = juce::String ("MODEL: ") + kModelNames[mIdx];
            const float w = 96.0f;
            const juce::Rectangle<float> r (x, y, w, h);
            g.setColour (Palette::panelBg.withAlpha (0.85f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Palette::goldDim);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (Palette::goldBright);
            g.drawText (txt, r, juce::Justification::centred, false);
            x += w + 6.0f;
        }

        // Gain Reduction / Clipping pill
        {
            const bool clipping = displayGrDb > 0.05f;
            const juce::String txt = clipping
                ? ("CLIP -" + juce::String (displayGrDb, 1) + " dB")
                : "CLIP 0.0 dB";
            const float w = 88.0f;
            const juce::Rectangle<float> r (x, y, w, h);
            g.setColour (Palette::panelBg.withAlpha (0.85f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (clipping ? Palette::clipRed : Palette::border);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (clipping ? Palette::clipRedGlow : Palette::textMuted);
            g.drawText (txt, r, juce::Justification::centred, false);
            x += w + 6.0f;
        }

        // DELTA active badge
        if (isDelta)
        {
            const float w = 98.0f;
            const juce::Rectangle<float> r (x, y, w, h);
            g.setColour (Palette::clipRed.withAlpha (0.25f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Palette::clipRed);
            g.drawRoundedRectangle (r, 4.0f, 1.2f);
            g.setColour (Palette::clipRedGlow);
            g.drawText ("DELTA MONITOR", r, juce::Justification::centred, false);
        }
    }

    const ClipperEngine& engine;
    juce::AudioProcessorValueTreeState& apvts;

    std::atomic<float>* ceilingParam = nullptr;
    std::atomic<float>* modelParam   = nullptr;
    std::atomic<float>* deltaParam   = nullptr;

    std::array<GraphPoint, kDisplayPoints> points {};
    float displayGrDb = 0.0f;

    bool isHoveringCeiling = false;
    bool isDraggingCeiling = false;
};

} // namespace Golda
