#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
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
        juce::NormalisableRange<float> (2.0f, 16.0f, 0.1f),
        10.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 },
        "MIX",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        100.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 },
        "BYPASS",
        false));

    return { params.begin(), params.end() };
}

const std::vector<InkrushAudioProcessor::PresetData>& InkrushAudioProcessor::getPresets()
{
    static const std::vector<PresetData> presets = {
        { "CLEAN INK",    15.0f, 16.0f,  85.0f, false },
        { "STREET GRIN",  40.0f, 10.0f, 100.0f, false },
        { "MANIC SHRED",  70.0f,  7.0f, 100.0f, false },
        { "INK OVERLOAD", 95.0f,  4.0f, 100.0f, false }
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
    if (auto* param = apvts.getParameter ("bypass"))
        param->setValueNotifyingHost (p.bypass ? 1.0f : 0.0f);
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

void InkrushAudioProcessor::prepareToPlay (double sampleRate, int)
{
    const int numCh = std::max (2, getTotalNumOutputChannels());
    holdSamples.assign (static_cast<size_t> (numCh), 0.0f);
    ratePhases.assign  (static_cast<size_t> (numCh), 0.0f);
    dcPrevIn.assign    (static_cast<size_t> (numCh), 0.0f);
    dcPrevOut.assign   (static_cast<size_t> (numCh), 0.0f);

    crushSmooth.reset (sampleRate, 0.02);
    bitsSmooth.reset  (sampleRate, 0.02);
    mixSmooth.reset   (sampleRate, 0.02);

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

    // 1. Measure Input Peak/RMS for INT meter (-24 dB to 0 dB)
    float maxInputMag = 0.0f;
    for (int ch = 0; ch < totalNumInputChannels; ++ch)
        maxInputMag = std::max (maxInputMag, buffer.getMagnitude (ch, 0, numSamples));

    const float rawInDb = juce::jlimit (-24.0f, 0.0f, juce::Decibels::gainToDecibels (maxInputMag, -24.0f));
    smoothedInDb = (rawInDb > smoothedInDb)
        ? rawInDb
        : (smoothedInDb * 0.86f + rawInDb * 0.14f);
    inputLevelDb.store (smoothedInDb, std::memory_order_relaxed);

    const bool bypassed = apvts.getRawParameterValue ("bypass")->load() >= 0.5f;
    const float crushTarget = apvts.getRawParameterValue ("crush")->load() / 100.0f;
    const float bitsTarget  = apvts.getRawParameterValue ("bits")->load();
    const float mixTarget   = apvts.getRawParameterValue ("mix")->load() / 100.0f;

    crushSmooth.setTargetValue (crushTarget);
    bitsSmooth.setTargetValue  (bitsTarget);
    mixSmooth.setTargetValue   (mixTarget);

    if (! bypassed)
    {
        const int channelsToProcess = std::min (totalNumOutputChannels, static_cast<int> (holdSamples.size()));

        for (int sample = 0; sample < numSamples; ++sample)
        {
            const float crush = crushSmooth.getNextValue();
            const float bits  = bitsSmooth.getNextValue();
            const float mix   = mixSmooth.getNextValue();

            const float drive     = 1.0f + std::pow (crush, 1.5f) * 20.0f;
            const float foldMix   = juce::jlimit (0.0f, 1.0f, (crush - 0.35f) * 1.45f);
            const float rateStep  = juce::jmax (0.04f, 1.0f - std::pow (crush, 1.8f) * 0.85f);
            const float quantStep = std::pow (2.0f, juce::jlimit (2.0f, 16.0f, bits) - 1.0f);

            for (int ch = 0; ch < channelsToProcess; ++ch)
            {
                auto* channelData = buffer.getWritePointer (ch);
                const float dry = channelData[sample];

                const size_t idx = static_cast<size_t> (ch);
                ratePhases[idx] += rateStep;
                if (ratePhases[idx] >= 1.0f)
                {
                    ratePhases[idx] -= 1.0f;
                    holdSamples[idx] = dry;
                }

                const float held = holdSamples[idx];

                // Asymmetric saturation + wavefolder
                const float bias = 0.12f * crush;
                float sat = std::tanh (held * drive + bias) - std::tanh (bias);
                sat /= std::max (0.45f, std::tanh (drive * 0.45f));

                if (foldMix > 0.001f)
                {
                    const float folded = std::sin (held * (2.2f + drive * 0.5f));
                    sat = sat * (1.0f - foldMix * 0.55f) + folded * (foldMix * 0.65f);
                }

                // Bit quantization
                if (bits < 15.8f)
                    sat = std::round (sat * quantStep) / quantStep;

                // DC Blocker
                const float dcOut = sat - dcPrevIn[idx] + 0.995f * dcPrevOut[idx];
                dcPrevIn[idx]  = sat;
                dcPrevOut[idx] = dcOut;

                const float wet = std::tanh (dcOut * 0.94f);
                channelData[sample] = dry * (1.0f - mix) + wet * mix;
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
