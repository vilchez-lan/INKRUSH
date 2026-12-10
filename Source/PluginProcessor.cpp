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
    getUserPresetsDirectory().createDirectory();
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
        juce::ParameterID { "highpass", 1 },
        "HIGH PASS",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "feedback", 1 },
        "FEEDBACK",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        0.0f));

    return { params.begin(), params.end() };
}

const std::vector<InkrushAudioProcessor::PresetData>& InkrushAudioProcessor::getPresets()
{
    static const std::vector<PresetData> presets = {
        { "CLEAN INK",       0.0f,  0.0f, 100.0f,  0.0f,  0.0f,  0.0f },
        { "12-BIT SAMPLER", 28.0f, 48.0f, 100.0f, 18.0f,  5.0f,  0.0f },
        { "LO-FI VOCAL",    22.0f, 42.0f,  85.0f, 25.0f, 12.0f, 12.0f },
        { "NOISY 8-BIT",    52.0f, 68.0f, 100.0f, 15.0f,  8.0f, 28.0f },
        { "INK OVERLOAD",   88.0f, 85.0f, 100.0f, 10.0f,  0.0f, 58.0f }
    };
    return presets;
}

juce::File InkrushAudioProcessor::getUserPresetsDirectory() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Birchez/INKRUSH/Presets");
}

juce::Array<juce::File> InkrushAudioProcessor::getUserPresetFiles() const
{
    auto dir = getUserPresetsDirectory();
    if (! dir.exists())
        dir.createDirectory();

    auto files = dir.findChildFiles (juce::File::findFiles, false, "*.xml");
    files.sort();
    return files;
}

bool InkrushAudioProcessor::saveUserPreset (const juce::String& name)
{
    const juce::String trimmed = name.trim();
    if (trimmed.isEmpty())
        return false;

    auto dir = getUserPresetsDirectory();
    if (! dir.exists() && ! dir.createDirectory())
        return false;

    const juce::String safeName = juce::File::createLegalFileName (trimmed).trim();
    if (safeName.isEmpty())
        return false;

    const juce::File targetFile = dir.getChildFile (safeName + ".xml");
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr)
        return false;

    xml->setAttribute ("presetName", trimmed);

    if (! xml->writeTo (targetFile))
        return false;

    const auto factoryCount = static_cast<int> (getPresets().size());
    const auto userFiles = getUserPresetFiles();
    const int userIdx = userFiles.indexOf (targetFile);

    currentPresetIndex   = (userIdx >= 0) ? (factoryCount + userIdx) : -1;
    activePresetName     = trimmed;
    activeUserPresetFile = targetFile;
    return true;
}

bool InkrushAudioProcessor::loadUserPreset (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (file));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    const juce::String storedName = xml->getStringAttribute ("presetName", file.getFileNameWithoutExtension());
    xml->removeAttribute ("presetName");

    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    const auto factoryCount = static_cast<int> (getPresets().size());
    const auto userFiles = getUserPresetFiles();
    const int userIdx = userFiles.indexOf (file);

    currentPresetIndex   = (userIdx >= 0) ? (factoryCount + userIdx) : -1;
    activePresetName     = storedName.isNotEmpty() ? storedName : file.getFileNameWithoutExtension();
    activeUserPresetFile = file;
    return true;
}

bool InkrushAudioProcessor::deleteUserPreset (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    const bool wasActive = (activeUserPresetFile == file);
    if (! file.deleteFile())
        return false;

    if (wasActive)
    {
        currentPresetIndex   = -1;
        activePresetName     = "CUSTOM";
        activeUserPresetFile = juce::File();
    }
    else if (activeUserPresetFile.existsAsFile())
    {
        const auto factoryCount = static_cast<int> (getPresets().size());
        const auto userFiles = getUserPresetFiles();
        const int userIdx = userFiles.indexOf (activeUserPresetFile);
        currentPresetIndex = (userIdx >= 0) ? (factoryCount + userIdx) : -1;
    }

    return true;
}

