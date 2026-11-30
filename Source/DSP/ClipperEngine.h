#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace Golda
{

enum class ClipModel : int
{
    Diode = 0,
    Tube  = 1,
    BJT   = 2,
    XFMR  = 3,
    Tape  = 4
};

struct GraphPoint
{
    float inputPeakDb  = -96.0f;
    float outputPeakDb = -96.0f;
};

class LevelHistoryBuffer
{
public:
    static constexpr size_t kCapacity = 512;

    void reset()
    {
        for (auto& p : buffer)
            p = { -96.0f, -96.0f };
        writeIndex.store (0, std::memory_order_release);
    }

    void push (float inputDb, float outputDb) noexcept
    {
        const auto idx = writeIndex.load (std::memory_order_relaxed);
        buffer[idx & (kCapacity - 1)] = { inputDb, outputDb };
        writeIndex.store (idx + 1, std::memory_order_release);
    }

    // Copies the most recent `count` points in chronological order (oldest -> newest)
    void copyLatest (GraphPoint* dest, size_t count) const noexcept
    {
        const auto endIdx = writeIndex.load (std::memory_order_acquire);
        const size_t n = std::min (count, kCapacity);
        const uint32_t startIdx = endIdx - static_cast<uint32_t> (n);

        for (size_t i = 0; i < n; ++i)
            dest[i] = buffer[(startIdx + static_cast<uint32_t> (i)) & (kCapacity - 1)];
    }

private:
    std::array<GraphPoint, kCapacity> buffer {};
    std::atomic<uint32_t> writeIndex { 0 };
};

class ClipperEngine
{
public:
    struct Parameters
    {
        float inputGainDb  = 0.0f;
        float outputGainDb = 0.0f;
        float ceilingDb    = 0.0f;
        float kneeDb       = 0.0f;
        float transientPct = 0.0f;   // -100 .. +100
        float mixPct       = 100.0f; // 0 .. 100
        ClipModel model    = ClipModel::Diode;
        bool deltaMode     = false;
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        baseSampleRate = std::max (8000.0, sampleRate);
        channels = std::max (1, numChannels);

        // 4x linear-phase FIR oversampling (factor = 2 => 2^2 = 4x) with integer latency
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            static_cast<size_t> (channels),
            2,
            juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
            true,
            true);
        oversampling->initProcessing (static_cast<size_t> (maxBlockSize));

        osSampleRate = baseSampleRate * static_cast<double> (oversampling->getOversamplingFactor());

        constexpr double rampSec = 0.015;
        inputGainSmooth.reset (baseSampleRate, rampSec);
        outputGainSmooth.reset (baseSampleRate, rampSec);
        ceilingSmooth.reset (osSampleRate, rampSec);
        kneeSmooth.reset (osSampleRate, rampSec);
        mixSmooth.reset (osSampleRate, rampSec);
        transientSmooth.reset (osSampleRate, rampSec);
        deltaSmooth.reset (osSampleRate, 0.010);

        // Envelope coefficients at oversampled rate
        fastAttackCoeff  = calcCoeff (0.0005, osSampleRate);
        fastReleaseCoeff = calcCoeff (0.015, osSampleRate);
        slowAttackCoeff  = calcCoeff (0.025, osSampleRate);
        slowReleaseCoeff = calcCoeff (0.080, osSampleRate);

        // 5 Hz DC blocker for nonlinear difference component
        dcBlockCoeff = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 5.0 / osSampleRate));

        // 160 Hz 1-pole LP for XFMR magnetic flux emphasis
        xfmrLpCoeff = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 160.0 / osSampleRate));

        // 15 kHz 1-pole LP for Tape high-frequency self-erasure under drive
        tapeLpCoeff = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 15000.0 / osSampleRate));

        channelStates.assign (static_cast<size_t> (channels), ChannelState {});

        // Emit one graph point every ~10 ms (400 points = 4 seconds history)
        samplesPerGraphPoint = std::max (1, static_cast<int> (std::round (baseSampleRate * 0.010)));
        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        for (auto& st : channelStates)
            st = ChannelState {};

        fastEnv = 0.0f;
        slowEnv = 0.0f;
        graphCounter = 0;
        graphAccInPeak = 0.0f;
        graphAccOutPeak = 0.0f;
        history.reset();

        inputMeterDb.store (-96.0f, std::memory_order_relaxed);
        outputMeterDb.store (-96.0f, std::memory_order_relaxed);
        gainReductionDb.store (0.0f, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept
    {
        if (oversampling == nullptr)
            return 0;
        return static_cast<int> (std::round (oversampling->getLatencyInSamples()));
    }

    void process (juce::AudioBuffer<float>& buffer, const Parameters& params) noexcept
    {
        const int numChannels = std::min (buffer.getNumChannels(), channels);
        const int numSamples  = buffer.getNumSamples();

        if (numChannels <= 0 || numSamples <= 0 || oversampling == nullptr)
            return;

        inputGainSmooth.setTargetValue (juce::Decibels::decibelsToGain (params.inputGainDb));
        outputGainSmooth.setTargetValue (juce::Decibels::decibelsToGain (params.outputGainDb));
        ceilingSmooth.setTargetValue (juce::Decibels::decibelsToGain (params.ceilingDb));
        kneeSmooth.setTargetValue (juce::jlimit (0.0f, 12.0f, params.kneeDb));
        mixSmooth.setTargetValue (juce::jlimit (0.0f, 1.0f, params.mixPct * 0.01f));
        transientSmooth.setTargetValue (juce::jlimit (-1.0f, 1.0f, params.transientPct * 0.01f));
        deltaSmooth.setTargetValue (params.deltaMode ? 1.0f : 0.0f);

        float blockInPeak = 0.0f;
        float blockClippedPeak = 0.0f;

        // 1. Apply Input Gain & capture pre-clip peak for meters and graph
        for (int s = 0; s < numSamples; ++s)
        {
            const float gIn = inputGainSmooth.getNextValue();
            float framePeak = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* data = buffer.getWritePointer (ch);
                data[s] *= gIn;
                framePeak = std::max (framePeak, std::abs (data[s]));
            }

            blockInPeak = std::max (blockInPeak, framePeak);

            // Accumulate into 10ms graph bucket
            graphAccInPeak = std::max (graphAccInPeak, framePeak);

            // Pre-compute expected clipped envelope reference for graph
            const float ceilLin = juce::Decibels::decibelsToGain (params.ceilingDb);
            graphAccOutPeak = std::max (graphAccOutPeak, std::min (framePeak, ceilLin));

            if (++graphCounter >= samplesPerGraphPoint)
            {
                const float inDb  = juce::Decibels::gainToDecibels (graphAccInPeak, -96.0f);
                const float outDb = juce::Decibels::gainToDecibels (graphAccOutPeak, -96.0f);
                history.push (inDb, outDb);
                graphCounter = 0;
                graphAccInPeak = 0.0f;
                graphAccOutPeak = 0.0f;
            }
        }

        // 2. Upsample into oversampled domain (4x)
        juce::dsp::AudioBlock<float> baseBlock (buffer.getArrayOfWritePointers(),
                                                static_cast<size_t> (numChannels),
                                                static_cast<size_t> (numSamples));
        auto osBlock = oversampling->processSamplesUp (baseBlock);

        const size_t osNumSamples = osBlock.getNumSamples();
        const auto model = params.model;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            const float ceilingLin = std::max (1.0e-5f, ceilingSmooth.getNextValue());
            const float invCeiling = 1.0f / ceilingLin;
            const float kneeDb     = kneeSmooth.getNextValue();
            const float kneeStart  = juce::Decibels::decibelsToGain (-kneeDb);
            const float mix        = mixSmooth.getNextValue();
            const float transAmt   = transientSmooth.getNextValue();
            const float deltaAmt   = deltaSmooth.getNextValue();

            // Stereo-linked transient detector
            float linkedAbs = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                linkedAbs = std::max (linkedAbs, std::abs (osBlock.getSample (ch, static_cast<int> (i))));

            float transGain = 1.0f;
            {
                const float cFast = (linkedAbs > fastEnv) ? fastAttackCoeff : fastReleaseCoeff;
                const float cSlow = (linkedAbs > slowEnv) ? slowAttackCoeff : slowReleaseCoeff;
                fastEnv += cFast * (linkedAbs - fastEnv);
                slowEnv += cSlow * (linkedAbs - slowEnv);

                if (std::abs (transAmt) > 1.0e-4f)
                {
                    const float fastDb = juce::Decibels::gainToDecibels (fastEnv + 1.0e-6f, -120.0f);
                    const float slowDb = juce::Decibels::gainToDecibels (slowEnv + 1.0e-6f, -120.0f);
                    const float diffDb = juce::jlimit (0.0f, 18.0f, fastDb - slowDb);
                    const float gainDb = juce::jlimit (-12.0f, 12.0f, transAmt * diffDb * 0.75f);
                    transGain = juce::Decibels::decibelsToGain (gainDb);
                }
            }

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& st = channelStates[static_cast<size_t> (ch)];
                const float sDry = osBlock.getSample (ch, static_cast<int> (i));
                const float sPre = sDry * transGain;

                // Normalize relative to ceiling
                const float u = sPre * invCeiling;
                const float y = applyClipModel (u, kneeStart, model, st);
                const float sRawWet = y * ceilingLin;

                // DC-block ONLY the nonlinear difference so unclipped audio stays bit-exact & phase-linear
                const float nl = sRawWet - sDry;
                const float nlDcBlocked = nl - st.dcPrevIn + dcBlockCoeff * st.dcPrevOut;
                st.dcPrevIn  = nl;
                st.dcPrevOut = nlDcBlocked;

                const float sWet = juce::jlimit (-ceilingLin, ceilingLin, sDry + nlDcBlocked);

                // Phase-coherent parallel Mix in oversampled domain
                const float sMixed = sDry + mix * (sWet - sDry);

                // Track peak after clipping for GR meter
                blockClippedPeak = std::max (blockClippedPeak, std::abs (sMixed));

                // Smooth crossfade to DELTA (exact difference: input - output)
                const float sDelta = sDry - sMixed;
                const float sFinal = sMixed + deltaAmt * (sDelta - sMixed);

                osBlock.setSample (ch, static_cast<int> (i), sFinal);
            }
        }

        // 3. Downsample back to base sample rate
        oversampling->processSamplesDown (baseBlock);

        // 4. Apply Output Gain & measure output peak
        float blockOutPeak = 0.0f;
        for (int s = 0; s < numSamples; ++s)
        {
            const float gOut = outputGainSmooth.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* data = buffer.getWritePointer (ch);
                data[s] *= gOut;
                blockOutPeak = std::max (blockOutPeak, std::abs (data[s]));
            }
        }

        // Update atomic meters
        const float inDb  = juce::Decibels::gainToDecibels (blockInPeak, -96.0f);
        const float outDb = juce::Decibels::gainToDecibels (blockOutPeak, -96.0f);
        const float clippedDb = juce::Decibels::gainToDecibels (blockClippedPeak, -96.0f);
        const float grDb = std::max (0.0f, inDb - clippedDb);

        inputMeterDb.store (inDb, std::memory_order_relaxed);
        outputMeterDb.store (outDb, std::memory_order_relaxed);
        gainReductionDb.store (grDb, std::memory_order_relaxed);
    }

    const LevelHistoryBuffer& getHistory() const noexcept { return history; }
    float getInputMeterDb() const noexcept { return inputMeterDb.load (std::memory_order_relaxed); }
    float getOutputMeterDb() const noexcept { return outputMeterDb.load (std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return gainReductionDb.load (std::memory_order_relaxed); }

private:
    struct ChannelState
    {
        float dcPrevIn  = 0.0f;
        float dcPrevOut = 0.0f;
        float xfmrLp    = 0.0f;
        float tapeLp    = 0.0f;
    };

    static float calcCoeff (double timeSec, double sr) noexcept
    {
        if (timeSec <= 0.0 || sr <= 0.0)
            return 1.0f;
        return static_cast<float> (1.0 - std::exp (-1.0 / (timeSec * sr)));
    }

    template <typename ShapeFn>
    static float softKnee (float x, float k, ShapeFn&& g) noexcept
    {
        const float ax = std::abs (x);
        if (ax <= k)
            return x;

        const float headroom = 1.0f - k;
        if (headroom <= 1.0e-5f)
            return (x >= 0.0f) ? 1.0f : -1.0f;

        const float t = (ax - k) / headroom;
        const float shaped = k + headroom * g (t);
        return (x >= 0.0f) ? shaped : -shaped;
    }

    float applyClipModel (float u, float kneeStart, ClipModel model, ChannelState& st) noexcept
    {
        // Always update filter states smoothly to avoid transients when switching models
        st.xfmrLp += xfmrLpCoeff * (u - st.xfmrLp);
        st.tapeLp += tapeLpCoeff * (u - st.tapeLp);

        switch (model)
        {
            case ClipModel::Diode:
            {
                // Semiconductor diode: crisp exponential knee with subtle positive/negative mismatch
                if (u >= 0.0f)
                {
                    const float k = std::min (kneeStart, 0.96f);
                    return softKnee (u, k, [] (float t) noexcept {
                        return 1.0f - std::exp (-t);
                    });
                }
                else
                {
                    const float k = std::min (kneeStart * 0.97f, 0.935f);
                    return softKnee (u, k, [] (float t) noexcept {
                        return 1.0f - std::exp (-0.92f * t);
                    });
                }
            }

            case ClipModel::Tube:
            {
                // Triode vacuum tube: warm asymmetric 2nd-harmonic saturation
                if (u >= 0.0f)
                {
                    const float k = std::min (kneeStart * 0.88f, 0.86f);
                    return softKnee (u, k, [] (float t) noexcept {
                        return t / (1.0f + t);
                    });
                }
                else
                {
                    const float k = std::min (kneeStart * 0.96f, 0.95f);
                    return softKnee (u, k, [] (float t) noexcept {
                        return std::tanh (t);
                    });
                }
            }

            case ClipModel::BJT:
            {
                // Bipolar junction transistor: tight, punchy symmetric tanh shoulder
                const float k = std::min (kneeStart, 0.985f);
                return softKnee (u, k, [] (float t) noexcept {
                    return std::tanh (t);
                });
            }

            case ClipModel::XFMR:
            {
                // Transformer core: low-frequency magnetic flux emphasis + warm arctan core saturation
                const float k = std::min (kneeStart, 0.90f);
                const float uFlux = u + 0.32f * st.xfmrLp;
                constexpr float halfPi = juce::MathConstants<float>::halfPi;
                constexpr float invHalfPi = 1.0f / halfPi;

                const float yFlux = softKnee (uFlux, k, [uFlux] (float t) noexcept {
                    const float asym = (uFlux >= 0.0f) ? 1.05f : 0.96f;
                    return invHalfPi * std::atan (halfPi * t * asym);
                });

                const float satDiff = yFlux - uFlux;
                return juce::jlimit (-1.0f, 1.0f, u + satDiff);
            }

            case ClipModel::Tape:
            {
                // Analog magnetic tape: smooth algebraic saturation + drive-dependent HF softening
                const float k = std::min (kneeStart, 0.88f);
                const float ySat = softKnee (u, k, [] (float t) noexcept {
                    return t / std::sqrt (1.0f + t * t);
                });

                const float excess = std::max (0.0f, std::abs (u) - k);
                const float hfDamp = juce::jlimit (0.0f, 0.35f, excess * 0.45f);
                const float yTape = ySat + hfDamp * (juce::jlimit (-1.0f, 1.0f, st.tapeLp) - ySat);
                return juce::jlimit (-1.0f, 1.0f, yTape);
            }
        }

        return juce::jlimit (-1.0f, 1.0f, u);
    }

    double baseSampleRate = 44100.0;
    double osSampleRate   = 176400.0;
    int channels          = 2;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outputGainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ceilingSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> kneeSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> transientSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> deltaSmooth;

    float fastAttackCoeff  = 0.1f;
    float fastReleaseCoeff = 0.01f;
    float slowAttackCoeff  = 0.01f;
    float slowReleaseCoeff = 0.005f;
    float fastEnv          = 0.0f;
    float slowEnv          = 0.0f;

    float dcBlockCoeff = 0.999f;
    float xfmrLpCoeff  = 0.01f;
    float tapeLpCoeff  = 0.4f;

    std::vector<ChannelState> channelStates;

    LevelHistoryBuffer history;
    int samplesPerGraphPoint = 441;
    int graphCounter = 0;
    float graphAccInPeak = 0.0f;
    float graphAccOutPeak = 0.0f;

    std::atomic<float> inputMeterDb { -96.0f };
    std::atomic<float> outputMeterDb { -96.0f };
    std::atomic<float> gainReductionDb { 0.0f };
};

} // namespace Golda
