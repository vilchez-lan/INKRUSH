#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

//==============================================================================
InkKnobLookAndFeel::InkKnobLookAndFeel (juce::Image bordeImg, juce::Image perillaImg)
    : bordeImage (std::move (bordeImg)),
      perillaImage (std::move (perillaImg))
{
}

void InkKnobLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                           int x, int y, int width, int height,
                                           float sliderPosProportional,
                                           float rotaryStartAngle,
                                           float rotaryEndAngle,
                                           juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x),
                                                static_cast<float> (y),
                                                static_cast<float> (width),
                                                static_cast<float> (height));

    if (bordeImage.isValid())
    {
        g.drawImageWithin (bordeImage,
                           x, y, width, height,
                           juce::RectanglePlacement::centred);
    }

    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    if (perillaImage.isValid())
    {
        const auto innerBounds = bounds.reduced (bounds.getWidth() * 0.13f);
        const float scaleX = innerBounds.getWidth()  / static_cast<float> (perillaImage.getWidth());
        const float scaleY = innerBounds.getHeight() / static_cast<float> (perillaImage.getHeight());
        const float scale  = juce::jmin (scaleX, scaleY);

        const float imgCentreX = static_cast<float> (perillaImage.getWidth())  * 0.5f;
        const float imgCentreY = static_cast<float> (perillaImage.getHeight()) * 0.5f;

        auto transform = juce::AffineTransform::translation (-imgCentreX, -imgCentreY)
                             .scaled (scale)
                             .rotated (angle)
                             .translated (bounds.getCentreX(), bounds.getCentreY());

        g.drawImageTransformed (perillaImage, transform, false);
    }
    else
    {
        g.setColour (juce::Colours::black);
        g.drawEllipse (bounds.reduced (8.0f), 2.5f);
    }
}

//==============================================================================
InkLevelMeter::InkLevelMeter (Side meterSide) : side (meterSide) {}

void InkLevelMeter::setLevelDb (float newDb)
{
    const float clamped = juce::jlimit (-24.0f, 0.0f, newDb);
    if (std::abs (clamped - levelDb) > 0.05f)
    {
        levelDb = clamped;
        repaint();
    }
}

void InkLevelMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    const bool isLeft = (side == Side::LeftInput);

    const int barWidth   = 14;
    const int barCenterX = isLeft ? 14 : (bounds.getWidth() - 14);

    // Etiqueta INT / OUT arriba
    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (isLeft ? "INT" : "OUT",
                barCenterX - 24, 0, 48, 22,
                juce::Justification::centred);

    // Rectangulo unificado de referencia (105 px de alto total) para barras y marcas
    constexpr float meterHeight = 105.0f;
    const juce::Rectangle<float> meterBounds (
        static_cast<float> (barCenterX - barWidth / 2),
        32.0f,
        static_cast<float> (barWidth),
        meterHeight);

    // Mapeo por tramos uniformes de dB (-24..0) hacia altura normalizada (0..1):
    // -24 dB -> 0.0 | -12 dB -> 0.333 | -6 dB -> 0.666 | 0 dB -> 1.0
    float normalized = 0.0f;
    if (levelDb >= -6.0f)
        normalized = (2.0f / 3.0f) + ((levelDb + 6.0f) / 6.0f) * (1.0f / 3.0f);
    else if (levelDb >= -12.0f)
        normalized = (1.0f / 3.0f) + ((levelDb + 12.0f) / 6.0f) * (1.0f / 3.0f);
    else
        normalized = ((levelDb + 24.0f) / 12.0f) * (1.0f / 3.0f);
    normalized = juce::jlimit (0.0f, 1.0f, normalized);

    // Barras horizontales segmentadas en tinta negra (0 dB borde superior, -24 dB borde inferior)
    constexpr int numSegments = 12;
    const float segHeight = 5.5f;
    const float segPitch  = (meterBounds.getHeight() - segHeight) / static_cast<float> (numSegments - 1);

    const int activeSegments = (levelDb <= -23.8f)
        ? 0
        : juce::jlimit (1, numSegments, static_cast<int> (std::ceil (normalized * numSegments)));

    for (int i = 0; i < activeSegments; ++i)
    {
        const float segY = meterBounds.getBottom() - segHeight - static_cast<float> (i) * segPitch;
        g.fillRect (meterBounds.getX(), segY, meterBounds.getWidth(), segHeight);
    }

    // Marcas equidistantes (0%, 33.3%, 66.6%, 100% de meterHeight = 105.0f)
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    const float topFractions[4]  = { 0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f };
    const char* leftLabels[4]    = { "- 0", "- 6", "- 12", "- 24" };
    const char* rightLabels[4]   = { "0 -", "6 -", "12 -", "24 -" };

    for (int i = 0; i < 4; ++i)
    {
        const int labelCenterY = static_cast<int> (std::round (meterBounds.getY() + meterBounds.getHeight() * topFractions[i]));

        if (isLeft)
        {
            g.drawText (leftLabels[i],
                        static_cast<int> (meterBounds.getRight()) + 8, labelCenterY - 8, 48, 16,
                        juce::Justification::centredLeft);
        }
        else
        {
            g.drawText (rightLabels[i],
                        static_cast<int> (meterBounds.getX()) - 56, labelCenterY - 8, 48, 16,
                        juce::Justification::centredRight);
        }
    }
}

