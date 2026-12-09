#include "PluginEditor.h"
#include "BinaryData.h"

#ifndef EVOLUNE_VERSION
 #define EVOLUNE_VERSION "1.0.0"
#endif

namespace
{
    const juce::Colour palette[6][2] = {
        { juce::Colour (0xff8ec5ff), juce::Colour (0xffd6a8ff) }, // Heaven
        { juce::Colour (0xffffb36b), juce::Colour (0xffff6f91) }, // Warm
        { juce::Colour (0xff3ee6d0), juce::Colour (0xff3a8dff) }, // Ocean
        { juce::Colour (0xffa78bfa), juce::Colour (0xffff5ecb) }, // Space
        { juce::Colour (0xff7c8cff), juce::Colour (0xff9b3d6e) }, // Dark
        { juce::Colour (0xffe9d58a), juce::Colour (0xff7fd1a8) }  // Lo-Fi
    };

    const juce::Colour logoPanelColour (0xff15192b);

    juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)
                               .withName ("Trebuchet MS"));
    }

    juce::Image tintLogo (const juce::Image& source, juce::Colour first, juce::Colour second)
    {
        if (! source.isValid())
            return {};

        juce::Image tinted (juce::Image::ARGB, source.getWidth(), source.getHeight(), true);
        for (int y = 0; y < source.getHeight(); ++y)
            for (int x = 0; x < source.getWidth(); ++x)
            {
                const auto sourcePixel = source.getPixelAt (x, y);
                const float position = (float) x / (float) juce::jmax (1, source.getWidth() - 1);
                tinted.setPixelAt (x, y, first.interpolatedWith (second, position)
                                               .withAlpha (sourcePixel.getFloatAlpha()));
            }

        return tinted;
    }

    const juce::Point<float> orbCentre { 460.0f, 262.0f };
}

EvoluneAboutButton::EvoluneAboutButton() : juce::Button ("About Evolune")
{
    setTooltip ("About Evolune");
}

void EvoluneAboutButton::paintButton (juce::Graphics& g, bool mouseOver, bool buttonDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::white.withAlpha (buttonDown ? 0.18f : (mouseOver ? 0.13f : 0.07f)));
    g.fillEllipse (bounds);
    g.setColour (juce::Colours::white.withAlpha (0.65f));
    g.drawEllipse (bounds, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (font (17.0f, true));
    g.drawText ("!", getLocalBounds(), juce::Justification::centred);
}

GlitchModeButton::GlitchModeButton() : juce::Button ("Toggle BPM-synced gate styles")
{
    setTooltip ("Toggle BPM-synced gate styles");
}

void GlitchModeButton::paintButton (juce::Graphics& g, bool mouseOver, bool buttonDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const bool active = getToggleState();
    const auto accent = findColour (juce::TextButton::buttonOnColourId);

    g.setColour (active ? accent : juce::Colours::white.withAlpha (buttonDown ? 0.18f : (mouseOver ? 0.13f : 0.07f)));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (juce::Colours::white.withAlpha (active ? 0.3f : 0.14f));
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    const auto centre = bounds.getCentre();
    juce::Path bolt;
    bolt.startNewSubPath (centre.x + 3.0f, centre.y - 10.0f);
    bolt.lineTo (centre.x - 4.0f, centre.y - 1.0f);
    bolt.lineTo (centre.x + 1.0f, centre.y - 1.0f);
    bolt.lineTo (centre.x - 3.0f, centre.y + 10.0f);
    bolt.lineTo (centre.x + 5.0f, centre.y);
    bolt.lineTo (centre.x, centre.y);
    bolt.closeSubPath();
    g.setColour (active ? juce::Colour (0xff0b0d1a) : juce::Colours::white.withAlpha (0.9f));
    g.fillPath (bolt);
}

EvoluneAboutOverlay::EvoluneAboutOverlay (juce::String version, juce::Image brandLogoImage,
                                         juce::Image productLogoImage)
    : projectVersion (std::move (version)), brandLogo (std::move (brandLogoImage)),
      productLogo (std::move (productLogoImage))
{
    closeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff202116));
    closeButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe6d44a));
    closeButton.setTooltip ("Close");
    closeButton.onClick = [this]
    {
        if (onClose != nullptr)
            onClose();
    };
    addAndMakeVisible (closeButton);
}

void EvoluneAboutOverlay::setLogoImage (juce::Image image)
{
    productLogo = std::move (image);
    repaint();
}

