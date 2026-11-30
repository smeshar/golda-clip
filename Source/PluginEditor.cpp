#include "PluginEditor.h"

using namespace Golda;

//==============================================================================
// KnobModule
//==============================================================================
GoldaClipAudioProcessorEditor::KnobModule::KnobModule (
    juce::AudioProcessorValueTreeState& apvts,
    const juce::String& paramId,
    const juce::String& titleText,
    const juce::String& unitSuffix,
    int decimals,
    bool signedPrefix,
    double defaultVal)
    : title (titleText),
      suffix (unitSuffix),
      numDecimals (decimals),
      showSign (signedPrefix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue (true, defaultVal);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
}

void GoldaClipAudioProcessorEditor::KnobModule::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (20);
    area.removeFromBottom (22);
    const int side = std::min (area.getWidth(), area.getHeight());
    slider.setBounds (area.withSizeKeepingCentre (side, side));
}

void GoldaClipAudioProcessorEditor::KnobModule::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Title
    g.setColour (Palette::textMuted);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (title, bounds.removeFromTop (18.0f), juce::Justification::centred, false);

    // Value readout pill
    const auto valArea = bounds.removeFromBottom (20.0f).withSizeKeepingCentre (68.0f, 18.0f);
    const double v = slider.getValue();

    juce::String valStr;
    if (showSign && v > 0.05)
        valStr += "+";
    valStr += juce::String (v, numDecimals) + suffix;

    g.setColour (Palette::graphBg);
    g.fillRoundedRectangle (valArea, 4.0f);
    g.setColour (Palette::border);
    g.drawRoundedRectangle (valArea, 4.0f, 1.0f);
    g.setColour (Palette::textPrimary);
    g.setFont (juce::FontOptions (10.8f, juce::Font::bold));
    g.drawText (valStr, valArea, juce::Justification::centred, false);
}

//==============================================================================
// LinkToggleButton
//==============================================================================
GoldaClipAudioProcessorEditor::LinkToggleButton::LinkToggleButton()
{
    setClickingTogglesState (true);
    setTooltip ("Link Input and Output gain inversely");
}

void GoldaClipAudioProcessorEditor::LinkToggleButton::paintButton (
    juce::Graphics& g, bool isHighlighted, bool isDown)
{
    const bool toggled = getToggleState();
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    juce::Colour bg = toggled ? Palette::gold.withAlpha (0.20f) : Palette::panelLight;
    if (isDown)
        bg = bg.darker (0.15f);
    else if (isHighlighted)
        bg = bg.brighter (0.12f);

    g.setColour (bg);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (toggled ? Palette::goldBright : Palette::borderLight);
    g.drawRoundedRectangle (bounds, 6.0f, toggled ? 1.5f : 1.0f);

    // Draw small interlocking chain-link icon above text
    const auto cx = bounds.getCentreX();
    const auto cy = bounds.getY() + 14.0f;
    g.setColour (toggled ? Palette::goldBright : Palette::textMuted);
    g.drawRoundedRectangle (cx - 10.0f, cy - 3.5f, 10.5f, 7.0f, 3.2f, 1.5f);
    g.drawRoundedRectangle (cx - 0.5f,  cy - 3.5f, 10.5f, 7.0f, 3.2f, 1.5f);

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("LINK", bounds.withTrimmedTop (20.0f), juce::Justification::centred, false);
}

//==============================================================================
// DeltaToggleButton
//==============================================================================
GoldaClipAudioProcessorEditor::DeltaToggleButton::DeltaToggleButton()
{
    setClickingTogglesState (true);
    setTooltip ("Monitor difference between Input and Output (Delta)");
}

