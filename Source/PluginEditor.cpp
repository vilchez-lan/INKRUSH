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

juce::Image trimTransparentMargins (const juce::Image& img)
{
    if (! img.isValid())
        return img;

    const int w = img.getWidth();
    const int h = img.getHeight();
    if (w <= 0 || h <= 0)
        return img;

    juce::Image::BitmapData srcData (img, juce::Image::BitmapData::readOnly);

    int minX = w;
    int minY = h;
    int maxX = -1;
    int maxY = -1;

    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            if (srcData.getPixelColour (x, y).getAlpha() > 10)
            {
                if (x < minX) minX = x;
                if (y < minY) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
            }
        }
    }

    if (maxX >= minX && maxY >= minY)
        return img.getClippedImage ({ minX, minY, maxX - minX + 1, maxY - minY + 1 });

    return img;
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
InkAboutOverlay::InkAboutOverlay (juce::LookAndFeel* lookAndFeel)
{
    setInterceptsMouseClicks (true, true);
    setWantsKeyboardFocus (true);

    closeButton.setLookAndFeel (lookAndFeel);
    closeButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    closeButton.onClick = [this] { setVisible (false); };
    addAndMakeVisible (closeButton);
}

InkAboutOverlay::~InkAboutOverlay()
{
    closeButton.setLookAndFeel (nullptr);
}

void InkAboutOverlay::paint (juce::Graphics& g)
{
    // Fondo semitransparente oscuro detras del modal
    g.fillAll (juce::Colour::fromRGBA (0, 0, 0, 130));

    const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);
    g.addTransform (juce::AffineTransform::scale (sx, sy));

    // Tarjeta blanca centrada con borde negro fino redondeado de 3.0f px
    const juce::Rectangle<float> cardBounds (110.0f, 80.0f, 780.0f, 540.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (cardBounds, 18.0f);

    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (cardBounds, 18.0f, 3.0f);

    const float contentX = cardBounds.getX() + 28.0f;
    const float contentW = cardBounds.getWidth() - 56.0f;

    // Titulo del modal
    g.setFont (makeStreetFont (19.5f));
    g.drawFittedText (juce::String::fromUTF8 ("INKRUSH v1.0.0 \xe2\x80\x94 CREATED BY VILCHEZ \xc2\xa9 2026"),
                      static_cast<int> (contentX), 96, static_cast<int> (contentW - 150.0f), 32,
                      juce::Justification::centredLeft, 1);

    // Linea divisoria superior
    g.fillRect (contentX, 138.0f, contentW, 2.0f);

    auto drawSectionHeader = [&] (const juce::String& title, float y) -> float
    {
        g.setColour (juce::Colours::black);
        g.setFont (makeStreetFont (15.0f));
        g.drawText (title,
                    juce::Rectangle<float> (contentX, y, contentW, 22.0f),
                    juce::Justification::centredLeft, false);
        return y + 25.0f;
    };

    auto drawBodyParagraph = [&] (const juce::String& boldPrefix,
                                  const juce::String& body,
                                  float y,
                                  float fontSize) -> float
    {
        juce::AttributedString attr;
        attr.setWordWrap (juce::AttributedString::WordWrap::byWord);
        attr.setLineSpacing (1.18f);

        const juce::Font boldFont (juce::FontOptions (fontSize, juce::Font::bold));
        const juce::Font regularFont (juce::FontOptions (fontSize, juce::Font::plain));

        if (boldPrefix.isNotEmpty())
            attr.append (boldPrefix, boldFont, juce::Colours::black);

        attr.append (body, regularFont, juce::Colours::black);

        juce::TextLayout layout;
        layout.createLayout (attr, contentW);
        layout.draw (g, juce::Rectangle<float> (contentX, y, contentW, layout.getHeight() + 4.0f));
        return y + layout.getHeight() + 7.0f;
    };

    float cursorY = 150.0f;

    // Seccion 1: Autoria / Authorship
    cursorY = drawSectionHeader (juce::String::fromUTF8 ("AUTOR" "\xc3\x8d" "A / AUTHORSHIP"), cursorY);
    cursorY = drawBodyParagraph (
        "ES: ",
        juce::String::fromUTF8 ("Plugin creado, dise" "\xc3\xb1" "ado y desarrollado originalmente por Vilchez \xc2\xa9 2026. Todos los derechos reservados."),
        cursorY, 13.5f);
    cursorY = drawBodyParagraph (
        "EN: ",
        juce::String::fromUTF8 ("Plugin originally created, designed, and developed by Vilchez \xc2\xa9 2026. All rights reserved."),
        cursorY, 13.5f);

    // Separador sutil
    cursorY += 3.0f;
    g.setColour (juce::Colour::fromRGBA (0, 0, 0, 55));
    g.fillRect (contentX, cursorY, contentW, 1.0f);
    cursorY += 10.0f;

    // Seccion 2: Terminos y Condiciones / Terms & Conditions
    cursorY = drawSectionHeader (juce::String::fromUTF8 ("T" "\xc3\x89" "RMINOS Y CONDICIONES / TERMS & CONDITIONS"), cursorY);

    cursorY = drawBodyParagraph (
        "1. Licencia de Uso / License: ",
        juce::String::fromUTF8 ("Permitido su uso libre en producciones musicales y proyectos de audio comerciales o personales sin regal" "\xc3\xad" "as adicionales. / Free to use in personal and commercial music productions without additional royalties."),
        cursorY, 12.8f);

    cursorY = drawBodyParagraph (
        "2. Propiedad Intelectual / Intellectual Property: ",
        juce::String::fromUTF8 ("El arte, dise" "\xc3\xb1" "o visual, logotipo, c" "\xc3\xb3" "digo fuente y marca INKRUSH son propiedad exclusiva de Vilchez. / Artwork, visual design, logo, source code, and the INKRUSH brand are the exclusive property of Vilchez."),
        cursorY, 12.8f);

    cursorY = drawBodyParagraph (
        "3. Restricciones / Restrictions: ",
        juce::String::fromUTF8 ("Prohibida su reventa, distribuci" "\xc3\xb3" "n no autorizada, alquiler o ingenier" "\xc3\xad" "a inversa. / Resale, unauthorized distribution, rental, or reverse engineering is strictly prohibited."),
        cursorY, 12.8f);

    drawBodyParagraph (
        juce::String::fromUTF8 ("4. Garant" "\xc3\xad" "a / Warranty: "),
        juce::String::fromUTF8 ("Entregado \"tal cual\", sin garant" "\xc3\xad" "as impl" "\xc3\xad" "citas. / Provided \"as is\", without implied warranties."),
        cursorY, 12.8f);
}