void EvoluneAboutOverlay::resized()
{
    const auto card = getLocalBounds().withSizeKeepingCentre (390, 320);
    closeButton.setBounds (card.getRight() - 38, card.getY() + 10, 26, 20);
}

void EvoluneAboutOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xe8000209));

    const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (390.0f, 320.0f);
    const auto aboutBackground = juce::Colour (0xff17180f);
    const auto aboutBorder = juce::Colour (0xff3d3e2e);
    const auto gold = juce::Colour (0xffe6d44a);
    g.setColour (aboutBackground);
    g.fillRoundedRectangle (card, 12.0f);
    g.setColour (aboutBorder);
    g.drawRoundedRectangle (card, 12.0f, 1.0f);

    const float centreX = card.getCentreX();
    g.setOpacity (1.0f);
    if (brandLogo.isValid())
        g.drawImageWithin (brandLogo, (int) centreX - 72, (int) card.getY() + 14, 40, 40,
                           juce::RectanglePlacement::xMid | juce::RectanglePlacement::yMid);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (font (14.0f, true));
    g.drawText ("EVOLUNE", (int) centreX - 24, (int) card.getY() + 16, 105, 34,
                juce::Justification::centredLeft);

    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawLine (card.getX() + 24.0f, card.getY() + 66.0f, card.getRight() - 24.0f, card.getY() + 66.0f, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.88f));
    g.setFont (font (12.0f));
    g.drawFittedText ("A tempo-aware dreamscape of evolving pads, shimmer and weightless bubbles.",
                      (int) card.getX() + 30, (int) card.getY() + 84, (int) card.getWidth() - 60, 42,
                      juce::Justification::centred, 2);

    g.setFont (font (12.0f));
    g.setColour (juce::Colours::white.withAlpha (0.76f));
    g.drawText ("Developed by HeavenChord Team", (int) card.getX() + 24, (int) card.getY() + 146,
                (int) card.getWidth() - 48, 20, juce::Justification::centred);

    g.setOpacity (1.0f);
    g.drawImageWithin (productLogo, (int) centreX - 100, (int) card.getY() + 184, 200, 42,
                       juce::RectanglePlacement::xMid | juce::RectanglePlacement::yMid);

    g.setColour (gold);
    g.setFont (font (12.0f, true));
    g.drawText ("Version " + projectVersion, (int) card.getX() + 24, (int) card.getBottom() - 38,
                (int) card.getWidth() - 48, 18, juce::Justification::centred);
}

EvoluneActivationOverlay::EvoluneActivationOverlay (AuraPadProcessor& owner)
    : processor (owner)
{
    const auto textColour = juce::Colour (0xfff2f4ff);
    const auto muted = juce::Colour (0xffaeb3c9);
    const auto mint = juce::Colour (0xff7fd1a8);
    const auto field = juce::Colour (0xff22263d);

    copyId.setText (processor.getCopyId(), juce::dontSendNotification);
    copyId.setReadOnly (true);
    copyId.setSelectAllWhenFocused (true);
    activationCode.setSelectAllWhenFocused (true);
    activationCode.setTextToShowWhenEmpty ("Paste activation code", muted);
    for (auto* editor : { &copyId, &activationCode })
    {
        editor->setFont (font (11.0f));
        editor->setColour (juce::TextEditor::backgroundColourId, field);
        editor->setColour (juce::TextEditor::textColourId, textColour);
        editor->setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.16f));
        editor->setColour (juce::TextEditor::focusedOutlineColourId, mint);
        editor->setColour (juce::TextEditor::highlightColourId, mint.withAlpha (0.35f));
        addAndMakeVisible (*editor);
    }

    for (auto* button : { &copyButton, &pasteButton, &activateButton })
    {
        button->setClickingTogglesState (false);
        button->setColour (juce::TextButton::buttonColourId, mint.withAlpha (0.18f));
        button->setColour (juce::TextButton::buttonOnColourId, mint);
        button->setColour (juce::TextButton::textColourOffId, textColour);
        button->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff111523));
        button->setTooltip (button == &copyButton ? "Copy Plugin Copy ID"
                           : button == &pasteButton ? "Paste activation code"
                                                    : "Activate Evolune");
        addAndMakeVisible (*button);
    }

    status.setFont (font (10.0f));
    status.setColour (juce::Label::textColourId, muted);
    status.setJustificationType (juce::Justification::centred);
    status.setText (processor.getActivationError().isNotEmpty()
                        ? processor.getActivationError()
                        : "Copy your Plugin Copy ID and request an activation code.",
                    juce::dontSendNotification);
    addAndMakeVisible (status);

    copyButton.onClick = [this, mint]
    {
        juce::SystemClipboard::copyTextToClipboard (processor.getCopyId());
        status.setColour (juce::Label::textColourId, mint);
        status.setText ("Plugin Copy ID copied.", juce::dontSendNotification);
    };
    pasteButton.onClick = [this, mint]
    {
        const auto text = juce::SystemClipboard::getTextFromClipboard().trim();
        if (text.isEmpty())
        {
            status.setColour (juce::Label::textColourId, juce::Colour (0xffff8c78));
            status.setText ("Clipboard is empty.", juce::dontSendNotification);
            return;
        }

        activationCode.setText (text, juce::sendNotification);
        activationCode.grabKeyboardFocus();
        status.setColour (juce::Label::textColourId, mint);
        status.setText ("Code pasted. Click ACTIVATE to continue.", juce::dontSendNotification);
    };
    activateButton.onClick = [this]
    {
        juce::String error;
        if (! processor.activateWithCode (activationCode.getText(), error))
        {
            status.setColour (juce::Label::textColourId, juce::Colour (0xffff8c78));
            status.setText (error, juce::dontSendNotification);
            return;
        }

        if (onActivated != nullptr)
            onActivated();
    };
}

