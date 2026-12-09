#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <memory>

class InkrushKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    InkrushKnobLookAndFeel (juce::Image bordeImg, juce::Image perillaImg);

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;

    void drawToggleButton (juce::Graphics& g,
                           juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics& g,
                         juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

private:
    void drawKnobGraphics (juce::Graphics& g, juce::Rectangle<float> bounds, float angle) const;

    juce::Image bordeImage;
    juce::Image perillaImage;
};

using InkKnobLookAndFeel = InkrushKnobLookAndFeel;

class InkLevelMeter : public juce::Component
{
public:
    enum class Side { LeftInput, RightOutput };

    explicit InkLevelMeter (Side meterSide);

    void setLevelDb (float newDb);
    void paint (juce::Graphics& g) override;

private:
    Side side;
    float levelDb = -24.0f;
};

class InkrushAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit InkrushAudioProcessorEditor (InkrushAudioProcessor&);
    ~InkrushAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int baseWidth  = 1000;
    static constexpr int baseHeight = 700;

    void timerCallback() override;
    juce::Image loadAssetImage (const juce::String& fileName) const;

    InkrushAudioProcessor& audioProcessor;

    // Images
    juce::Image fondoWhiteImg;
    juce::Image cityImg;
    juce::Image faseImages[4];
    juce::Image bordePerillaImg;
    juce::Image perillaImg;

    std::unique_ptr<InkrushKnobLookAndFeel> knobLookAndFeel;

    // Preset selector: < PRESET >
    juce::TextButton prevPresetButton { "<" };
    juce::Label presetLabel;
    juce::TextButton nextPresetButton { ">" };

    // Controls
    juce::ToggleButton bypassButton;
    juce::Slider bitsKnob;
    juce::Slider mixKnob;
    juce::Slider crushKnob;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bitsAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> crushAttachment;

    // Meters (INT & OUT)
    InkLevelMeter inputMeter  { InkLevelMeter::Side::LeftInput };
    InkLevelMeter outputMeter { InkLevelMeter::Side::RightOutput };

    // Solid 2D comic-style creature phase index (0..3) and bypass state cache
    int currentPhase = 0;
    bool lastBypassState = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InkrushAudioProcessorEditor)
};
