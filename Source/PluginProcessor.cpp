#include "PluginProcessor.h"
#include "PluginEditor.h"

GoldaClipAudioProcessor::GoldaClipAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GoldaClipState", createParameterLayout()),
      presetManager (apvts, [this] (std::function<void()> fn) { runWithStateLoadingGuard (std::move (fn)); })
{
    inputGainParam  = apvts.getRawParameterValue ("inputGain");
    outputGainParam = apvts.getRawParameterValue ("outputGain");
    gainLinkParam   = apvts.getRawParameterValue ("gainLink");
    ceilingParam    = apvts.getRawParameterValue ("ceiling");
    kneeParam       = apvts.getRawParameterValue ("knee");
    transientParam  = apvts.getRawParameterValue ("transient");
    mixParam        = apvts.getRawParameterValue ("mix");
    modelParam      = apvts.getRawParameterValue ("model");
    deltaParam      = apvts.getRawParameterValue ("delta");

    syncLinkBaseline();

    apvts.addParameterListener ("inputGain",  this);
    apvts.addParameterListener ("outputGain", this);
    apvts.addParameterListener ("gainLink",   this);
}

GoldaClipAudioProcessor::~GoldaClipAudioProcessor()
{
    apvts.removeParameterListener ("inputGain",  this);
    apvts.removeParameterListener ("outputGain", this);
    apvts.removeParameterListener ("gainLink",   this);
}

juce::AudioProcessorValueTreeState::ParameterLayout GoldaClipAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "inputGain", 1 },
        "Input",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "outputGain", 1 },
        "Output",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "gainLink", 1 },
        "Link",
        false));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ceiling", 1 },
        "Ceiling",
        juce::NormalisableRange<float> (-24.0f, 0.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "knee", 1 },
        "Knee",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "transient", 1 },
        "Transient",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 },
        "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "model", 1 },
        "Model",
        juce::StringArray { "Diode", "Tube", "BJT", "XFMR", "Tape" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delta", 1 },
        "DELTA",
        false));

    return { params.begin(), params.end() };
}

void GoldaClipAudioProcessor::syncLinkBaseline()
{
    if (inputGainParam != nullptr)
        lastInputDb.store (inputGainParam->load(), std::memory_order_relaxed);
    if (outputGainParam != nullptr)
        lastOutputDb.store (outputGainParam->load(), std::memory_order_relaxed);
}

void GoldaClipAudioProcessor::runWithStateLoadingGuard (std::function<void()> fn)
{
    isLoadingState.store (true, std::memory_order_release);
    if (fn)
        fn();
    syncLinkBaseline();
    isLoadingState.store (false, std::memory_order_release);
}

void GoldaClipAudioProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (isLoadingState.load (std::memory_order_acquire))
        return;

    if (parameterID == "gainLink")
    {
        syncLinkBaseline();
        return;
    }

    const bool linked = gainLinkParam != nullptr && gainLinkParam->load (std::memory_order_relaxed) >= 0.5f;

    if (parameterID == "inputGain")
    {
        const float prevIn = lastInputDb.exchange (newValue, std::memory_order_acq_rel);
        const float delta = newValue - prevIn;

        if (linked && std::abs (delta) > 1.0e-5f && ! isUpdatingLink.exchange (true, std::memory_order_acq_rel))
        {
            if (auto* outParam = apvts.getParameter ("outputGain"))
            {
                const float curOut = lastOutputDb.load (std::memory_order_relaxed);
                const float targetOut = juce::jlimit (-24.0f, 24.0f, curOut - delta);
                lastOutputDb.store (targetOut, std::memory_order_relaxed);
                outParam->setValueNotifyingHost (outParam->convertTo0to1 (targetOut));
            }
            isUpdatingLink.store (false, std::memory_order_release);
        }
    }
    else if (parameterID == "outputGain")
    {
        const float prevOut = lastOutputDb.exchange (newValue, std::memory_order_acq_rel);
        const float delta = newValue - prevOut;

        if (linked && std::abs (delta) > 1.0e-5f && ! isUpdatingLink.exchange (true, std::memory_order_acq_rel))
        {
            if (auto* inParam = apvts.getParameter ("inputGain"))
            {
                const float curIn = lastInputDb.load (std::memory_order_relaxed);
                const float targetIn = juce::jlimit (-24.0f, 24.0f, curIn - delta);
                lastInputDb.store (targetIn, std::memory_order_relaxed);
                inParam->setValueNotifyingHost (inParam->convertTo0to1 (targetIn));
            }
            isUpdatingLink.store (false, std::memory_order_release);
        }
    }
}

void GoldaClipAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numChannels = std::max (getTotalNumInputChannels(), getTotalNumOutputChannels());
    engine.prepare (sampleRate, samplesPerBlock, std::max (1, numChannels));
    setLatencySamples (engine.getLatencySamples());
}

void GoldaClipAudioProcessor::releaseResources()
{
    engine.reset();
}

bool GoldaClipAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == mainOut;
}

void GoldaClipAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    Golda::ClipperEngine::Parameters params;
    params.inputGainDb  = inputGainParam->load (std::memory_order_relaxed);
    params.outputGainDb = outputGainParam->load (std::memory_order_relaxed);
    params.ceilingDb    = ceilingParam->load (std::memory_order_relaxed);
    params.kneeDb       = kneeParam->load (std::memory_order_relaxed);
    params.transientPct = transientParam->load (std::memory_order_relaxed);
    params.mixPct       = mixParam->load (std::memory_order_relaxed);
    params.model        = static_cast<Golda::ClipModel> (
        juce::jlimit (0, 4, static_cast<int> (std::round (modelParam->load (std::memory_order_relaxed)))));
    params.deltaMode    = deltaParam->load (std::memory_order_relaxed) >= 0.5f;

    engine.process (buffer, params);
}

juce::AudioProcessorEditor* GoldaClipAudioProcessor::createEditor()
{
    return new GoldaClipAudioProcessorEditor (*this);
}

void GoldaClipAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GoldaClipAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            runWithStateLoadingGuard ([&] {
                apvts.replaceState (juce::ValueTree::fromXml (*xml));
            });
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoldaClipAudioProcessor();
}