void EvoluneActivationOverlay::resized()
{
    const auto card = getLocalBounds().withSizeKeepingCentre (520, 360);
    const int left = card.getX() + 24;
    const int buttonWidth = 82;
    const int gap = 8;
    const int fieldWidth = card.getWidth() - 48 - buttonWidth - gap;
    const int buttonX = left + fieldWidth + gap;

    copyId.setBounds (left, card.getY() + 122, fieldWidth, 34);
    copyButton.setBounds (buttonX, card.getY() + 123, buttonWidth, 32);
    activationCode.setBounds (left, card.getY() + 192, fieldWidth, 34);
    pasteButton.setBounds (buttonX, card.getY() + 193, buttonWidth, 32);
    status.setBounds (card.getX() + 24, card.getY() + 234, card.getWidth() - 48, 30);
    activateButton.setBounds (card.getCentreX() - 68, card.getY() + 285, 136, 34);
}

void EvoluneActivationOverlay::paint (juce::Graphics& g)
{
    const auto mint = juce::Colour (0xff7fd1a8);
    const auto text = juce::Colour (0xfff2f4ff);
    const auto muted = juce::Colour (0xffaeb3c9);
    g.fillAll (juce::Colour (0xf0000209));

    const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (520.0f, 360.0f);
    g.setColour (logoPanelColour);
    g.fillRoundedRectangle (card, 22.0f);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawRoundedRectangle (card, 22.0f, 1.0f);

    juce::ColourGradient glow (mint.withAlpha (0.18f), card.getX(), card.getY(),
                               juce::Colour (0xff3a8dff).withAlpha (0.01f),
                               card.getRight(), card.getY() + 100.0f, false);
    g.setGradientFill (glow);
    g.fillRoundedRectangle (card.reduced (1.0f).withHeight (96.0f), 21.0f);
    g.setColour (mint);
    g.fillRoundedRectangle (card.getX() + 24.0f, card.getY() + 26.0f, 3.0f, 32.0f, 1.5f);

    g.setColour (text);
    g.setFont (font (19.0f, true));
    g.drawText ("ACTIVATE EVOLUNE",
                card.withX (card.getX() + 38.0f).withY (card.getY() + 18.0f)
                    .withWidth (card.getWidth() - 76.0f).withHeight (30.0f),
                juce::Justification::centredLeft);

    g.setColour (muted);
    g.setFont (font (10.0f));
    g.drawFittedText ("Use your Plugin Copy ID on the official HeavenChord activation page to "
                      "request an activation code.",
                      card.withX (card.getX() + 24.0f).withY (card.getY() + 56.0f)
                                .withWidth (card.getWidth() - 48.0f).withHeight (34.0f).toNearestInt(),
                      juce::Justification::centredLeft, 2);

    g.setColour (text);
    g.setFont (font (9.5f, true));
    g.drawText ("PLUGIN COPY ID",
                card.withX (card.getX() + 24.0f).withY (card.getY() + 104.0f)
                    .withWidth (220.0f).withHeight (14.0f),
                juce::Justification::centredLeft);
    g.drawText ("ACTIVATION CODE",
                card.withX (card.getX() + 24.0f).withY (card.getY() + 174.0f)
                    .withWidth (220.0f).withHeight (14.0f),
                juce::Justification::centredLeft);
}