//==============================================================================
InkrushAudioProcessorEditor::InkrushAudioProcessorEditor (InkrushAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1000, 700);

    fondoWhiteImg   = loadAssetImage ("fondo-white.png");
    cityImg         = loadAssetImage ("city.png");
    faseImages[0]   = loadAssetImage ("fase-1.png");
    faseImages[1]   = loadAssetImage ("fase-2.png");
    faseImages[2]   = loadAssetImage ("fase-3.png");
    faseImages[3]   = loadAssetImage ("fase-4.png");
    bordePerillaImg = loadAssetImage ("borde-perilla.png");
    perillaImg      = loadAssetImage ("perilla.png");

    knobLookAndFeel = std::make_unique<InkKnobLookAndFeel> (bordePerillaImg, perillaImg);

    // Selector de presets: < PRESET >
    auto setupArrowBtn = [this] (juce::TextButton& btn, int delta)
    {
        btn.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
        btn.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        btn.onClick = [this, delta]
        {
            audioProcessor.applyPreset (audioProcessor.getActivePresetIndex() + delta);
            const auto& presets = InkrushAudioProcessor::getPresets();
            const int idx = audioProcessor.getActivePresetIndex();
            if (juce::isPositiveAndBelow (idx, static_cast<int> (presets.size())))
                presetLabel.setText (presets[static_cast<size_t> (idx)].name, juce::dontSendNotification);
        };
        addAndMakeVisible (btn);
    };

    setupArrowBtn (prevPresetButton, -1);
    setupArrowBtn (nextPresetButton, +1);

    presetLabel.setText ("PRESET", juce::dontSendNotification);
    presetLabel.setJustificationType (juce::Justification::centred);
    presetLabel.setColour (juce::Label::textColourId, juce::Colours::black);
    presetLabel.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    addAndMakeVisible (presetLabel);

    // Configuracion de perillas (-150 deg a +150 deg)
    const float startRad = juce::degreesToRadians (-150.0f);
    const float endRad   = juce::degreesToRadians (150.0f);

    auto configureKnob = [&] (juce::Slider& slider)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (startRad, endRad, true);
        slider.setLookAndFeel (knobLookAndFeel.get());
        addAndMakeVisible (slider);
    };

    configureKnob (bypassKnob);
    configureKnob (bitsKnob);
    configureKnob (mixKnob);
    configureKnob (crushKnob);

    auto& apvts = audioProcessor.getAPVTS();
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "bypass", bypassKnob);
    bitsAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "bits",   bitsKnob);
    mixAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "mix",    mixKnob);
    crushAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "crush",  crushKnob);

    addAndMakeVisible (inputMeter);
    addAndMakeVisible (outputMeter);

    startTimerHz (60);
}

InkrushAudioProcessorEditor::~InkrushAudioProcessorEditor()
{
    stopTimer();
    bypassKnob.setLookAndFeel (nullptr);
    bitsKnob.setLookAndFeel (nullptr);
    mixKnob.setLookAndFeel (nullptr);
    crushKnob.setLookAndFeel (nullptr);
}