void InkrushAudioProcessor::applyPreset (int index)
{
    const auto& factoryPresets = getPresets();
    const int factoryCount = static_cast<int> (factoryPresets.size());
    const auto userFiles = getUserPresetFiles();
    const int totalCount = factoryCount + userFiles.size();

    if (totalCount == 0)
        return;

    const int wrappedIndex = ((index % totalCount) + totalCount) % totalCount;

    if (wrappedIndex < factoryCount)
    {
        currentPresetIndex   = wrappedIndex;
        const auto& p        = factoryPresets[static_cast<size_t> (wrappedIndex)];
        activePresetName     = p.name;
        activeUserPresetFile = juce::File();

        if (auto* param = apvts.getParameter ("crush"))
            param->setValueNotifyingHost (param->convertTo0to1 (p.crush));
        if (auto* param = apvts.getParameter ("bits"))
            param->setValueNotifyingHost (param->convertTo0to1 (p.bits));
        if (auto* param = apvts.getParameter ("mix"))
            param->setValueNotifyingHost (param->convertTo0to1 (p.mix));
        if (auto* param = apvts.getParameter ("lowpass"))
            param->setValueNotifyingHost (param->convertTo0to1 (p.lowpass));
        if (auto* param = apvts.getParameter ("highpass"))
            param->setValueNotifyingHost (param->convertTo0to1 (p.highpass));
        if (auto* param = apvts.getParameter ("feedback"))
            param->setValueNotifyingHost (param->convertTo0to1 (p.feedback));
    }
    else
    {
        const int userIdx = wrappedIndex - factoryCount;
        if (juce::isPositiveAndBelow (userIdx, userFiles.size()))
            loadUserPreset (userFiles.getReference (userIdx));
    }
}

void InkrushAudioProcessor::stepPreset (int delta)
{
    const int factoryCount = static_cast<int> (getPresets().size());
    const int totalCount   = factoryCount + getUserPresetFiles().size();
    if (totalCount == 0)
        return;

    if (currentPresetIndex < 0)
    {
        applyPreset (delta >= 0 ? 0 : (totalCount - 1));
        return;
    }

    applyPreset (currentPresetIndex + delta);
}

const juce::String InkrushAudioProcessor::getName() const { return JucePlugin_Name; }
bool InkrushAudioProcessor::acceptsMidi() const { return false; }
bool InkrushAudioProcessor::producesMidi() const { return false; }
bool InkrushAudioProcessor::isMidiEffect() const { return false; }
double InkrushAudioProcessor::getTailLengthSeconds() const { return 0.15; }