//==============================================================================
AuraLook::AuraLook()
{
    setColour (juce::TextButton::buttonColourId, juce::Colours::white.withAlpha (0.06f));
    setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.6f));
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff0b0d1a));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.12f));
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xff14172b));
    setColour (juce::BubbleComponent::outlineColourId, juce::Colours::white.withAlpha (0.2f));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
}

juce::Font AuraLook::getTextButtonFont (juce::TextButton& button, int buttonHeight)
{
    const auto text = button.getButtonText();
    const bool compactGateLabel = text == "PULSE" || text == "ALT" || text == "STUT"
                               || text == "TRIP" || text == "GLITCH";
    const float scale = text == "FREEZE" ? 0.42f : (compactGateLabel ? 0.4f : 0.62f);
    return font (juce::jmax (10.0f, (float) buttonHeight * scale), true);
}

void AuraLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool big = radius > 70.0f;
    const bool hot = slider.isMouseOverOrDragging();
    const float thick = big ? 9.0f : 4.0f;

    auto arc = [&] (float from, float to, float r)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, r, r, 0.0f, from, to, true);
        return p;
    };
    const juce::PathStrokeType::EndCapStyle cap = juce::PathStrokeType::rounded;
    const float arcInset = big ? 17.0f : 2.0f;
    const float r = radius - arcInset - thick * 0.5f;

    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (arc (startAngle, endAngle, r), { thick, juce::PathStrokeType::curved, cap });

    const auto value = arc (startAngle, angle, r);
    for (int i = 3; i >= 1; --i) // glow
    {
        g.setColour (accent.withAlpha (hot ? 0.10f : 0.06f));
        g.strokePath (value, { thick + (float) i * (big ? 7.0f : 3.5f), juce::PathStrokeType::curved, cap });
    }
    g.setGradientFill ({ accent, c.x - r, c.y + r, accent2, c.x + r, c.y - r, false });
    g.strokePath (value, { thick, juce::PathStrokeType::curved, cap });

    const float inner = radius - thick - (big ? 12.0f : 5.0f);
    g.setGradientFill ({ juce::Colour (0xff272b48), c.x, c.y - inner, juce::Colour (0xff0d0f1f), c.x, c.y + inner, false });
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2);
    g.setColour (juce::Colours::white.withAlpha (hot ? 0.28f : 0.12f));
    g.drawEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2, 1.0f);

    const auto tip = c.getPointOnCircumference (inner - (big ? 12.0f : 5.0f), angle);
    const float dot = big ? 5.0f : 2.6f;
    g.setColour (juce::Colours::white);
    g.fillEllipse (tip.x - dot, tip.y - dot, dot * 2, dot * 2);
}

