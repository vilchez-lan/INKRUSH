#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

//==============================================================================
namespace
{
juce::Font makeStreetFont (float size)
{
    static const juce::String chosenName = []() -> juce::String
    {
        const auto available = juce::Font::findAllTypefaceNames();
        const char* preferred[] = {
            "Comic Sans MS",
            "Segoe Print",
            "Impact",
            "Ink Free",
            "Marker Felt",
            "Chalkboard SE",
            "Arial Black"
        };

        for (const char* name : preferred)
        {
            if (available.contains (name))
                return name;
        }

        return juce::Font::getDefaultSansSerifFontName();
    }();

    return juce::Font (juce::FontOptions (size, juce::Font::bold).withName (chosenName));
}

juce::Font makeTitleFont (float size)
{
    static const juce::String chosenName = []() -> juce::String
    {
        const auto available = juce::Font::findAllTypefaceNames();
        const char* preferred[] = {
            "Impact",
            "Arial Black",
            "Comic Sans MS",
            "Segoe Print",
            "Marker Felt"
        };

        for (const char* name : preferred)
        {
            if (available.contains (name))
                return name;
        }

        return juce::Font::getDefaultSansSerifFontName();
    }();

    return juce::Font (juce::FontOptions (size, juce::Font::bold).withName (chosenName));
}

void drawInkrushTitle (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto titleFont = makeTitleFont (42.0f);

    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (titleFont, "INKRUSH", 0.0f, 0.0f);

    juce::Path titlePath;
    glyphs.createPath (titlePath);

    if (! titlePath.isEmpty())
    {
        // Estilo Graffiti / Street Tag inclinado en tinta negra solida, sin sombras
        titlePath.applyTransform (juce::AffineTransform::shear (-0.18f, 0.0f)
                                      .rotated (-0.035f));

        const auto pathBounds = titlePath.getBounds();
        const float scale = juce::jmin (bounds.getWidth()  / juce::jmax (1.0f, pathBounds.getWidth()),
                                        bounds.getHeight() / juce::jmax (1.0f, pathBounds.getHeight()));

        titlePath.applyTransform (
            juce::AffineTransform::translation (-pathBounds.getX(), -pathBounds.getCentreY())
                .scaled (scale)
                .translated (bounds.getX(), bounds.getCentreY()));

        g.setColour (juce::Colours::black);
        g.fillPath (titlePath);
        g.strokePath (titlePath, juce::PathStrokeType (0.9f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setColour (juce::Colours::black);
        g.setFont (titleFont);
        g.drawText ("INKRUSH", bounds, juce::Justification::centredLeft, false);
    }
}

void drawStreetText (juce::Graphics& g,
                     const juce::String& text,
                     juce::Rectangle<float> bounds,
                     float fontSize,
                     juce::Justification justification,
                     bool isTitle = false)
{
    g.setFont (makeStreetFont (fontSize));

    const float tiltAngle    = isTitle ? -0.045f : -0.022f;
    const float shadowOffset = isTitle ? 3.0f : 1.5f;

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (tiltAngle, bounds.getCentreX(), bounds.getCentreY()));

    // Sombra dura en tinta
    g.setColour (juce::Colour::fromRGBA (0, 0, 0, isTitle ? 78 : 52));
    g.drawText (text, bounds.translated (shadowOffset, shadowOffset), justification, false);

    // Tinta negra principal
    g.setColour (juce::Colours::black);
    g.drawText (text, bounds, justification, false);
}

struct BypassKnobClickListener final : public juce::MouseListener
{
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (auto* slider = dynamic_cast<juce::Slider*> (e.eventComponent))
        {
            if (e.getNumberOfClicks() == 1)
            {
                slider->getProperties().set ("bypassStartVal", slider->getValue());
                slider->getProperties().set ("bypassSkipUp", false);
            }
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (auto* slider = dynamic_cast<juce::Slider*> (e.eventComponent))
        {
            const double startVal = static_cast<double> (slider->getProperties().getWithDefault ("bypassStartVal", slider->getValue()));
            const double target   = (startVal >= 80.0) ? 0.0 : 100.0;
            slider->getProperties().set ("bypassSkipUp", true);
            slider->setValue (target, juce::sendNotificationSync);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (auto* slider = dynamic_cast<juce::Slider*> (e.eventComponent))
        {
            const bool skipUp = static_cast<bool> (slider->getProperties().getWithDefault ("bypassSkipUp", false));
            slider->getProperties().set ("bypassSkipUp", false);

            if (! skipUp && ! e.mouseWasDraggedSinceMouseDown() && e.getDistanceFromDragStart() < 4)
            {
                const double target = (slider->getValue() >= 80.0) ? 0.0 : 100.0;
                slider->setValue (target, juce::sendNotificationSync);
            }
        }
    }
};

BypassKnobClickListener& getBypassClickListener()
{
    static BypassKnobClickListener instance;
    return instance;
}
} // namespace

//==============================================================================
InkrushKnobLookAndFeel::InkrushKnobLookAndFeel (juce::Image bordeImg, juce::Image perillaImg)
    : bordeImage (std::move (bordeImg)),
      perillaImage (std::move (perillaImg))
{
}

void InkrushKnobLookAndFeel::drawKnobGraphics (juce::Graphics& g,
                                               juce::Rectangle<float> bounds,
                                               float angle) const
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    if (bordeImage.isValid())
    {
        g.drawImageWithin (bordeImage,
                           static_cast<int> (std::floor (bounds.getX())),
                           static_cast<int> (std::floor (bounds.getY())),
                           static_cast<int> (std::ceil (bounds.getWidth())),
                           static_cast<int> (std::ceil (bounds.getHeight())),
                           juce::RectanglePlacement::centred);
    }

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

void InkrushKnobLookAndFeel::drawRotarySlider (juce::Graphics& g,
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

    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    drawKnobGraphics (g, bounds, angle);
}

void InkrushKnobLookAndFeel::drawButtonBackground (juce::Graphics&,
                                                   juce::Button&,
                                                   const juce::Colour&,
                                                   bool,
                                                   bool)
{
}

void InkrushKnobLookAndFeel::drawButtonText (juce::Graphics& g,
                                             juce::TextButton& button,
                                             bool,
                                             bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const float fontSize = juce::jmax (12.0f, bounds.getHeight() * 0.68f);
    drawStreetText (g, button.getButtonText(), bounds, fontSize, juce::Justification::centred, false);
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
    constexpr int logicalWidth  = 82;
    constexpr int logicalHeight = 149;
    const float sx = static_cast<float> (getWidth())  / static_cast<float> (logicalWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (logicalHeight);
    g.addTransform (juce::AffineTransform::scale (sx, sy));

    const bool isLeft = (side == Side::LeftInput);

    const int barWidth   = 14;
    const int barCenterX = isLeft ? 14 : (logicalWidth - 14);

    // Etiqueta INT / OUT arriba con tipografia Street Ink
    drawStreetText (g,
                    isLeft ? "INT" : "OUT",
                    juce::Rectangle<float> (static_cast<float> (barCenterX - 24), 0.0f, 48.0f, 22.0f),
                    17.0f,
                    juce::Justification::centred,
                    false);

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
    g.setColour (juce::Colours::black);
    g.setFont (makeStreetFont (14.5f));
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
    setResizable (true, true);
    setResizeLimits (550, 385, 1600, 1120);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio (static_cast<double> (baseWidth) / static_cast<double> (baseHeight));

    setSize (baseWidth, baseHeight);

    fondoWhiteImg   = loadAssetImage ("fondo-white.png");
    cityImg         = loadAssetImage ("city.png");
    faseImages[0]   = loadAssetImage ("fase-1.png");
    faseImages[1]   = loadAssetImage ("fase-2.png");
    faseImages[2]   = loadAssetImage ("fase-3.png");
    faseImages[3]   = loadAssetImage ("fase-4.png");
    bordePerillaImg = loadAssetImage ("borde-perilla.png");
    perillaImg      = loadAssetImage ("perilla.png");

    knobLookAndFeel = std::make_unique<InkrushKnobLookAndFeel> (bordePerillaImg, perillaImg);

    // Selector de presets: < PRESET >
    auto setupArrowBtn = [this] (juce::TextButton& btn, int delta)
    {
        btn.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
        btn.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        btn.setLookAndFeel (knobLookAndFeel.get());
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
    presetLabel.setFont (makeStreetFont (24.0f));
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

    configureKnob (lowPassKnob);
    configureKnob (bypassKnob);
    configureKnob (bitsKnob);
    configureKnob (mixKnob);
    configureKnob (crushKnob);

    // Permite saltar entre 0% y 100% al hacer clic rapido o doble clic en BYPASS ademas de arrastrar
    bypassKnob.setDoubleClickReturnValue (false, 0.0);
    bypassKnob.addMouseListener (&getBypassClickListener(), false);

    auto& apvts = audioProcessor.getAPVTS();
    lowPassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "lowpass", lowPassKnob);
    bypassAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "bypass",  bypassKnob);
    bitsAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "bits",    bitsKnob);
    mixAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "mix",     mixKnob);
    crushAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "crush",   crushKnob);

    addAndMakeVisible (inputMeter);
    addAndMakeVisible (outputMeter);

    startTimerHz (60);
}

