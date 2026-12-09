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
} // namespace

//==============================================================================
InkrushKnobLookAndFeel::InkrushKnobLookAndFeel (juce::Image bordeImg, juce::Image perillaImg)
    : bordeImage (std::move (bordeImg)),
      perillaImage (std::move (perillaImg))
{
    setColour (juce::PopupMenu::backgroundColourId,            juce::Colours::white);
    setColour (juce::PopupMenu::textColourId,                  juce::Colours::black);
    setColour (juce::PopupMenu::headerTextColourId,            juce::Colours::black);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::black);
    setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);

    setColour (juce::AlertWindow::backgroundColourId,          juce::Colours::white);
    setColour (juce::AlertWindow::textColourId,                juce::Colours::black);
    setColour (juce::AlertWindow::outlineColourId,             juce::Colours::black);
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

void InkrushKnobLookAndFeel::drawButtonBackground (juce::Graphics& g,
                                                   juce::Button& button,
                                                   const juce::Colour&,
                                                   bool shouldDrawButtonAsHighlighted,
                                                   bool shouldDrawButtonAsDown)
{
    if (static_cast<bool> (button.getProperties().getWithDefault ("inkTransparent", false)))
        return;

    const auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool inverted = shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown;

    g.setColour (inverted ? juce::Colours::black : juce::Colours::white);
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bounds, 4.0f, 1.8f);
}

void InkrushKnobLookAndFeel::drawButtonText (juce::Graphics& g,
                                             juce::TextButton& button,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const juce::String text = button.getButtonText();

    if (static_cast<bool> (button.getProperties().getWithDefault ("inkTransparent", false)))
    {
        float fontSize = juce::jmax (12.0f, bounds.getHeight() * 0.65f);
        auto font = makeStreetFont (fontSize);
        const float maxTextW = juce::jmax (16.0f, bounds.getWidth() - 8.0f);
        const float textW = font.getStringWidthFloat (text);
        if (textW > maxTextW && textW > 0.0f)
            fontSize = juce::jmax (10.5f, fontSize * (maxTextW / textW));

        drawStreetText (g, text, bounds, fontSize, juce::Justification::centred, false);
        return;
    }

    const bool inverted = shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown;
    g.setColour (inverted ? juce::Colours::white : juce::Colours::black);
    g.setFont (makeStreetFont (juce::jmax (12.0f, bounds.getHeight() * 0.48f)));
    g.drawFittedText (text, button.getLocalBounds().reduced (6, 2), juce::Justification::centred, 1);
}

void InkrushKnobLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (juce::Colours::white);
    g.setColour (juce::Colours::black);
    g.drawRect (0, 0, width, height, 2);
}

void InkrushKnobLookAndFeel::drawPopupMenuItem (juce::Graphics& g,
                                                const juce::Rectangle<int>& area,
                                                bool isSeparator,
                                                bool isActive,
                                                bool isHighlighted,
                                                bool isTicked,
                                                bool hasSubMenu,
                                                const juce::String& text,
                                                const juce::String&,
                                                const juce::Drawable*,
                                                const juce::Colour*)
{
    if (isSeparator)
    {
        const auto sepRect = area.reduced (8, 0).withHeight (1).withCentre (area.getCentre());
        g.setColour (juce::Colours::black);
        g.fillRect (sepRect);
        return;
    }

    const bool highlighted = isHighlighted && isActive;
    auto r = area.reduced (3, 1);

    if (highlighted)
    {
        g.setColour (juce::Colours::black);
        g.fillRect (r);
    }

    const juce::Colour inkColour = highlighted
        ? juce::Colours::white
        : (isActive ? juce::Colours::black : juce::Colour (0xff888888));

    g.setColour (inkColour);

    auto tickArea = r.removeFromLeft (20);
    if (isTicked)
    {
        juce::Path tick;
        const float cx = static_cast<float> (tickArea.getCentreX());
        const float cy = static_cast<float> (tickArea.getCentreY());
        tick.startNewSubPath (cx - 4.5f, cy + 0.5f);
        tick.lineTo (cx - 1.2f, cy + 4.0f);
        tick.lineTo (cx + 5.0f, cy - 3.5f);
        g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (hasSubMenu)
    {
        auto arrowArea = r.removeFromRight (16);
        const float cx = static_cast<float> (arrowArea.getCentreX());
        const float cy = static_cast<float> (arrowArea.getCentreY());
        juce::Path arrow;
        arrow.addTriangle (cx - 3.0f, cy - 4.5f, cx - 3.0f, cy + 4.5f, cx + 3.5f, cy);
        g.fillPath (arrow);
    }

    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, r.reduced (2, 0), juce::Justification::centredLeft, 1);
}

