#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <vector>

class InkrushAudioProcessor : public juce::AudioProcessor
{
public:
    InkrushAudioProcessor();
    ~InkrushAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    float getInputLevelDb() const noexcept  { return inputLevelDb.load (std::memory_order_relaxed); }
    float getOutputLevelDb() const noexcept { return outputLevelDb.load (std::memory_order_relaxed); }

    struct PresetData
    {
        const char* name;
        float crush;
        float bits;
        float mix;
        float lowpass;
        float highpass;
        float feedback;
    };

    static const std::vector<PresetData>& getPresets();
    void applyPreset (int index);
    void stepPreset (int delta);
    int getActivePresetIndex() const noexcept { return currentPresetIndex; }
    juce::String getActivePresetName() const { return activePresetName; }
    juce::File getActiveUserPresetFile() const { return activeUserPresetFile; }

    // User Preset Management (Documents/Birchez/INKRUSH/Presets)
    juce::File getUserPresetsDirectory() const;
    juce::Array<juce::File> getUserPresetFiles() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    bool deleteUserPreset (const juce::File& file);

    int lastEditorWidth  = 800;
    int lastEditorHeight = 560;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float nextUniformBipolar() noexcept;

    juce::AudioProcessorValueTreeState apvts;

    double currentSampleRate = 44100.0;

    std::atomic<float> inputLevelDb  { -24.0f };
    std::atomic<float> outputLevelDb { -24.0f };

    float smoothedInDb  = -24.0f;
    float smoothedOutDb = -24.0f;

    std::vector<float> holdSamples;
    std::vector<float> prevAdcSamples;
    std::vector<float> ratePhases;
    std::vector<float> dcPrevIn;
    std::vector<float> dcPrevOut;

    // Pre-allocated stereo circular delay buffer for real-time safe Comb/Feedback Resonator
    std::vector<float> feedbackDelayBuffer;
    int feedbackBufferSize = 0;
    int feedbackWriteIndex = 0;

    juce::dsp::StateVariableTPTFilter<float> adcAntiAliasFilter;
    juce::dsp::StateVariableTPTFilter<float> dacReconstructionFilter;
    juce::dsp::StateVariableTPTFilter<float> userLowPassFilter;
    juce::dsp::StateVariableTPTFilter<float> userHighPassFilter;

    juce::SmoothedValue<float> crushSmooth    { 0.35f };
    juce::SmoothedValue<float> bitsSmooth     { 0.30f };
    juce::SmoothedValue<float> mixSmooth      { 1.0f };
    juce::SmoothedValue<float> lowPassSmooth  { 0.0f };
    juce::SmoothedValue<float> highPassSmooth { 0.0f };
    juce::SmoothedValue<float> feedbackSmooth { 0.0f };

    std::uint32_t ditherSeed = 0x13579BDFu;
    int currentPresetIndex = -1;
    juce::String activePresetName { "PRESET" };
    juce::File activeUserPresetFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InkrushAudioProcessor)
};