InkrushAudioProcessorEditor::~InkrushAudioProcessorEditor()
{
    stopTimer();
    bypassKnob.removeMouseListener (&getBypassClickListener());
    prevPresetButton.setLookAndFeel (nullptr);
    nextPresetButton.setLookAndFeel (nullptr);
    lowPassKnob.setLookAndFeel (nullptr);
    bypassKnob.setLookAndFeel (nullptr);
    bitsKnob.setLookAndFeel (nullptr);
    mixKnob.setLookAndFeel (nullptr);
    crushKnob.setLookAndFeel (nullptr);
}

juce::Image InkrushAudioProcessorEditor::loadAssetImage (const juce::String& fileName) const
{
    auto normalize = [] (const juce::String& s)
    {
        return s.fromLastOccurrenceOf ("/", false, false)
                .fromLastOccurrenceOf ("\\", false, false)
                .toLowerCase()
                .replaceCharacter ('-', ' ')
                .replaceCharacter ('_', ' ')
                .trim();
    };

    const juce::String target = normalize (fileName);

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (normalize (BinaryData::originalFilenames[i]) == target)
        {
            int dataSize = 0;
            if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], dataSize))
                return juce::ImageCache::getFromMemory (data, dataSize);
        }
    }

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
        const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
        const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);
        repaint (juce::Rectangle<float> (340.0f * sx, 110.0f * sy, 320.0f * sx, 320.0f * sy)
                     .getSmallestIntegerContainer());
    }
}

void InkrushAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Fondo negro solido para evitar puntas blancas en las esquinas de la ventana del DAW
    g.fillAll (juce::Colours::black);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    // Escalado proporcional desde coordenadas logicas 1000 x 700 al tamano actual de ventana
    const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);
    g.addTransform (juce::AffineTransform::scale (sx, sy));

    // Lienzo interior blanco con marco negro fino de 3.0f px y esquinas suavemente redondeadas (radio 20.0f)
    juce::Path innerRoundedPath;
    innerRoundedPath.addRoundedRectangle (3.0f, 3.0f, 994.0f, 694.0f, 20.0f);

    {
        juce::Graphics::ScopedSaveState clippedState (g);
        g.reduceClipRegion (innerRoundedPath);

        g.setColour (juce::Colours::white);
        g.fillPath (innerRoundedPath);

        if (fondoWhiteImg.isValid())
            g.drawImageWithin (fondoWhiteImg, 0, 0, baseWidth, baseHeight, juce::RectanglePlacement::stretchToFit);

        // Capa inferior CITY.png cubriendo el 100% del ancho logico (X=0..1000), recortada a las curvas internas
        if (cityImg.isValid() && cityImg.getWidth() > 0)
        {
            const float cityHeight = 1000.0f * static_cast<float> (cityImg.getHeight())
                                     / static_cast<float> (cityImg.getWidth());
            const float cityY      = 700.0f - cityHeight;
            g.drawImage (cityImg,
                         0.0f, cityY, 1000.0f, cityHeight,
                         0, 0, cityImg.getWidth(), cityImg.getHeight());
        }
    }

    // Titulo superior izquierdo INKRUSH estilo Graffiti / Street Tag nitido en tinta negra solida (sin sombras)
    drawInkrushTitle (g, { 45.0f, 38.0f, 215.0f, 48.0f });

    // Criatura central 100% estatica y con opacidad solida 1.0f (X=340, Y=110, 320x320)
    const auto& creatureImg = faseImages[juce::jlimit (0, 3, currentPhase)];
    if (creatureImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImageWithin (creatureImg,
                           340, 110, 320, 320,
                           juce::RectanglePlacement::centred);
    }

    // Etiquetas urbanas debajo de las perillas
    drawStreetText (g, "LOW PASS", { 742.0f, 122.0f, 100.0f, 24.0f }, 16.5f, juce::Justification::centred);
    drawStreetText (g, "BYPASS",   { 846.0f, 122.0f,  92.0f, 24.0f }, 17.0f, juce::Justification::centred);
    drawStreetText (g, "BITS",     { 220.0f, 464.0f, 100.0f, 24.0f }, 17.5f, juce::Justification::centred);
    drawStreetText (g, "MIX",      { 680.0f, 464.0f, 100.0f, 24.0f }, 17.5f, juce::Justification::centred);

    // MIN   CRUSH   MAX debajo de la perilla principal (X=430, Y=510, 140x140)
    drawStreetText (g, "MIN",   { 386.0f, 648.0f, 56.0f, 24.0f }, 16.5f, juce::Justification::centred);
    drawStreetText (g, "CRUSH", { 454.0f, 650.0f, 92.0f, 24.0f }, 18.0f, juce::Justification::centred);
    drawStreetText (g, "MAX",   { 558.0f, 648.0f, 56.0f, 24.0f }, 16.5f, juce::Justification::centred);
}