int InkrushAudioProcessor::getNumPrograms() { return static_cast<int> (getPresets().size()); }
int InkrushAudioProcessor::getCurrentProgram() { return juce::jmax (0, currentPresetIndex); }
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
    holdSamples.assign    (static_cast<size_t> (numCh), 0.0f);
    prevAdcSamples.assign (static_cast<size_t> (numCh), 0.0f);
    ratePhases.assign     (static_cast<size_t> (numCh), 0.0f);
    dcPrevIn.assign       (static_cast<size_t> (numCh), 0.0f);
    dcPrevOut.assign      (static_cast<size_t> (numCh), 0.0f);

    // Pre-allocate 30 ms circular delay buffer for Comb/Feedback resonator (zero allocations in processBlock)
    feedbackBufferSize = std::max (64, static_cast<int> (std::ceil (currentSampleRate * 0.030)) + 4);
    feedbackDelayBuffer.assign (static_cast<size_t> (numCh * feedbackBufferSize), 0.0f);
    feedbackWriteIndex = 0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (1, samplesPerBlock));
    spec.numChannels      = static_cast<juce::uint32> (numCh);

    const float maxSafeCutoff = static_cast<float> (currentSampleRate * 0.46);

    adcAntiAliasFilter.prepare (spec);
    adcAntiAliasFilter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    adcAntiAliasFilter.setResonance (0.70710678f);
    adcAntiAliasFilter.setCutoffFrequency (maxSafeCutoff);
    adcAntiAliasFilter.reset();

    dacReconstructionFilter.prepare (spec);
    dacReconstructionFilter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    dacReconstructionFilter.setResonance (0.68f);
    dacReconstructionFilter.setCutoffFrequency (maxSafeCutoff);
    dacReconstructionFilter.reset();

    userLowPassFilter.prepare (spec);
    userLowPassFilter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    userLowPassFilter.setResonance (0.70710678f); // 12 dB/oct Butterworth
    userLowPassFilter.setCutoffFrequency (std::min (20000.0f, static_cast<float> (currentSampleRate * 0.48)));
    userLowPassFilter.reset();

    userHighPassFilter.prepare (spec);
    userHighPassFilter.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    userHighPassFilter.setResonance (0.70710678f); // 12 dB/oct Butterworth
    userHighPassFilter.setCutoffFrequency (20.0f);
    userHighPassFilter.reset();

    const float initCrush    = apvts.getRawParameterValue ("crush")->load() / 100.0f;
    const float initBits     = apvts.getRawParameterValue ("bits")->load() / 100.0f;
    const float initMix      = apvts.getRawParameterValue ("mix")->load() / 100.0f;
    const float initLowPass  = apvts.getRawParameterValue ("lowpass")->load() / 100.0f;
    const float initHighPass = apvts.getRawParameterValue ("highpass")->load() / 100.0f;
    const float initFeedback = apvts.getRawParameterValue ("feedback")->load() / 100.0f;

    crushSmooth.reset    (currentSampleRate, 0.020); // 20 ms
    bitsSmooth.reset     (currentSampleRate, 0.020); // 20 ms
    mixSmooth.reset      (currentSampleRate, 0.020); // 20 ms
    lowPassSmooth.reset  (currentSampleRate, 0.020); // 20 ms
    highPassSmooth.reset (currentSampleRate, 0.020); // 20 ms
    feedbackSmooth.reset (currentSampleRate, 0.020); // 20 ms

    crushSmooth.setCurrentAndTargetValue    (initCrush);
    bitsSmooth.setCurrentAndTargetValue     (initBits);
    mixSmooth.setCurrentAndTargetValue      (initMix);
    lowPassSmooth.setCurrentAndTargetValue  (initLowPass);
    highPassSmooth.setCurrentAndTargetValue (initHighPass);
    feedbackSmooth.setCurrentAndTargetValue (initFeedback);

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

    const float crushTarget    = apvts.getRawParameterValue ("crush")->load() / 100.0f;
    const float bitsTarget     = apvts.getRawParameterValue ("bits")->load() / 100.0f;
    const float mixTarget      = apvts.getRawParameterValue ("mix")->load() / 100.0f;
    const float lowPassTarget  = apvts.getRawParameterValue ("lowpass")->load() / 100.0f;
    const float highPassTarget = apvts.getRawParameterValue ("highpass")->load() / 100.0f;
    const float feedbackTarget = apvts.getRawParameterValue ("feedback")->load() / 100.0f;

    crushSmooth.setTargetValue    (crushTarget);
    bitsSmooth.setTargetValue     (bitsTarget);
    mixSmooth.setTargetValue      (mixTarget);
    lowPassSmooth.setTargetValue  (lowPassTarget);
    highPassSmooth.setTargetValue (highPassTarget);
    feedbackSmooth.setTargetValue (feedbackTarget);

    const int channelsToProcess = std::min (totalNumOutputChannels, static_cast<int> (holdSamples.size()));
    const float maxSafeCutoff   = static_cast<float> (currentSampleRate * 0.46);
    const float maxUserCutoff   = static_cast<float> (currentSampleRate * 0.48);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float crush      = crushSmooth.getNextValue();    // 0.0 = 48kHz limpio, 1.0 = 800Hz destructivo
        const float bitsAmount = bitsSmooth.getNextValue();     // 0.0 = 24-bit limpio, 1.0 = 2-bit max
        const float mix        = mixSmooth.getNextValue();
        const float lpAmount   = lowPassSmooth.getNextValue();  // 0.0 = 20kHz, 1.0 = 250Hz
        const float hpAmount   = highPassSmooth.getNextValue(); // 0.0 = 20Hz, 1.0 = 4500Hz
        const float fbAmount   = feedbackSmooth.getNextValue(); // 0.0 = off, 1.0 = 0.82 comb resonator

        // Frecuencia de muestreo objetivo (48000 Hz -> 800 Hz exponencial)
        const float clampedCrush     = juce::jlimit (0.0f, 1.0f, crush);
        const float targetSampleRate = 48000.0f * std::pow (800.0f / 48000.0f, clampedCrush);
        const float rateStep         = (clampedCrush <= 0.002f)
            ? 1.0f
            : juce::jlimit (0.004f, 1.0f, targetSampleRate / static_cast<float> (currentSampleRate));

        // 1) ADC Anti-Aliasing Filter (corte = targetSampleRate * 0.45f)
        const float adcCutoff = juce::jlimit (360.0f, maxSafeCutoff, targetSampleRate * 0.45f);
        adcAntiAliasFilter.setCutoffFrequency (adcCutoff);

        // 2) DAC Reconstruction Filter (suaviza escalones de S&H y bits para un tono grueso y redondo)
        const float dacCutoff = juce::jlimit (420.0f, maxSafeCutoff, targetSampleRate * 0.48f);
        dacReconstructionFilter.setCutoffFrequency (dacCutoff);

        // 3) Curva musical de bits (24-bit a 0% -> ~12-bit a 48% -> ~8-bit a 68% -> 2-bit a 100%)
        const float clampedBits   = juce::jlimit (0.0f, 1.0f, bitsAmount);
        const float effectiveBits = 24.0f - std::pow (clampedBits, 0.88f) * 22.0f;
        const float quantStep     = std::pow (2.0f, juce::jlimit (2.0f, 24.0f, effectiveBits) - 1.0f);

        // Caracter calido de saturacion vintage del sampler (progresivo segun crush)
        const float drive    = 1.0f + std::pow (clampedCrush, 1.55f) * 8.5f;
        const float normGain = 1.0f / std::max (0.50f, std::tanh (drive * 0.50f));
        const float foldMix  = juce::jlimit (0.0f, 1.0f, (clampedCrush - 0.50f) * 1.15f);

        // Parametros de Comb/Feedback Resonator (~12 ms modulado sutilmente por crush, ganancia 0.0 -> 0.82)
        const float clampedFeedback = juce::jlimit (0.0f, 1.0f, fbAmount);
        const float fbGain          = clampedFeedback * 0.82f;
        const float delayMs         = 12.0f - clampedCrush * 4.2f;
        const float delaySamples    = (feedbackBufferSize > 2)
            ? juce::jlimit (1.0f, static_cast<float> (feedbackBufferSize - 2),
                            delayMs * 0.001f * static_cast<float> (currentSampleRate))
            : 1.0f;

        // Filtros Low-Pass (20000 Hz -> 250 Hz) y High-Pass (20 Hz -> 4500 Hz) de 12 dB/oct
        const float userLpCutoff = juce::jmin (maxUserCutoff,
                                               20000.0f * std::pow (250.0f / 20000.0f, juce::jlimit (0.0f, 1.0f, lpAmount)));
        const float userHpCutoff = juce::jmin (maxUserCutoff,
                                               20.0f * std::pow (4500.0f / 20.0f, juce::jlimit (0.0f, 1.0f, hpAmount)));
        userLowPassFilter.setCutoffFrequency  (userLpCutoff);
        userHighPassFilter.setCutoffFrequency (userHpCutoff);

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            auto* channelData = buffer.getWritePointer (ch);
            const float dry   = channelData[sample];
            const size_t idx  = static_cast<size_t> (ch);

            // Etapa A: ADC Anti-Aliasing Filter previo al Sample & Hold
            float adcOut = adcAntiAliasFilter.processSample (ch, dry);
            if (clampedCrush <= 0.002f)
                adcOut = dry;

            // Etapa B: Sample & Hold fraccional de precision
            float downsampled = adcOut;
            if (rateStep < 0.9999f)
            {
                ratePhases[idx] += rateStep;
                if (ratePhases[idx] >= 1.0f)
                {
                    ratePhases[idx] -= 1.0f;
                    const float overshoot = juce::jlimit (0.0f, 1.0f, ratePhases[idx] / juce::jmax (1e-5f, rateStep));
                    holdSamples[idx] = adcOut + (prevAdcSamples[idx] - adcOut) * overshoot;
                }
                downsampled = holdSamples[idx];
            }
            else
            {
                ratePhases[idx]  = 0.0f;
                holdSamples[idx] = adcOut;
            }
            prevAdcSamples[idx] = adcOut;

            // Saturacion armonica calida del sampler + wavefolder sutil en extremos de crush
            float signal = downsampled;
            if (clampedCrush > 0.002f)
            {
                const float bias = 0.06f * clampedCrush;
                float sat = (std::tanh (downsampled * drive + bias) - std::tanh (bias)) * normGain;

                if (foldMix > 0.001f)
                {
                    const float folded = std::sin (downsampled * (2.0f + drive * 0.38f));
                    sat = sat * (1.0f - foldMix * 0.42f) + folded * (foldMix * 0.45f);
                }

                const float satBlend = juce::jlimit (0.0f, 1.0f, clampedCrush * 8.0f);
                signal = downsampled * (1.0f - satBlend) + sat * satBlend;
            }

            // Etapa C: Cuantizacion de bits con Dither triangular (TPDF) calibrado al paso LSB
            if (clampedBits > 0.002f)
            {
                const float tpdf       = nextUniformBipolar() + nextUniformBipolar();
                const float ditherGate = juce::jlimit (0.0f, 1.0f, std::abs (signal) * 4000.0f);
                const float ditherAmp  = (0.85f / quantStep) * ditherGate;

                const float dithered = signal + tpdf * ditherAmp;
                const float crushed  = std::round (dithered * quantStep) / quantStep;

                const float bitBlend = juce::jlimit (0.0f, 1.0f, clampedBits * 10.0f);
                signal = signal * (1.0f - bitBlend) + crushed * bitBlend;
            }

            // Etapa D: DAC Reconstruction Filter para suavizar bordes digitales de S&H y bits
            float dacOut = dacReconstructionFilter.processSample (ch, signal);
            if (clampedCrush <= 0.002f && clampedBits <= 0.002f)
                dacOut = signal;

            // DC Blocker
            const float dcOut = dacOut - dcPrevIn[idx] + 0.995f * dcPrevOut[idx];
            dcPrevIn[idx]  = dacOut;
            dcPrevOut[idx] = dcOut;

            // Etapa E: Stereo Feedback / Comb Resonator (~12 ms, tanh-saturated loop)
            float combOut = dcOut;
            if (feedbackBufferSize > 2)
            {
                float* chBuf = feedbackDelayBuffer.data() + idx * static_cast<size_t> (feedbackBufferSize);
                float readPos = static_cast<float> (feedbackWriteIndex) - delaySamples;
                if (readPos < 0.0f)
                    readPos += static_cast<float> (feedbackBufferSize);

                const int idx0 = static_cast<int> (readPos) % feedbackBufferSize;
                const int idx1 = (idx0 + 1) % feedbackBufferSize;
                const float frac = readPos - std::floor (readPos);
                const float delayed = chBuf[idx0] + (chBuf[idx1] - chBuf[idx0]) * frac;

                const float fbSample = std::tanh (dcOut + delayed * fbGain);
                chBuf[feedbackWriteIndex] = (clampedFeedback > 0.001f) ? fbSample : 0.0f;

                if (clampedFeedback > 0.001f)
                {
                    const float fbBlend = juce::jlimit (0.0f, 1.0f, clampedFeedback * 8.0f);
                    combOut = dcOut * (1.0f - fbBlend) + fbSample * fbBlend;
                }
            }

            // Etapa F: Mix Dry/Wet + Filtros Low-Pass y High-Pass de 12 dB/oct
            const bool isDryClean = (clampedCrush <= 0.002f && clampedBits <= 0.002f && clampedFeedback <= 0.001f);
            const float wet   = isDryClean
                ? dry
                : (std::tanh (combOut * 1.04f) / std::tanh (1.04f));
            const float mixed = dry * (1.0f - mix) + wet * mix;

            float lpSignal = userLowPassFilter.processSample (ch, mixed);
            if (lpAmount <= 0.001f)
                lpSignal = mixed;

            float hpSignal = userHighPassFilter.processSample (ch, lpSignal);
            if (hpAmount <= 0.001f)
                hpSignal = lpSignal;

            channelData[sample] = hpSignal;
        }

        if (feedbackBufferSize > 2)
            feedbackWriteIndex = (feedbackWriteIndex + 1) % feedbackBufferSize;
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
    if (xml != nullptr)
    {
        xml->setAttribute ("activePresetName", activePresetName);
        xml->setAttribute ("currentPresetIndex", currentPresetIndex);
        xml->setAttribute ("editorWidth", lastEditorWidth);
        xml->setAttribute ("editorHeight", lastEditorHeight);
        copyXmlToBinary (*xml, destData);
    }
}

void InkrushAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        activePresetName   = xmlState->getStringAttribute ("activePresetName", "PRESET");
        currentPresetIndex = xmlState->getIntAttribute ("currentPresetIndex", -1);
        lastEditorWidth    = juce::jlimit (500, 1600, xmlState->getIntAttribute ("editorWidth", lastEditorWidth));
        lastEditorHeight   = juce::jlimit (350, 1120, xmlState->getIntAttribute ("editorHeight", lastEditorHeight));
        xmlState->removeAttribute ("activePresetName");
        xmlState->removeAttribute ("currentPresetIndex");
        xmlState->removeAttribute ("editorWidth");
        xmlState->removeAttribute ("editorHeight");
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new InkrushAudioProcessor();
}