void GoldaClipAudioProcessorEditor::DeltaToggleButton::paintButton (
    juce::Graphics& g, bool isHighlighted, bool isDown)
{
    const bool toggled = getToggleState();
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    juce::Colour bg = toggled ? Palette::clipRed.withAlpha (0.28f) : Palette::panelLight;
    if (isDown)
        bg = bg.darker (0.15f);
    else if (isHighlighted)
        bg = bg.brighter (0.12f);

    g.setColour (bg);
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (toggled ? Palette::clipRedGlow : Palette::borderLight);
    g.drawRoundedRectangle (bounds, 5.0f, toggled ? 1.5f : 1.0f);

    // Triangle delta symbol + DELTA label
    const float tx = bounds.getX() + 14.0f;
    const float ty = bounds.getCentreY();
    juce::Path tri;
    tri.startNewSubPath (tx, ty - 5.0f);
    tri.lineTo (tx + 5.5f, ty + 4.5f);
    tri.lineTo (tx - 5.5f, ty + 4.5f);
    tri.closeSubPath();

    g.setColour (toggled ? Palette::clipRedGlow : Palette::textMuted);
    g.strokePath (tri, juce::PathStrokeType (1.6f));

    g.setColour (toggled ? juce::Colours::white : Palette::textPrimary);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText ("DELTA", bounds.withTrimmedLeft (16.0f), juce::Justification::centred, false);
}

//==============================================================================
// SavePresetOverlay
//==============================================================================
GoldaClipAudioProcessorEditor::SavePresetOverlay::SavePresetOverlay (
    std::function<void(const juce::String&)> onSave,
    std::function<void()> onCancel)
    : saveCallback (std::move (onSave)),
      cancelCallback (std::move (onCancel))
{
    headingLabel.setText ("Save New Preset", juce::dontSendNotification);
    headingLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    headingLabel.setColour (juce::Label::textColourId, Palette::goldBright);
    headingLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (headingLabel);

    nameEditor.setTextToShowWhenEmpty ("Enter preset name...", Palette::textDim);
    nameEditor.setFont (juce::FontOptions (14.0f));
    nameEditor.setReturnKeyStartsNewLine (false);
    nameEditor.onReturnKey = [this] {
        if (saveCallback)
            saveCallback (nameEditor.getText());
    };
    nameEditor.onEscapeKey = [this] {
        if (cancelCallback)
            cancelCallback();
    };
    addAndMakeVisible (nameEditor);

    confirmButton.setColour (juce::TextButton::buttonColourId, Palette::gold);
    confirmButton.setColour (juce::TextButton::textColourOffId, Palette::bgDark);
    confirmButton.onClick = [this] {
        if (saveCallback)
            saveCallback (nameEditor.getText());
    };
    addAndMakeVisible (confirmButton);

    cancelButton.onClick = [this] {
        if (cancelCallback)
            cancelCallback();
    };
    addAndMakeVisible (cancelButton);
}

void GoldaClipAudioProcessorEditor::SavePresetOverlay::focusInput()
{
    nameEditor.clear();
    nameEditor.grabKeyboardFocus();
}

void GoldaClipAudioProcessorEditor::SavePresetOverlay::paint (juce::Graphics& g)
{
    // Dim backdrop
    g.fillAll (juce::Colours::black.withAlpha (0.62f));

    // Centered modal card
    const auto card = getLocalBounds().withSizeKeepingCentre (340, 146).toFloat();
    g.setColour (Palette::panelBg);
    g.fillRoundedRectangle (card, 10.0f);
    g.setColour (Palette::gold);
    g.drawRoundedRectangle (card, 10.0f, 1.4f);
}

void GoldaClipAudioProcessorEditor::SavePresetOverlay::resized()
{
    auto card = getLocalBounds().withSizeKeepingCentre (340, 146).reduced (18);
    headingLabel.setBounds (card.removeFromTop (26));
    card.removeFromTop (10);
    nameEditor.setBounds (card.removeFromTop (32));
    card.removeFromTop (14);

    auto btnRow = card.removeFromTop (28);
    cancelButton.setBounds (btnRow.removeFromLeft (110));
    confirmButton.setBounds (btnRow.removeFromRight (130));
}