//==============================================================================
AuraView::AuraView (AuraPadProcessor& p)
    : processor (p),
      activationOverlay (p),
      logo (juce::ImageFileFormat::loadFrom (BinaryData::emb_png, (size_t) BinaryData::emb_pngSize)),
      brandLogo (juce::ImageFileFormat::loadFrom (BinaryData::init_dll, (size_t) BinaryData::init_dllSize))
{
    setLookAndFeel (&look);
    setOpaque (true);
    jassert (logo.isValid());
    jassert (brandLogo.isValid());
    logoMode = (int) processor.apvts.getRawParameterValue ("mode")->load();
    themedLogo = tintLogo (logo, palette[logoMode][0], palette[logoMode][1]);

    const char* ids[14]   = { "atmos", "pad", "size", "shimmer", "tone", "motion",
                              "texture", "echo", "pulse", "width", "mix", "output", "alien", "bubbles" };
    const char* names[14] = { "ATMOSPHERE", "PAD", "SIZE", "SHIMMER", "TONE", "MOTION",
                              "TEXTURE", "ECHO", "PULSE", "WIDTH", "MIX", "OUTPUT", "ANGEL", "BUBBLES" };
    for (int i = 0; i < 14; ++i)
        addKnob (i, ids[i], names[i]);

    buildChips (modes, "mode", 1);
    buildChips (rates, "rate", 2);
    buildChips (gateStyles, "gateStyle", 3);
    {
        static const char* labels[] = { "PULSE", "ALT", "STUT", "TRIP", "GLITCH" };
        static const char* tooltips[] = {
            "Pulse: one-bar MIDI gate pattern",
            "Alt: alternating MIDI-note pattern",
            "Stut: short retriggered notes with syncopated gaps",
            "Trip: held and retriggered notes with a two-step gap",
            "Glitch: one-bar syncopated MIDI-note pattern"
        };
        for (int i = 0; i < gateStyles.buttons.size(); ++i)
        {
            gateStyles.buttons[i]->setButtonText (labels[i]);
            gateStyles.buttons[i]->setTooltip (tooltips[i]);
        }
    }

    freeze.setClickingTogglesState (true);
    addAndMakeVisible (freeze);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "freeze", freeze);

    glitchButton.setClickingTogglesState (true);
    addAndMakeVisible (glitchButton);
    gateEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "gateEnabled", glitchButton);
    const bool gateEnabled = glitchButton.getToggleState();
    for (auto* b : rates.buttons)
        b->setVisible (! gateEnabled);
    for (auto* b : gateStyles.buttons)
        b->setVisible (gateEnabled);

    aboutButton.onClick = [this]
    {
        aboutOverlay->setVisible (true);
        aboutOverlay->toFront (true);
    };
    addAndMakeVisible (aboutButton);

    aboutOverlay = std::make_unique<EvoluneAboutOverlay> (EVOLUNE_VERSION, brandLogo, themedLogo);
    aboutOverlay->onClose = [this] { aboutOverlay->setVisible (false); };
    addAndMakeVisible (*aboutOverlay);
    aboutOverlay->setVisible (false);

    addAndMakeVisible (activationOverlay);
    activationOverlay.onActivated = [this]
    {
        activationOverlay.setVisible (false);
        setMainControlsVisible (true);
    };
    const bool activated = processor.isActivated();
    setMainControlsVisible (activated);
    activationOverlay.setVisible (! activated);
    if (! activated)
        activationOverlay.toFront (true);

    juce::Random rnd (7);
    for (int i = 0; i < 90; ++i)
        particles.push_back ({ rnd.nextFloat() * juce::MathConstants<float>::twoPi,
                               105.0f + rnd.nextFloat() * 150.0f,
                               0.05f + rnd.nextFloat() * 0.25f,
                               0.8f + rnd.nextFloat() * 2.4f,
                               rnd.nextFloat() * 6.28f });

    setSize (baseW, baseH);
    startTimerHz (40);
}

AuraView::~AuraView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AuraView::addKnob (int index, const char* id, const char* name)
{
    auto& k = knobs[(size_t) index];
    k.name = name;
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (k.slider);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, id, k.slider);
    if (auto* param = processor.apvts.getParameter (id))
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void AuraView::buildChips (Chips& chips, const char* id, int radioGroup)
{
    auto* param = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (id));
    jassert (param != nullptr);
    for (int i = 0; i < param->choices.size(); ++i)
    {
        auto* b = chips.buttons.add (new juce::TextButton (param->choices[i]));
        b->setRadioGroupId (radioGroup);
        b->setClickingTogglesState (true);
        b->onClick = [&chips, b, i]
        {
            if (b->getToggleState() && chips.attachment != nullptr)
                chips.attachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (b);
    }

    chips.attachment = std::make_unique<juce::ParameterAttachment> (*param, [&chips] (float v)
    {
        if (auto* b = chips.buttons[juce::roundToInt (v)])
            b->setToggleState (true, juce::dontSendNotification);
    });
    chips.attachment->sendInitialUpdate();
}

void AuraView::setMainControlsVisible (bool visible)
{
    for (auto& knob : knobs)
        knob.slider.setVisible (visible);
    for (auto* button : modes.buttons)
        button->setVisible (visible);
    for (auto* button : rates.buttons)
        button->setVisible (visible && ! glitchButton.getToggleState());
    for (auto* button : gateStyles.buttons)
        button->setVisible (visible && glitchButton.getToggleState());

    freeze.setVisible (visible);
    glitchButton.setVisible (visible);
    aboutButton.setVisible (visible);
    if (! visible && aboutOverlay != nullptr)
        aboutOverlay->setVisible (false);
}