juce::Font InkrushKnobLookAndFeel::getPopupMenuFont()
{
    return makeStreetFont (15.0f);
}

void InkrushKnobLookAndFeel::drawAlertBox (juce::Graphics& g,
                                           juce::AlertWindow& alert,
                                           const juce::Rectangle<int>& textArea,
                                           juce::TextLayout& textLayout)
{
    g.fillAll (juce::Colours::white);
    g.setColour (juce::Colours::black);
    g.drawRect (alert.getLocalBounds(), 2);
    textLayout.draw (g, textArea.toFloat());
}

juce::Font InkrushKnobLookAndFeel::getAlertWindowTitleFont()   { return makeStreetFont (18.0f); }
juce::Font InkrushKnobLookAndFeel::getAlertWindowMessageFont() { return makeStreetFont (14.5f); }
juce::Font InkrushKnobLookAndFeel::getAlertWindowFont()        { return makeStreetFont (14.5f); }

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

    // Selector de presets: < PRESET > (flechas recorren Factory + User en secuencia)
    auto setupHeaderBtn = [this] (juce::TextButton& btn)
    {
        btn.getProperties().set ("inkTransparent", true);
        btn.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
        btn.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        btn.setLookAndFeel (knobLookAndFeel.get());
        addAndMakeVisible (btn);
    };

    setupHeaderBtn (prevPresetButton);
    setupHeaderBtn (presetMenuButton);
    setupHeaderBtn (nextPresetButton);

    prevPresetButton.onClick = [this]
    {
        audioProcessor.stepPreset (-1);
        syncPresetButtonText();
    };

    nextPresetButton.onClick = [this]
    {
        audioProcessor.stepPreset (+1);
        syncPresetButtonText();
    };

    presetMenuButton.onClick = [this] { showPresetMenu(); };
    syncPresetButtonText();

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

    configureKnob (feedbackKnob);
    configureKnob (lowPassKnob);
    configureKnob (highPassKnob);
    configureKnob (bitsKnob);
    configureKnob (mixKnob);
    configureKnob (crushKnob);

    auto& apvts = audioProcessor.getAPVTS();
    feedbackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "feedback", feedbackKnob);
    lowPassAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "lowpass",  lowPassKnob);
    highPassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "highpass", highPassKnob);
    bitsAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "bits",     bitsKnob);
    mixAttachment      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "mix",      mixKnob);
    crushAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "crush",    crushKnob);

    addAndMakeVisible (inputMeter);
    addAndMakeVisible (outputMeter);

    startTimerHz (60);
}

InkrushAudioProcessorEditor::~InkrushAudioProcessorEditor()
{
    stopTimer();
    juce::PopupMenu::dismissAllActiveMenus();
    if (activeAlertWindow != nullptr)
    {
        activeAlertWindow->setLookAndFeel (nullptr);
        activeAlertWindow->exitModalState (0);
    }

    prevPresetButton.setLookAndFeel (nullptr);
    presetMenuButton.setLookAndFeel (nullptr);
    nextPresetButton.setLookAndFeel (nullptr);
    feedbackKnob.setLookAndFeel (nullptr);
    lowPassKnob.setLookAndFeel (nullptr);
    highPassKnob.setLookAndFeel (nullptr);
    bitsKnob.setLookAndFeel (nullptr);
    mixKnob.setLookAndFeel (nullptr);
    crushKnob.setLookAndFeel (nullptr);
}

void InkrushAudioProcessorEditor::syncPresetButtonText()
{
    const juce::String name = audioProcessor.getActivePresetName();
    if (presetMenuButton.getButtonText() != name)
        presetMenuButton.setButtonText (name);
}

void InkrushAudioProcessorEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (knobLookAndFeel.get());

    menu.addItem (1, "+ SAVE PRESET...");
    menu.addSeparator();

    // FACTORY Submenu
    juce::PopupMenu factoryMenu;
    const auto& factoryPresets = InkrushAudioProcessor::getPresets();
    const int activeIdx = audioProcessor.getActivePresetIndex();
    const bool hasActiveUserFile = audioProcessor.getActiveUserPresetFile().existsAsFile();

    for (int i = 0; i < static_cast<int> (factoryPresets.size()); ++i)
    {
        const bool isTicked = (! hasActiveUserFile) && (activeIdx == i);
        factoryMenu.addItem (100 + i, factoryPresets[static_cast<size_t> (i)].name, true, isTicked);
    }
    menu.addSubMenu ("FACTORY", factoryMenu);

    // USER Submenu (Documents/Birchez/INKRUSH/Presets)
    juce::PopupMenu userMenu;
    const auto userFiles = audioProcessor.getUserPresetFiles();

    if (userFiles.isEmpty())
    {
        userMenu.addItem (-1, "(Empty)", false, false);
    }
    else
    {
        const auto activeUserFile = audioProcessor.getActiveUserPresetFile();
        for (int i = 0; i < userFiles.size(); ++i)
        {
            const auto& file = userFiles.getReference (i);
            const bool isTicked = (file == activeUserFile);
            userMenu.addItem (1000 + i, file.getFileNameWithoutExtension(), true, isTicked);
        }

        userMenu.addSeparator();

        juce::PopupMenu deleteMenu;
        for (int i = 0; i < userFiles.size(); ++i)
            deleteMenu.addItem (2000 + i, userFiles.getReference (i).getFileNameWithoutExtension());

        userMenu.addSubMenu ("DELETE PRESET", deleteMenu);
    }

    menu.addSubMenu ("USER", userMenu);

    juce::Component::SafePointer<InkrushAudioProcessorEditor> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetMenuButton),
                        [safeThis, userFiles] (int result)
                        {
                            if (safeThis == nullptr || result == 0)
                                return;

                            if (result == 1)
                            {
                                safeThis->showSavePresetDialog();
                            }
                            else if (result >= 100 && result < 1000)
                            {
                                safeThis->audioProcessor.applyPreset (result - 100);
                                safeThis->syncPresetButtonText();
                            }
                            else if (result >= 1000 && result < 2000)
                            {
                                const int idx = result - 1000;
                                if (juce::isPositiveAndBelow (idx, userFiles.size()))
                                {
                                    safeThis->audioProcessor.loadUserPreset (userFiles.getReference (idx));
                                    safeThis->syncPresetButtonText();
                                }
                            }
                            else if (result >= 2000)
                            {
                                const int idx = result - 2000;
                                if (juce::isPositiveAndBelow (idx, userFiles.size()))
                                {
                                    safeThis->audioProcessor.deleteUserPreset (userFiles.getReference (idx));
                                    safeThis->syncPresetButtonText();
                                }
                            }
                        });
}

