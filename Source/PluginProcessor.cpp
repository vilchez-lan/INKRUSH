#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <cstdint>
#include <algorithm>

InkrushAudioProcessor::InkrushAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#else
    :
#endif
      apvts (*this, nullptr, "INKRUSH_PARAMS", createParameterLayout())
{
}

InkrushAudioProcessor::~InkrushAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout InkrushAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "crush", 1 },
        "CRUSH",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        35.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bits", 1 },
        "BITS",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        30.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 },
        "MIX",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        100.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowpass", 1 },
        "LOW PASS",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bypass", 1 },
        "BYPASS",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f));

    return { params.begin(), params.end() };
}

const std::vector<InkrushAudioProcessor::PresetData>& InkrushAudioProcessor::getPresets()
{
    static const std::vector<PresetData> presets = {
        { "CLEAN INK",    15.0f,  0.0f,  85.0f,  0.0f, 0.0f },
        { "STREET GRIN",  40.0f, 45.0f, 100.0f, 10.0f, 0.0f },
        { "MANIC SHRED",  70.0f, 65.0f, 100.0f, 20.0f, 0.0f },
        { "INK OVERLOAD", 95.0f, 85.0f, 100.0f, 30.0f, 0.0f }
    };
    return presets;
}

void InkrushAudioProcessor::applyPreset (int index)
{
    const auto& presets = getPresets();
    const int count = static_cast<int> (presets.size());
    if (count == 0) return;

    currentPresetIndex = ((index % count) + count) % count;
    const auto& p = presets[static_cast<size_t> (currentPresetIndex)];

    if (auto* param = apvts.getParameter ("crush"))
        param->setValueNotifyingHost (param->convertTo0to1 (p.crush));
    if (auto* param = apvts.getParameter ("bits"))
        param->setValueNotifyingHost (param->convertTo0to1 (p.bits));
    if (auto* param = apvts.getParameter ("mix"))
        param->setValueNotifyingHost (param->convertTo0to1 (p.mix));
    if (auto* param = apvts.getParameter ("lowpass"))
        param->setValueNotifyingHost (param->convertTo0to1 (p.lowpass));
    if (auto* param = apvts.getParameter ("bypass"))
        param->setValueNotifyingHost (param->convertTo0to1 (p.bypass));
}

const juce::String InkrushAudioProcessor::getName() const { return JucePlugin_Name; }
bool InkrushAudioProcessor::acceptsMidi() const { return false; }
bool InkrushAudioProcessor::producesMidi() const { return false; }
bool InkrushAudioProcessor::isMidiEffect() const { return false; }
double InkrushAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int InkrushAudioProcessor::getNumPrograms() { return static_cast<int> (getPresets().size()); }
int InkrushAudioProcessor::getCurrentProgram() { return currentPresetIndex; }
void InkrushAudioProcessor::setCurrentProgram (int index) { applyPreset (index); }
const juce::String InkrushAudioProcessor::getProgramName (int index)
{
    const auto& presets = getPresets();
    if (juce::isPositiveAndBelow (index, static_cast<int> (presets.size())))
        return presets[static_cast<size_t> (index)].name;
    return {};
}
void InkrushAudioProcessor::changeProgramName (int, const juce::String&) {}

float InkrushAudioProcessor::nextUniformBipolar() noexcept
{
    ditherSeed ^= ditherSeed << 13;
    ditherSeed ^= ditherSeed >> 17;
    ditherSeed ^= ditherSeed << 5;
    const float unit = static_cast<float> (ditherSeed >> 8) * (1.0f / 16777216.0f);
    return unit - 0.5f;
}

void InkrushAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;

    const int numCh = std::max (2, getTotalNumOutputChannels());
    holdSamples.assign     (static_cast<size_t> (numCh), 0.0f);
    prevHoldSamples.assign (static_cast<size_t> (numCh), 0.0f);
    ratePhases.assign      (static_cast<size_t> (numCh), 0.0f);
    lpStates.assign        (static_cast<size_t> (numCh), 0.0f);
    dcPrevIn.assign        (static_cast<size_t> (numCh), 0.0f);
    dcPrevOut.assign       (static_cast<size_t> (numCh), 0.0f);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (1, samplesPerBlock));
    spec.numChannels      = static_cast<juce::uint32> (numCh);

    userLowPassFilter.prepare (spec);
    userLowPassFilter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    userLowPassFilter.setResonance (0.70710678f); // 12 dB/oct Butterworth
    userLowPassFilter.setCutoffFrequency (std::min (20000.0f, static_cast<float> (currentSampleRate * 0.48)));
    userLowPassFilter.reset();

    const float initCrush   = apvts.getRawParameterValue ("crush")->load() / 100.0f;
    const float initBits    = apvts.getRawParameterValue ("bits")->load() / 100.0f;
    const float initMix     = apvts.getRawParameterValue ("mix")->load() / 100.0f;
    const float initLowPass = apvts.getRawParameterValue ("lowpass")->load() / 100.0f;
    const float initBypass  = (apvts.getRawParameterValue ("bypass")->load() >= 80.0f) ? 1.0f : 0.0f;

    crushSmooth.reset   (currentSampleRate, 0.020); // 20 ms
    bitsSmooth.reset    (currentSampleRate, 0.020); // 20 ms
    mixSmooth.reset     (currentSampleRate, 0.020); // 20 ms
    lowPassSmooth.reset (currentSampleRate, 0.020); // 20 ms
    bypassSmooth.reset  (currentSampleRate, 0.015); // 15 ms crossfade

    crushSmooth.setCurrentAndTargetValue   (initCrush);
    bitsSmooth.setCurrentAndTargetValue    (initBits);
    mixSmooth.setCurrentAndTargetValue     (initMix);
    lowPassSmooth.setCurrentAndTargetValue (initLowPass);
    bypassSmooth.setCurrentAndTargetValue  (initBypass);

    smoothedInDb  = -24.0f;
    smoothedOutDb = -24.0f;
    inputLevelDb.store  (-24.0f, std::memory_order_relaxed);
    outputLevelDb.store (-24.0f, std::memory_order_relaxed);
}

void InkrushAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool InkrushAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
}
#endif

void InkrushAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples             = buffer.getNumSamples();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, numSamples);

    if (numSamples == 0 || totalNumInputChannels == 0)
        return;

    // 1. Measure Input Peak for INT meter (-24 dB to 0 dB)
    float maxInputMag = 0.0f;
    for (int ch = 0; ch < totalNumInputChannels; ++ch)
        maxInputMag = std::max (maxInputMag, buffer.getMagnitude (ch, 0, numSamples));

    const float rawInDb = juce::jlimit (-24.0f, 0.0f, juce::Decibels::gainToDecibels (maxInputMag, -24.0f));
    smoothedInDb = (rawInDb > smoothedInDb)
        ? rawInDb
        : (smoothedInDb * 0.86f + rawInDb * 0.14f);
    inputLevelDb.store (smoothedInDb, std::memory_order_relaxed);

    // BYPASS activo al llevar la perilla al extremo derecho (>= 80% a 100%)
    const bool bypassed       = apvts.getRawParameterValue ("bypass")->load() >= 80.0f;
    const float crushTarget   = apvts.getRawParameterValue ("crush")->load() / 100.0f;
    const float bitsTarget    = apvts.getRawParameterValue ("bits")->load() / 100.0f;
    const float mixTarget     = apvts.getRawParameterValue ("mix")->load() / 100.0f;
    const float lowPassTarget = apvts.getRawParameterValue ("lowpass")->load() / 100.0f;

    crushSmooth.setTargetValue   (crushTarget);
    bitsSmooth.setTargetValue    (bitsTarget);
    mixSmooth.setTargetValue     (mixTarget);
    lowPassSmooth.setTargetValue (lowPassTarget);
    bypassSmooth.setTargetValue  (bypassed ? 1.0f : 0.0f);

    if (bypassed && ! bypassSmooth.isSmoothing())
    {
        // Audio 100% limpio (dry) una vez completado el crossfade de 15 ms
        crushSmooth.skip   (numSamples);
        bitsSmooth.skip    (numSamples);
        mixSmooth.skip     (numSamples);
        lowPassSmooth.skip (numSamples);
    }
    else
    {
        const int channelsToProcess = std::min (totalNumOutputChannels, static_cast<int> (holdSamples.size()));
        const float maxSafeCutoff   = static_cast<float> (currentSampleRate * 0.48);

        for (int sample = 0; sample < numSamples; ++sample)
        {
            const float crush       = crushSmooth.getNextValue();
            const float bitsAmount  = bitsSmooth.getNextValue();   // 0.0 = 24-bit limpio, 1.0 = 1-bit max
            const float mix         = mixSmooth.getNextValue();
            const float lpAmount    = lowPassSmooth.getNextValue(); // 0.0 = 20kHz, 1.0 = 250Hz
            const float bypassBlend = bypassSmooth.getNextValue();

            const float drive     = 1.0f + std::pow (crush, 1.45f) * 14.0f;
            const float foldMix   = juce::jlimit (0.0f, 1.0f, (crush - 0.40f) * 1.35f);
            const float rateStep  = juce::jmax (0.045f, 1.0f - std::pow (crush, 1.75f) * 0.88f);

            // Curva musical de 24-bit (0%) hasta 1-bit (100%)
            const float effectiveBits = 24.0f * std::pow (1.0f / 24.0f, juce::jlimit (0.0f, 1.0f, bitsAmount));
            const float quantStep     = std::pow (2.0f, juce::jlimit (1.0f, 24.0f, effectiveBits) - 1.0f);

            // Filtro One-Pole Low-Pass dinamico post-crusher segun la frecuencia de muestreo efectiva
            const double effectiveSr = currentSampleRate * static_cast<double> (rateStep);
            const float lpCutoffHz   = juce::jlimit (950.0f,
                                                     static_cast<float> (currentSampleRate * 0.45),
                                                     static_cast<float> (effectiveSr * 0.42 + 1200.0));
            const float lpCoeff      = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * lpCutoffHz
                                                        / static_cast<float> (currentSampleRate));

            // Filtro Low-Pass musical de 12 dB/oct controlado por la perilla LOW PASS (20000 Hz -> 250 Hz)
            const float userCutoff = juce::jmin (maxSafeCutoff,
                                                 20000.0f * std::pow (250.0f / 20000.0f, juce::jlimit (0.0f, 1.0f, lpAmount)));
            userLowPassFilter.setCutoffFrequency (userCutoff);

            const float normGain = 1.0f / std::max (0.48f, std::tanh (drive * 0.48f));

            for (int ch = 0; ch < channelsToProcess; ++ch)
            {
                auto* channelData = buffer.getWritePointer (ch);
                const float dry   = channelData[sample];
                const size_t idx  = static_cast<size_t> (ch);

                // Downsampler: Sample & Hold combinado con interpolacion lineal suave
                ratePhases[idx] += rateStep;
                if (ratePhases[idx] >= 1.0f)
                {
                    ratePhases[idx]     -= 1.0f;
                    prevHoldSamples[idx] = holdSamples[idx];
                    holdSamples[idx]     = dry;
                }

                const float frac         = juce::jlimit (0.0f, 1.0f, ratePhases[idx]);
                const float interpSample = prevHoldSamples[idx] + (holdSamples[idx] - prevHoldSamples[idx]) * frac;
                const float interpWeight = (1.0f - rateStep) * 0.35f;
                const float downsampled  = holdSamples[idx] * (1.0f - interpWeight) + interpSample * interpWeight;

                // Saturacion armonica asimetrica (tanh) + wavefolder musical con compensacion de ganancia
                const float bias = 0.09f * crush;
                float sat = (std::tanh (downsampled * drive + bias) - std::tanh (bias)) * normGain;

                if (foldMix > 0.001f)
                {
                    const float folded = std::sin (downsampled * (2.0f + drive * 0.42f));
                    sat = sat * (1.0f - foldMix * 0.48f) + folded * (foldMix * 0.52f);
                }

                // Bitcrusher (0% = 24-bit limpio sin alteracion; >0% reduce hasta 1-bit con TPDF dither y tanh calido)
                if (bitsAmount > 0.002f)
                {
                    const float tpdf       = nextUniformBipolar() + nextUniformBipolar();
                    const float ditherGate = juce::jlimit (0.0f, 1.0f, std::abs (sat) * 80.0f);
                    const float ditherAmp  = (0.55f / quantStep) * ditherGate;

                    const float preQuant = sat + tpdf * ditherAmp;
                    const float crushed  = std::round (preQuant * quantStep) / quantStep;

                    const float bitDrive = 1.0f + bitsAmount * 0.55f;
                    sat = std::tanh (crushed * bitDrive) / std::tanh (bitDrive);
                }

                // Suavizado One-Pole Low-Pass post-crusher para domar agudos metalicos excesivos
                lpStates[idx] += lpCoeff * (sat - lpStates[idx]);
                const float filtered = lpStates[idx];

                // DC Blocker
                const float dcOut = filtered - dcPrevIn[idx] + 0.995f * dcPrevOut[idx];
                dcPrevIn[idx]  = filtered;
                dcPrevOut[idx] = dcOut;

                // Etapa final musical + Mix Dry/Wet + Filtro Low-Pass 12 dB/oct + Crossfade de Bypass 15 ms
                const float wet      = std::tanh (dcOut * 1.08f) / std::tanh (1.08f);
                const float mixed    = dry * (1.0f - mix) + wet * mix;
                float lpSignal       = userLowPassFilter.processSample (ch, mixed);
                if (lpAmount <= 0.001f)
                    lpSignal = mixed;
                channelData[sample]  = lpSignal * (1.0f - bypassBlend) + dry * bypassBlend;
            }
        }
    }

    // 2. Measure Output Peak for OUT meter (-24 dB to 0 dB)
    float maxOutputMag = 0.0f;
    for (int ch = 0; ch < totalNumOutputChannels; ++ch)
        maxOutputMag = std::max (maxOutputMag, buffer.getMagnitude (ch, 0, numSamples));

    const float rawOutDb = juce::jlimit (-24.0f, 0.0f, juce::Decibels::gainToDecibels (maxOutputMag, -24.0f));
    smoothedOutDb = (rawOutDb > smoothedOutDb)
        ? rawOutDb
        : (smoothedOutDb * 0.86f + rawOutDb * 0.14f);
    outputLevelDb.store (smoothedOutDb, std::memory_order_relaxed);
}

bool InkrushAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* InkrushAudioProcessor::createEditor()
{
    return new InkrushAudioProcessorEditor (*this);
}

void InkrushAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void InkrushAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new InkrushAudioProcessor();
}