void AuraView::resized()
{
    knobs[0].slider.setBounds ((int) orbCentre.x - 100, (int) orbCentre.y - 100, 200, 200);

    for (int i = 0; i < 8; ++i) // pad..pulse: two 2x2 blocks either side of the orb
    {
        const bool right = i >= 4;
        const int j = i % 4;
        knobs[(size_t) i + 1].slider.setBounds ((right ? 690 : 40) + (j % 2) * 105, 140 + (j / 2) * 145, 85, 85);
    }

    for (int i = 0; i < 3; ++i) // width, mix, output
        knobs[(size_t) i + 9].slider.setBounds (628 + i * 90, 488, 72, 72);

    knobs[12].slider.setBounds (400, 491, 62, 62);
    knobs[13].slider.setBounds (473, 491, 62, 62);

    for (int i = 0; i < modes.buttons.size(); ++i)
        modes.buttons[i]->setBounds (169 + i * 98, 424, 92, 30);

    for (int i = 0; i < rates.buttons.size(); ++i)
        rates.buttons[i]->setBounds (40 + i * 58, 512, 54, 30);
    for (int i = 0; i < gateStyles.buttons.size(); ++i)
        gateStyles.buttons[i]->setBounds (40 + i * 58, 512, 54, 30);

    glitchButton.setBounds (330, 512, 54, 30);
    freeze.setBounds (551, 512, 64, 30);
    aboutButton.setBounds (876, 28, 34, 34);
    if (aboutOverlay != nullptr)
        aboutOverlay->setBounds (0, 0, baseW, baseH);
    activationOverlay.setBounds (0, 0, baseW, baseH);
}

void AuraView::timerCallback()
{
    const int mode = (int) processor.apvts.getRawParameterValue ("mode")->load();
    look.accent  = look.accent.interpolatedWith (palette[mode][0], 0.12f);
    look.accent2 = look.accent2.interpolatedWith (palette[mode][1], 0.12f);
    if (mode != logoMode)
    {
        logoMode = mode;
        themedLogo = tintLogo (logo, palette[mode][0], palette[mode][1]);
        if (aboutOverlay != nullptr)
            aboutOverlay->setLogoImage (themedLogo);
    }

    for (auto* chips : { &modes, &rates, &gateStyles })
        for (auto* b : chips->buttons)
            b->setColour (juce::TextButton::buttonOnColourId, look.accent);
    glitchButton.setColour (juce::TextButton::buttonOnColourId, look.accent);
    freeze.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffbfefff));

    const bool showGateStyles = glitchButton.getToggleState();
    const bool activated = processor.isActivated();
    for (auto* b : rates.buttons)
        if (b->isVisible() != (activated && ! showGateStyles))
            b->setVisible (activated && ! showGateStyles);
    for (auto* b : gateStyles.buttons)
        if (b->isVisible() != (activated && showGateStyles))
            b->setVisible (activated && showGateStyles);

    const float target = juce::jlimit (0.0f, 1.0f, std::sqrt (processor.level.load()));
    energy += (target - energy) * 0.18f;
    processor.level = processor.level.load() * 0.9f; // fall back when the host stops processing

    const double beat = processor.beatNow.load();
    beatFlash = (float) std::pow (1.0 - (beat - std::floor (beat)), 3.0);

    const bool frozen = freeze.getToggleState();
    const float motion = processor.apvts.getRawParameterValue ("motion")->load();
    const float speed = frozen ? 0.08f : 0.5f + motion * 1.5f;
    time += 0.025f * speed;
    for (auto& p : particles)
        p.angle += p.speed * 0.025f * speed * (1.0f + energy * 2.0f);

    repaint();
}