//==============================================================================
// GoldaClipAudioProcessorEditor
//==============================================================================
GoldaClipAudioProcessorEditor::GoldaClipAudioProcessorEditor (GoldaClipAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      presetBar (p.getPresetManager()),
      levelGraph (p.getClipperEngine(), p.getAPVTS()),
      modelKnob (p.getAPVTS()),
      ceilingKnob   (p.getAPVTS(), "ceiling",   "CEILING",   " dB", 1, false, 0.0),
      kneeKnob      (p.getAPVTS(), "knee",      "KNEE",      " dB", 1, false, 0.0),
      transientKnob (p.getAPVTS(), "transient", "TRANSIENT", "%",   0, true,  0.0),
      mixKnob       (p.getAPVTS(), "mix",       "MIX",       "%",   0, false, 100.0),
      inputFader    (p.getAPVTS(), "inputGain",  "INPUT",  true),
      outputFader   (p.getAPVTS(), "outputGain", "OUTPUT", false),
      saveOverlay (
          [this] (const juce::String& name) {
              if (name.trim().isNotEmpty())
              {
                  audioProcessor.getPresetManager().saveUserPreset (name);
                  hideSavePresetOverlay();
              }
          },
          [this] { hideSavePresetOverlay(); })
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (presetBar);
    addAndMakeVisible (levelGraph);
    addAndMakeVisible (modelKnob);
    addAndMakeVisible (ceilingKnob);
    addAndMakeVisible (kneeKnob);
    addAndMakeVisible (transientKnob);
    addAndMakeVisible (mixKnob);
    addAndMakeVisible (inputFader);
    addAndMakeVisible (outputFader);
    addAndMakeVisible (linkButton);
    addAndMakeVisible (deltaButton);

    presetBar.onRequestSavePreset = [this] { showSavePresetOverlay(); };

    linkAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.getAPVTS(), "gainLink", linkButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.getAPVTS(), "delta", deltaButton);

    linkButton.onStateChange = [this] { repaint (ioPanelBounds); };

    addChildComponent (saveOverlay);

    setResizable (true, true);
    setResizeLimits (800, 500, 1280, 780);
    setSize (920, 560);

    startTimerHz (60);
}

GoldaClipAudioProcessorEditor::~GoldaClipAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GoldaClipAudioProcessorEditor::showSavePresetOverlay()
{
    saveOverlay.setBounds (getLocalBounds());
    saveOverlay.setVisible (true);
    saveOverlay.toFront (true);
    saveOverlay.focusInput();
}

void GoldaClipAudioProcessorEditor::hideSavePresetOverlay()
{
    saveOverlay.setVisible (false);
}

void GoldaClipAudioProcessorEditor::timerCallback()
{
    levelGraph.refresh();
    inputFader.setMeterLevelDb (audioProcessor.getClipperEngine().getInputMeterDb());
    outputFader.setMeterLevelDb (audioProcessor.getClipperEngine().getOutputMeterDb());
}

void GoldaClipAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Main obsidian background
    juce::ColourGradient bgGrad (juce::Colour (0xff15171d), 0.0f, 0.0f,
                                 Palette::bgDark, 0.0f, static_cast<float> (getHeight()),
                                 false);
    g.setGradientFill (bgGrad);
    g.fillAll();

    // Header bar background
    const auto headerRect = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (getWidth()), 54.0f);
    g.setColour (Palette::panelBg);
    g.fillRect (headerRect);
    g.setColour (Palette::border);
    g.drawHorizontalLine (54, 0.0f, static_cast<float> (getWidth()));

    // Gold accent stripe along very top edge
    g.setColour (Palette::gold);
    g.fillRect (0.0f, 0.0f, static_cast<float> (getWidth()), 2.0f);

    // Brand Logo: GOLDA CLIP + KAL SOUND
    {
        // Stylized gold waveform badge
        const juce::Rectangle<float> iconRect (16.0f, 13.0f, 28.0f, 28.0f);
        g.setColour (Palette::gold.withAlpha (0.14f));
        g.fillRoundedRectangle (iconRect, 6.0f);
        g.setColour (Palette::gold);
        g.drawRoundedRectangle (iconRect, 6.0f, 1.3f);

        juce::Path wave;
        wave.startNewSubPath (iconRect.getX() + 5.0f, iconRect.getCentreY() + 5.0f);
        wave.lineTo (iconRect.getX() + 10.0f, iconRect.getY() + 8.0f);
        wave.lineTo (iconRect.getRight() - 10.0f, iconRect.getY() + 8.0f);
        wave.lineTo (iconRect.getRight() - 5.0f, iconRect.getCentreY() + 5.0f);
        g.setColour (Palette::goldBright);
        g.strokePath (wave, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

        g.setColour (Palette::clipRed);
        g.drawLine (iconRect.getX() + 7.0f, iconRect.getY() + 8.0f,
                    iconRect.getRight() - 7.0f, iconRect.getY() + 8.0f, 1.6f);

        // Plugin title & company name
        g.setColour (Palette::goldBright);
        g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
        g.drawText ("GOLDA CLIP", 52, 8, 160, 24, juce::Justification::centredLeft, false);

        g.setColour (Palette::textMuted);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText ("KAL SOUND", 53, 31, 140, 14, juce::Justification::centredLeft, false);
    }

    // Elevated card behind the lower knob deck
    if (! mainDeckBounds.isEmpty())
    {
        auto r = mainDeckBounds.toFloat();
        g.setColour (Palette::panelBg);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Palette::border);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }

    // Elevated card behind the right I/O fader console
    if (! ioPanelBounds.isEmpty())
    {
        auto r = ioPanelBounds.toFloat();
        g.setColour (Palette::panelBg);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Palette::border);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);

        // Section label
        g.setColour (Palette::textDim);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText ("GAIN STAGE", r.withHeight (22.0f).translated (0.0f, 4.0f), juce::Justification::centred, false);

        // Draw subtle connecting lines between Input, Link, and Output when Link is active
        if (linkButton.getToggleState())
        {
            const float cy = static_cast<float> (linkButton.getBounds().getCentreY());
            g.setColour (Palette::gold.withAlpha (0.55f));
            g.drawLine (static_cast<float> (inputFader.getRight() - 4), cy,
                        static_cast<float> (linkButton.getX() - 2), cy, 1.5f);
            g.drawLine (static_cast<float> (linkButton.getRight() + 2), cy,
                        static_cast<float> (outputFader.getX() + 4), cy, 1.5f);
        }
    }
}

void GoldaClipAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Header (54 px)
    auto header = area.removeFromTop (54).reduced (16, 12);
    header.removeFromLeft (206); // Reserve space for GOLDA CLIP / KAL SOUND logo

    deltaButton.setBounds (header.removeFromRight (88));
    header.removeFromRight (12);

    const int presetBarW = juce::jlimit (240, 400, header.getWidth());
    presetBar.setBounds (header.removeFromRight (presetBarW));

    // Main body padding
    auto body = area.reduced (14, 12);

    // Right side: I/O Fader + Link Console
    const int ioWidth = juce::jlimit (204, 240, static_cast<int> (body.getWidth() * 0.25f));
    ioPanelBounds = body.removeFromRight (ioWidth);
    body.removeFromRight (12);

    // Left main column: Graph (top) + Knob Deck (bottom)
    const int deckHeight = juce::jlimit (178, 224, static_cast<int> (body.getHeight() * 0.42f));
    mainDeckBounds = body.removeFromBottom (deckHeight);
    body.removeFromBottom (12);
    levelGraph.setBounds (body);

    // Layout 5 knobs evenly inside mainDeckBounds (Model slightly wider for circular labels)
    {
        auto deck = mainDeckBounds.reduced (12, 12);
        const int totalW = deck.getWidth();
        const int modelW = static_cast<int> (totalW * 0.24f);
        const int otherW = (totalW - modelW) / 4;

        modelKnob.setBounds     (deck.removeFromLeft (modelW).reduced (2, 0));
        ceilingKnob.setBounds   (deck.removeFromLeft (otherW).reduced (4, 4));
        kneeKnob.setBounds      (deck.removeFromLeft (otherW).reduced (4, 4));
        transientKnob.setBounds (deck.removeFromLeft (otherW).reduced (4, 4));
        mixKnob.setBounds       (deck.reduced (4, 4));
    }

    // Layout Input fader, Link button, and Output fader inside ioPanelBounds
    {
        auto io = ioPanelBounds.reduced (10, 10);
        io.removeFromTop (18); // Space for "GAIN STAGE" title

        const int linkW = 48;
        const int faderW = (io.getWidth() - linkW - 8) / 2;

        inputFader.setBounds (io.removeFromLeft (faderW));
        auto midCol = io.removeFromLeft (linkW + 8);
        linkButton.setBounds (midCol.withSizeKeepingCentre (linkW, 42));
        outputFader.setBounds (io);
    }

    if (saveOverlay.isVisible())
        saveOverlay.setBounds (getLocalBounds());
}