void InkrushAudioProcessorEditor::showSavePresetDialog()
{
    if (activeAlertWindow != nullptr)
    {
        activeAlertWindow->setLookAndFeel (nullptr);
        activeAlertWindow->exitModalState (0);
    }

    auto* alert = new juce::AlertWindow ("SAVE USER PRESET",
                                         "Enter preset name:",
                                         juce::MessageBoxIconType::NoIcon,
                                         this);
    activeAlertWindow = alert;

    alert->setLookAndFeel (knobLookAndFeel.get());
    alert->setColour (juce::AlertWindow::backgroundColourId, juce::Colours::white);
    alert->setColour (juce::AlertWindow::textColourId,       juce::Colours::black);
    alert->setColour (juce::AlertWindow::outlineColourId,    juce::Colours::black);

    const juce::String currentName = audioProcessor.getActivePresetName();
    const juce::String defaultName = (currentName == "PRESET" || currentName == "CUSTOM")
        ? "MY INK PRESET"
        : currentName;

    alert->addTextEditor ("presetName", defaultName, "Preset Name:");
    if (auto* editor = alert->getTextEditor ("presetName"))
    {
        editor->setColour (juce::TextEditor::backgroundColourId,      juce::Colours::white);
        editor->setColour (juce::TextEditor::textColourId,            juce::Colours::black);
        editor->setColour (juce::TextEditor::outlineColourId,         juce::Colours::black);
        editor->setColour (juce::TextEditor::focusedOutlineColourId,  juce::Colours::black);
        editor->setColour (juce::TextEditor::highlightColourId,       juce::Colours::black);
        editor->setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
        editor->setFont (makeStreetFont (15.0f));
    }

    alert->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    alert->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<InkrushAudioProcessorEditor> safeThis (this);
    juce::Component::SafePointer<juce::AlertWindow> safeAlert (alert);

    alert->enterModalState (true,
                            juce::ModalCallbackFunction::create ([safeThis, safeAlert] (int result)
                            {
                                if (safeAlert != nullptr)
                                    safeAlert->setLookAndFeel (nullptr);

                                if (safeThis == nullptr)
                                    return;

                                if (result == 1 && safeAlert != nullptr)
                                {
                                    const juce::String name = safeAlert->getTextEditorContents ("presetName").trim();
                                    if (name.isNotEmpty() && safeThis->audioProcessor.saveUserPreset (name))
                                        safeThis->syncPresetButtonText();
                                }
                            }),
                            true);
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
    syncPresetButtonText();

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
        repaint (juce::Rectangle<float> (317.5f * sx, 92.0f * sy, 365.0f * sx, 365.0f * sy)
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

    // Criatura central 100% estatica y con opacidad solida 1.0f (X=317.5, Y=92, 365x365)
    const auto& creatureImg = faseImages[juce::jlimit (0, 3, currentPhase)];
    if (creatureImg.isValid())
    {
        const juce::Rectangle<float> creatureBounds (317.5f, 92.0f, 365.0f, 365.0f);
        g.setOpacity (1.0f);
        g.drawImage (creatureImg, creatureBounds, juce::RectanglePlacement::centred);
    }

    // Etiquetas urbanas debajo de las perillas superiores (FEEDBACK, LOW PASS, HIGH PASS)
    drawStreetText (g, "FEEDBACK",  { 647.0f, 122.0f, 100.0f, 24.0f }, 16.5f, juce::Justification::centred);
    drawStreetText (g, "LOW PASS",  { 744.0f, 122.0f, 100.0f, 24.0f }, 16.5f, juce::Justification::centred);
    drawStreetText (g, "HIGH PASS", { 842.0f, 122.0f, 100.0f, 24.0f }, 16.5f, juce::Justification::centred);

    // Etiquetas BITS y MIX
    drawStreetText (g, "BITS", { 220.0f, 464.0f, 100.0f, 24.0f }, 17.5f, juce::Justification::centred);
    drawStreetText (g, "MIX",  { 680.0f, 464.0f, 100.0f, 24.0f }, 17.5f, juce::Justification::centred);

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

    // Centro superior < PRESET > (centrado en X=500, Y=45)
    prevPresetButton.setBounds (scaledBounds (370, 45, 36, 36));
    presetMenuButton.setBounds (scaledBounds (406, 45, 188, 36));
    nextPresetButton.setBounds (scaledBounds (594, 45, 36, 36));

    // Esquina superior derecha: FEEDBACK (X=665), LOW PASS (X=762), HIGH PASS (X=860), todos 64x64 en Y=55
    feedbackKnob.setBounds (scaledBounds (665, 55, 64, 64));
    lowPassKnob.setBounds  (scaledBounds (762, 55, 64, 64));
    highPassKnob.setBounds (scaledBounds (860, 55, 64, 64));

    // Medidores INT (X=80, Y=240) y OUT (X=900, Y=240) con meterHeight = 105px (32px header + 105px + 12px margen)
    inputMeter.setBounds  (scaledBounds (66,  208, 82, 149));
    outputMeter.setBounds (scaledBounds (848, 208, 82, 149));

    // Perillas medias BITS (X=220, Y=360, 100x100) y MIX (X=680, Y=360, 100x100)
    bitsKnob.setBounds (scaledBounds (220, 360, 100, 100));
    mixKnob.setBounds  (scaledBounds (680, 360, 100, 100));

    // Perilla principal CRUSH (X=430, Y=510, 140x140)
    crushKnob.setBounds (scaledBounds (430, 510, 140, 140));
}