void InkAboutOverlay::resized()
{
    const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);

    closeButton.setBounds (juce::roundToInt (730.0f * sx),
                           juce::roundToInt (96.0f  * sy),
                           juce::roundToInt (132.0f * sx),
                           juce::roundToInt (32.0f  * sy));
}

void InkAboutOverlay::mouseUp (const juce::MouseEvent& event)
{
    const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);
    const juce::Rectangle<float> cardBounds (110.0f * sx, 80.0f * sy, 780.0f * sx, 540.0f * sy);

    if (! cardBounds.contains (event.position))
        setVisible (false);
}

bool InkAboutOverlay::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        setVisible (false);
        return true;
    }

    return false;
}

//==============================================================================
InkrushAudioProcessorEditor::InkrushAudioProcessorEditor (InkrushAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setResizable (true, true);
    setResizeLimits (550, 385, 1600, 1120);
    if (auto* ratioConstrainer = getConstrainer())
        ratioConstrainer->setFixedAspectRatio (static_cast<double> (baseWidth) / static_cast<double> (baseHeight));

    setSize (baseWidth, baseHeight);

    logoImage       = trimTransparentMargins (loadAssetImage ("LOGOINKRUSH.png"));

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

    aboutOverlay = std::make_unique<InkAboutOverlay> (knobLookAndFeel.get());
    addChildComponent (*aboutOverlay);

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

    aboutOverlay.reset();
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

void InkrushAudioProcessorEditor::showAboutModal()
{
    if (aboutOverlay != nullptr)
    {
        aboutOverlay->setBounds (getLocalBounds());
        aboutOverlay->setVisible (true);
        aboutOverlay->toFront (true);
        aboutOverlay->grabKeyboardFocus();
    }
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

    // USER Submenu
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
    menu.addSeparator();
    menu.addItem (2, "TERMS & INFO");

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
                            else if (result == 2)
                            {
                                safeThis->showAboutModal();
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

    const juce::String targetLower = fileName.fromLastOccurrenceOf ("/", false, false)
                                             .fromLastOccurrenceOf ("\\", false, false)
                                             .toLowerCase()
                                             .trim();
    const juce::String targetNorm = normalize (fileName);

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String origLower = juce::String (BinaryData::originalFilenames[i])
                                           .fromLastOccurrenceOf ("/", false, false)
                                           .fromLastOccurrenceOf ("\\", false, false)
                                           .toLowerCase()
                                           .trim();

        if (origLower == targetLower || normalize (origLower) == targetNorm)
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
    const float inDb  = audioProcessor.getInputLevelDb();
    const float outDb = audioProcessor.getOutputLevelDb();

    inputMeter.setLevelDb  (inDb);
    outputMeter.setLevelDb (outDb);
    syncPresetButtonText();

    const float crushVal    = audioProcessor.getAPVTS().getRawParameterValue ("crush")->load();
    const float nextCrush   = juce::jlimit (0.0f, 1.0f, crushVal / 100.0f);
    const bool crushChanged = (std::abs (nextCrush - crushAmount) > 0.002f);
    crushAmount = nextCrush;

    // Corte limpio estilo animacion 2D / comic sin parpadeos ni vibracion
    int nextPhase = 0;
    if (crushVal >= 75.0f)      nextPhase = 3;
    else if (crushVal >= 50.0f) nextPhase = 2;
    else if (crushVal >= 25.0f) nextPhase = 1;
    else                        nextPhase = 0;

    const bool phaseChanged = (nextPhase != currentPhase);
    currentPhase = nextPhase;

    // Nivel de energia de audio (silencio / <= -45 dB -> 0.0f, ataque rapido y caida suave a 60 FPS)
    const float maxDb = std::max (inDb, outDb);
    const float normDb = (maxDb <= -23.8f)
        ? 0.0f
        : std::pow (juce::jlimit (0.0f, 1.0f, (maxDb + 24.0f) / 24.0f), 0.65f);

    const float smoothCoef = (normDb > auraEnergy) ? 0.55f : 0.14f;
    float nextAuraEnergy   = auraEnergy + (normDb - auraEnergy) * smoothCoef;
    if (nextAuraEnergy < 0.004f && normDb <= 0.0f)
        nextAuraEnergy = 0.0f;

    const bool wasActive = (auraEnergy > 0.001f);
    auraEnergy = nextAuraEnergy;

    // Deteccion de transientes (vocales, kicks, snares) para ondas expansivas de tinta
    if (shockwaveCooldown > 0)
        --shockwaveCooldown;

    const float deltaDb = normDb - prevNormDb;
    prevNormDb = normDb;

    if ((deltaDb > 0.08f && normDb > 0.15f && shockwaveCooldown == 0)
        || (normDb > 0.72f && shockwaveCooldown == 0))
    {
        int slot = 0;
        float maxProg = -1.0f;
        for (int i = 0; i < maxShockwaves; ++i)
        {
            if (! shockwaves[i].active)
            {
                slot = i;
                break;
            }
            if (shockwaves[i].progress > maxProg)
            {
                maxProg = shockwaves[i].progress;
                slot = i;
            }
        }

        shockwaves[slot].active    = true;
        shockwaves[slot].progress  = 0.0f;
        shockwaves[slot].strength  = juce::jlimit (0.40f, 1.0f, normDb);
        shockwaves[slot].seedAngle = auraTime;
        shockwaveCooldown = 7;
    }

    bool anyShockwaveActive = false;
    bool shockwaveFinished  = false;
    for (int i = 0; i < maxShockwaves; ++i)
    {
        if (shockwaves[i].active)
        {
            anyShockwaveActive = true;
            shockwaves[i].progress += 0.030f + 0.018f * crushAmount;
            if (shockwaves[i].progress >= 1.0f)
            {
                shockwaves[i].active   = false;
                shockwaves[i].progress = 1.0f;
                shockwaveFinished      = true;
            }
        }
    }

    const bool isActiveNow = (auraEnergy > 0.001f) || anyShockwaveActive;
    if (isActiveNow)
    {
        auraTime += 0.065f + 0.085f * auraEnergy + 0.045f * crushAmount;
        if (auraTime > juce::MathConstants<float>::twoPi * 100.0f)
            auraTime -= juce::MathConstants<float>::twoPi * 100.0f;
    }

    if (phaseChanged || isActiveNow || wasActive || shockwaveFinished || (crushChanged && isActiveNow))
    {
        const float sx = static_cast<float> (getWidth())  / static_cast<float> (baseWidth);
        const float sy = static_cast<float> (getHeight()) / static_cast<float> (baseHeight);
        repaint (juce::Rectangle<float> (260.0f * sx, 34.0f * sy, 480.0f * sx, 480.0f * sy)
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

    // Logotipo personalizado LOGOINKRUSH.png mediano alineado a la altura de < PRESET >
    if (logoImage.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (logoImage,
                     juce::Rectangle<float> (32.0f, 42.0f, 215.0f, 64.0f),
                     juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid);
    }

    // Criatura central 100% estatica con Sistema Multicapa de Aura Manga / Street Ink detras
    const juce::Rectangle<float> creatureBounds (317.5f, 92.0f, 365.0f, 365.0f);
    const auto center = creatureBounds.getCentre();

    if (auraEnergy > 0.001f)
    {
        // Capa 1: Nucleo de energia organica pulsante (85 px -> 165 px, alpha 0.0f -> 0.32f)
        constexpr int numLobePoints = 48;
        const float baseCoreRadius  = 85.0f + auraEnergy * (70.0f + 10.0f * crushAmount);
        const float coreAlpha       = juce::jlimit (0.0f, 0.32f, auraEnergy * 0.32f);

        juce::Point<float> lobePts[numLobePoints];
        for (int i = 0; i < numLobePoints; ++i)
        {
            const float theta = (static_cast<float> (i) / static_cast<float> (numLobePoints))
                                * juce::MathConstants<float>::twoPi;

            const float lobe1  = std::sin (theta * 5.0f + auraTime * 1.6f);
            const float lobe2  = std::cos (theta * 8.0f - auraTime * 2.3f);
            const float lobe3  = std::sin (theta * 13.0f + auraTime * 3.1f);
            const float wobble = 1.0f + (0.09f + 0.09f * crushAmount) * auraEnergy
                                        * (0.55f * lobe1 + 0.30f * lobe2 + 0.15f * lobe3);

            const float r = baseCoreRadius * wobble;
            lobePts[i] = { center.x + std::cos (theta) * r,
                           center.y + std::sin (theta) * r };
        }

        juce::Path organicCorePath;
        const auto firstMid = (lobePts[numLobePoints - 1] + lobePts[0]) * 0.5f;
        organicCorePath.startNewSubPath (firstMid);
        for (int i = 0; i < numLobePoints; ++i)
        {
            const auto& curr = lobePts[i];
            const auto& next = lobePts[(i + 1) % numLobePoints];
            const auto mid   = (curr + next) * 0.5f;
            organicCorePath.quadraticTo (curr, mid);
        }
        organicCorePath.closeSubPath();

        g.setColour (juce::Colours::black.withAlpha (coreAlpha));
        g.fillPath (organicCorePath);

        // Capa 2: 24 Rayos de impacto estilo Manga (Manga Impact Lines) acoplados a audio + CRUSH
        constexpr int numRays = 24;
        for (int i = 0; i < numRays; ++i)
        {
            const float baseAngle   = (static_cast<float> (i) / static_cast<float> (numRays))
                                      * juce::MathConstants<float>::twoPi;
            const float angleJitter = std::sin (auraTime * 1.9f + static_cast<float> (i) * 2.17f)
                                      * (0.032f + 0.045f * crushAmount) * auraEnergy;
            const float angle       = baseAngle + angleJitter;

            const float lenPattern  = 0.60f + 0.40f * std::abs (std::sin (static_cast<float> (i) * 1.73f
                                                                          + auraTime * (1.15f + 1.85f * crushAmount)));
            const float innerR      = 70.0f + static_cast<float> (i % 2) * 8.0f;
            const float rayLen      = (24.0f + auraEnergy * (68.0f + 68.0f * crushAmount)) * lenPattern;
            const float outerR      = innerR + rayLen;

            const float cosA = std::cos (angle);
            const float sinA = std::sin (angle);
            const float perpX = -sinA;
            const float perpY =  cosA;

            const float halfBaseW = (1.6f + 2.5f * auraEnergy * (0.45f + 0.55f * crushAmount))
                                    * (0.70f + 0.30f * lenPattern);

            juce::Path rayPath;
            rayPath.startNewSubPath (center.x + cosA * innerR + perpX * halfBaseW,
                                     center.y + sinA * innerR + perpY * halfBaseW);
            rayPath.lineTo          (center.x + cosA * outerR,
                                     center.y + sinA * outerR);
            rayPath.lineTo          (center.x + cosA * innerR - perpX * halfBaseW,
                                     center.y + sinA * innerR - perpY * halfBaseW);
            rayPath.closeSubPath();

            const float rayAlpha = juce::jlimit (0.0f, 0.72f,
                                                 auraEnergy * (0.42f + 0.30f * crushAmount) * (0.65f + 0.35f * lenPattern));
            g.setColour (juce::Colours::black.withAlpha (rayAlpha));
            g.fillPath (rayPath);
        }
    }

    // Capa 3: Ondas expansivas de tinta (Ink Shockwaves, 105 px -> 215 px, alpha 0.45f -> 0.0f)
    for (int i = 0; i < maxShockwaves; ++i)
    {
        const auto& sw = shockwaves[i];
        if (! sw.active)
            continue;

        const float t     = juce::jlimit (0.0f, 1.0f, sw.progress);
        const float eased = 1.0f - (1.0f - t) * (1.0f - t);
        const float rad   = 105.0f + eased * (70.0f + 40.0f * crushAmount);
        const float alpha = juce::jlimit (0.0f, 0.45f, (1.0f - t) * (1.0f - t) * 0.45f * sw.strength);

        if (alpha <= 0.002f)
            continue;

        constexpr int ringPts = 36;
        juce::Point<float> pts[ringPts];
        for (int k = 0; k < ringPts; ++k)
        {
            const float theta  = (static_cast<float> (k) / static_cast<float> (ringPts))
                                 * juce::MathConstants<float>::twoPi;
            const float ripple = 1.0f + 0.028f * std::sin (theta * 6.0f + sw.seedAngle)
                                      + 0.015f * std::cos (theta * 11.0f - sw.seedAngle * 1.4f);
            const float r = rad * ripple;
            pts[k] = { center.x + std::cos (theta) * r,
                       center.y + std::sin (theta) * r };
        }

        juce::Path ringPath;
        ringPath.startNewSubPath ((pts[ringPts - 1] + pts[0]) * 0.5f);
        for (int k = 0; k < ringPts; ++k)
        {
            const auto& curr = pts[k];
            const auto& next = pts[(k + 1) % ringPts];
            ringPath.quadraticTo (curr, (curr + next) * 0.5f);
        }
        ringPath.closeSubPath();

        const float strokeW = (2.8f - 1.6f * t) * (0.85f + 0.35f * crushAmount);
        g.setColour (juce::Colours::black.withAlpha (alpha));
        g.strokePath (ringPath, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto& creatureImg = faseImages[juce::jlimit (0, 3, currentPhase)];
    if (creatureImg.isValid())
    {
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

    if (aboutOverlay != nullptr)
        aboutOverlay->setBounds (getLocalBounds());
}
