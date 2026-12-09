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

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics& g,
                         juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override;

    void drawPopupMenuItem (juce::Graphics& g,
                            const juce::Rectangle<int>& area,
                            bool isSeparator,
                            bool isActive,
                            bool isHighlighted,
                            bool isTicked,
                            bool hasSubMenu,
                            const juce::String& text,
                            const juce::String& shortcutKeyText,
                            const juce::Drawable* icon,
                            const juce::Colour* textColourToUse) override;

    juce::Font getPopupMenuFont() override;

    void drawAlertBox (juce::Graphics& g,
                       juce::AlertWindow& alert,
                       const juce::Rectangle<int>& textArea,
                       juce::TextLayout& textLayout) override;

    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;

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

class InkAboutOverlay : public juce::Component
{
public:
    explicit InkAboutOverlay (juce::LookAndFeel* lookAndFeel);
    ~InkAboutOverlay() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& event) override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    static constexpr int baseWidth  = 1000;
    static constexpr int baseHeight = 700;

    juce::TextButton closeButton { "[ X ] CLOSE" };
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
    void showPresetMenu();
    void showSavePresetDialog();
    void showAboutModal();
    void syncPresetButtonText();
    juce::Image loadAssetImage (const juce::String& fileName) const;

    InkrushAudioProcessor& audioProcessor;

    // Images
    juce::Image logoImage;
    juce::Image fondoWhiteImg;
    juce::Image cityImg;
    juce::Image faseImages[4];
    juce::Image bordePerillaImg;
    juce::Image perillaImg;

    std::unique_ptr<InkrushKnobLookAndFeel> knobLookAndFeel;

    // Preset selector: < PRESET >
    juce::TextButton prevPresetButton { "<" };
    juce::TextButton presetMenuButton { "PRESET" };
    juce::TextButton nextPresetButton { ">" };
    juce::Component::SafePointer<juce::AlertWindow> activeAlertWindow;

    // Knobs
    juce::Slider feedbackKnob;
    juce::Slider lowPassKnob;
    juce::Slider highPassKnob;
    juce::Slider bitsKnob;
    juce::Slider mixKnob;
    juce::Slider crushKnob;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> feedbackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lowPassAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> highPassAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bitsAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> crushAttachment;

    // Meters (INT & OUT)
    InkLevelMeter inputMeter  { InkLevelMeter::Side::LeftInput };
    InkLevelMeter outputMeter { InkLevelMeter::Side::RightOutput };

    // Bilingual Authorship & Terms Modal Overlay
    std::unique_ptr<InkAboutOverlay> aboutOverlay;

    struct InkShockwave
    {
        bool active     = false;
        float progress  = 0.0f;
        float strength  = 0.0f;
        float seedAngle = 0.0f;
    };

    static constexpr int maxShockwaves = 6;
    InkShockwave shockwaves[maxShockwaves];
    int shockwaveCooldown = 0;

    // Solid 2D comic-style creature phase index (0..3) and Manga/Ink aura state
    int currentPhase   = 0;
    float auraEnergy   = 0.0f;
    float prevNormDb   = 0.0f;
    float auraTime     = 0.0f;
    float crushAmount  = 0.35f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InkrushAudioProcessorEditor)
};