juce::Image InkrushAudioProcessorEditor::loadAssetImage (const juce::String& fileName) const
{
    if (fileName == "fondo-white.png")
        return juce::ImageCache::getFromMemory (BinaryData::fondo_white_png, BinaryData::fondo_white_pngSize);
    if (fileName == "city.png")
        return juce::ImageCache::getFromMemory (BinaryData::city_png, BinaryData::city_pngSize);
    if (fileName == "fase-1.png")
        return juce::ImageCache::getFromMemory (BinaryData::fase_1_png, BinaryData::fase_1_pngSize);
    if (fileName == "fase-2.png")
        return juce::ImageCache::getFromMemory (BinaryData::fase_2_png, BinaryData::fase_2_pngSize);
    if (fileName == "fase-3.png")
        return juce::ImageCache::getFromMemory (BinaryData::fase_3_png, BinaryData::fase_3_pngSize);
    if (fileName == "fase-4.png")
        return juce::ImageCache::getFromMemory (BinaryData::fase_4_png, BinaryData::fase_4_pngSize);
    if (fileName == "borde-perilla.png")
        return juce::ImageCache::getFromMemory (BinaryData::borde_perilla_png, BinaryData::borde_perilla_pngSize);
    if (fileName == "perilla.png")
        return juce::ImageCache::getFromMemory (BinaryData::perilla_png, BinaryData::perilla_pngSize);

    int dataSize = 0;
    const auto resourceName = fileName.replaceCharacter ('-', '_').replaceCharacter ('.', '_');
    if (const char* data = BinaryData::getNamedResource (resourceName.toRawUTF8(), dataSize))
        return juce::ImageCache::getFromMemory (data, dataSize);

    return {};
}

void InkrushAudioProcessorEditor::timerCallback()
{
    inputMeter.setLevelDb  (audioProcessor.getInputLevelDb());
    outputMeter.setLevelDb (audioProcessor.getOutputLevelDb());

    const float crushVal = audioProcessor.getAPVTS().getRawParameterValue ("crush")->load();

    // Corte limpio estilo animacion 2D / comic sin parpadeos ni vibracion
    int nextPhase = 0;
    if (crushVal >= 75.0f)      nextPhase = 3;
    else if (crushVal >= 50.0f) nextPhase = 2;
    else if (crushVal >= 25.0f) nextPhase = 1;
    else                        nextPhase = 0;

    if (nextPhase != currentPhase)
    {
        currentPhase = nextPhase;
        repaint (340, 110, 320, 320);
    }
}

void InkrushAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::white);

    if (fondoWhiteImg.isValid())
        g.drawImageWithin (fondoWhiteImg, 0, 0, getWidth(), getHeight(), juce::RectanglePlacement::stretchToFit);

    // Capa inferior CITY.png (X=0, Y=380, 1000x320)
    if (cityImg.isValid())
        g.drawImageWithin (cityImg, 0, 380, 1000, 320, juce::RectanglePlacement::xMid | juce::RectanglePlacement::yBottom);

    // Marco exterior en tinta negra
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 14.0f, 4.0f);

    // Titulo superior izquierdo INKRUSH (X=45, Y=42)
    g.setFont (juce::FontOptions (36.0f, juce::Font::bold));
    g.drawText ("INKRUSH", 45, 42, 220, 44, juce::Justification::centredLeft);

    // Criatura central 100% estatica y con opacidad solida 1.0f (X=340, Y=110, 320x320)
    const auto& creatureImg = faseImages[juce::jlimit (0, 3, currentPhase)];
    if (creatureImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImageWithin (creatureImg,
                           340, 110, 320, 320,
                           juce::RectanglePlacement::centred);
    }

    // Etiquetas debajo de las perillas
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("BYPASS", 852, 122, 80, 22, juce::Justification::centred);
    g.drawText ("BITS",   220, 464, 100, 22, juce::Justification::centred);
    g.drawText ("MIX",    680, 464, 100, 22, juce::Justification::centred);

    // MIN   CRUSH   MAX debajo de la perilla principal (X=430, Y=510, 140x140)
    g.drawText ("MIN",   388, 648, 52, 22, juce::Justification::centred);
    g.drawText ("CRUSH", 460, 650, 80, 22, juce::Justification::centred);
    g.drawText ("MAX",   560, 648, 52, 22, juce::Justification::centred);
}

void InkrushAudioProcessorEditor::resized()
{
    // Centro superior < PRESET > (X=390, Y=45)
    prevPresetButton.setBounds (390, 45, 36, 36);
    presetLabel.setBounds      (426, 45, 148, 36);
    nextPresetButton.setBounds (574, 45, 36, 36);

    // Esquina superior derecha BYPASS (X=860, Y=55, 64x64)
    bypassKnob.setBounds (860, 55, 64, 64);

    // Medidores INT (X=80, Y=240) y OUT (X=900, Y=240) con meterHeight = 105px (32px header + 105px + 12px margen)
    inputMeter.setBounds  (66,  208, 82, 149);
    outputMeter.setBounds (848, 208, 82, 149);

    // Perillas medias BITS (X=220, Y=360, 100x100) y MIX (X=680, Y=360, 100x100)
    bitsKnob.setBounds (220, 360, 100, 100);
    mixKnob.setBounds  (680, 360, 100, 100);

    // Perilla principal CRUSH (X=430, Y=510, 140x140)
    crushKnob.setBounds (430, 510, 140, 140);
}