void AuraView::paint (juce::Graphics& g)
{
    auto value = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load(); };
    const float atmos = value ("atmos");
    const auto a = look.accent, b = look.accent2;

    g.setGradientFill ({ juce::Colour (0xff111430), 0, 0, juce::Colour (0xff05060d), 0, (float) baseH, false });
    g.fillAll();

    // soft light clouds
    auto cloud = [&g] (float x, float y, float r, juce::Colour c, float alpha)
    {
        g.setGradientFill ({ c.withAlpha (alpha), x, y, c.withAlpha (0.0f), x + r, y, true });
        g.fillEllipse (x - r, y - r, r * 2, r * 2);
    };
    cloud (220 + 90 * std::sin (time * 0.31f), 170 + 50 * std::cos (time * 0.23f), 300, a, 0.13f + atmos * 0.08f);
    cloud (700 + 80 * std::cos (time * 0.27f), 300 + 60 * std::sin (time * 0.19f), 320, b, 0.11f + atmos * 0.08f);
    cloud (orbCentre.x, orbCentre.y, 170 + energy * 80 + beatFlash * 18, a.interpolatedWith (b, 0.5f), 0.20f + energy * 0.25f);

    // aurora ribbons
    for (int k = 0; k < 5; ++k)
    {
        juce::Path wave;
        const float baseY = 250.0f + (float) k * 30.0f;
        const float amp = 14.0f + atmos * 34.0f + energy * 42.0f;
        for (int x = 0; x <= baseW; x += 10)
        {
            const float fx = (float) x;
            const float y = baseY + amp * std::sin (fx * 0.008f + time * (0.7f + 0.13f * (float) k) + (float) k)
                                  * std::sin (fx * 0.0031f - time * 0.4f + (float) k * 1.7f);
            x == 0 ? wave.startNewSubPath (fx, y) : wave.lineTo (fx, y);
        }
        g.setColour (a.interpolatedWith (b, (float) k / 4.0f).withAlpha (0.10f + energy * 0.16f));
        g.strokePath (wave, juce::PathStrokeType (1.6f));
    }

    // orbiting particles
    for (const auto& p : particles)
    {
        const float r = p.radius * (0.85f + atmos * 0.25f) + std::sin (time + p.phase) * 9.0f + energy * 16.0f;
        const float x = orbCentre.x + std::cos (p.angle) * r * 1.25f;
        const float y = orbCentre.y + std::sin (p.angle) * r * 0.68f;
        const float twinkle = 0.5f + 0.5f * std::sin (time * 2.2f + p.phase);
        g.setColour (a.interpolatedWith (juce::Colours::white, twinkle * 0.6f).withAlpha (0.15f + twinkle * 0.35f + energy * 0.3f));
        const float s = p.size * (1.0f + energy * 0.8f);
        g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
    }

    // beat rings around the orb
    for (int i = 0; i < 3; ++i)
    {
        const float r = 102.0f + (float) i * 13.0f + (1.0f - beatFlash) * 12.0f;
        g.setColour (b.withAlpha (beatFlash * (0.30f - 0.08f * (float) i)));
        g.drawEllipse (orbCentre.x - r, orbCentre.y - r, r * 2, r * 2, 1.4f);
    }

    // header
    g.setOpacity (1.0f); // keep the logo solid (drawImage uses the current alpha)
    g.drawImageWithin (themedLogo, 34, 20, 230, 46,
                       juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid);

    const juce::Rectangle<float> pill (744, 28, 126, 34);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (pill, 17);
    g.setColour (a.withAlpha (0.35f + beatFlash * 0.65f));
    g.fillEllipse (758, 40, 10, 10);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (font (15.0f, true));
    g.drawText (juce::String (processor.bpmNow.load(), 1) + " BPM", 774, 28, 90, 34, juce::Justification::centred);

    // bottom panel
    g.setColour (juce::Colours::white.withAlpha (0.045f));
    g.fillRoundedRectangle (20, 470, 880, 114, 18);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (20, 470, 880, 114, 18, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (font (11.0f, true));
    g.drawText (glitchButton.getToggleState() ? "GATE STYLE" : "SYNC RATE",
                40, 488, 344, 16, juce::Justification::centred);

    // knob labels (value shown while hovering or dragging)
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        const auto r = k.slider.getBounds();
        const bool hot = k.slider.isMouseOverOrDragging();
        const auto text = hot ? k.slider.getTextFromValue (k.slider.getValue()) : k.name;
        g.setColour (juce::Colours::white.withAlpha (hot ? 0.95f : 0.6f));
        g.setFont (font (i == 0 ? 18.0f : 15.0f, true));
        const int y = i == 0 ? r.getBottom() - 14 : r.getBottom() - (i >= 9 ? 1 : -2);
        g.drawText (text, r.getX() - 20, y, r.getWidth() + 40, 20, juce::Justification::centred);
    }
}

//==============================================================================
AuraPadEditor::AuraPadEditor (AuraPadProcessor& p) : AudioProcessorEditor (p), view (p)
{
    addAndMakeVisible (view);
    setResizable (false, false);
    setSize (AuraView::baseW * 3 / 4, AuraView::baseH * 3 / 4);
}

void AuraPadEditor::resized()
{
    view.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) AuraView::baseW));
}