void InkrushAudioProcessorEditor::resized()
{
    const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);

    auto scaledBounds = [sx, sy] (int x, int y, int w, int h) -> juce::Rectangle<int>
    {
        return { juce::roundToInt (static_cast<float> (x) * sx),
                 juce::roundToInt (static_cast<float> (y) * sy),
                 juce::roundToInt (static_cast<float> (w) * sx),
                 juce::roundToInt (static_cast<float> (h) * sy) };
    };

    // Centro superior < PRESET > (X=390, Y=45)
    prevPresetButton.setBounds (scaledBounds (390, 45, 36, 36));
    presetLabel.setBounds      (scaledBounds (426, 45, 148, 36));
    nextPresetButton.setBounds (scaledBounds (574, 45, 36, 36));
    presetLabel.setFont        (makeStreetFont (24.0f * sy));

    // Esquina superior derecha: LOW PASS (X=760, Y=55, 64x64) y BYPASS (X=860, Y=55, 64x64)
    lowPassKnob.setBounds (scaledBounds (760, 55, 64, 64));
    bypassKnob.setBounds  (scaledBounds (860, 55, 64, 64));

    // Medidores INT (X=80, Y=240) y OUT (X=900, Y=240) con meterHeight = 105px (32px header + 105px + 12px margen)
    inputMeter.setBounds  (scaledBounds (66,  208, 82, 149));
    outputMeter.setBounds (scaledBounds (848, 208, 82, 149));

    // Perillas medias BITS (X=220, Y=360, 100x100) y MIX (X=680, Y=360, 100x100)
    bitsKnob.setBounds (scaledBounds (220, 360, 100, 100));
    mixKnob.setBounds  (scaledBounds (680, 360, 100, 100));

    // Perilla principal CRUSH (X=430, Y=510, 140x140)
    crushKnob.setBounds (scaledBounds (430, 510, 140, 140));
}
