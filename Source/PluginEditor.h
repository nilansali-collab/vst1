#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class EvoluneAboutOverlay final : public juce::Component
{
public:
    EvoluneAboutOverlay (juce::String version, juce::Image brandLogo, juce::Image productLogo);
    std::function<void()> onClose;
    void setLogoImage (juce::Image);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String projectVersion;
    juce::Image brandLogo, productLogo;
    juce::TextButton closeButton { "x" };
};

class EvoluneActivationOverlay final : public juce::Component
{
public:
    explicit EvoluneActivationOverlay (AuraPadProcessor&);
    std::function<void()> onActivated;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AuraPadProcessor& processor;
    juce::TextEditor copyId, activationCode;
    juce::TextButton copyButton { "COPY ID" }, pasteButton { "PASTE" },
                      activateButton { "ACTIVATE" };
    juce::Label status;
};

class EvoluneAboutButton final : public juce::Button
{
public:
    EvoluneAboutButton();
    void paintButton (juce::Graphics&, bool mouseOver, bool buttonDown) override;
};

class GlitchModeButton final : public juce::Button
{
public:
    GlitchModeButton();
    void paintButton (juce::Graphics&, bool mouseOver, bool buttonDown) override;
};

// Glowing arc knobs
class AuraLook : public juce::LookAndFeel_V4
{
public:
    AuraLook();
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Colour accent { 0xff8ec5ff }, accent2 { 0xffd6a8ff };
};

class AuraView : public juce::Component, private juce::Timer
{
public:
    explicit AuraView (AuraPadProcessor&);
    ~AuraView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 920, baseH = 600;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::String name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Chips
    {
        juce::OwnedArray<juce::TextButton> buttons;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    struct Particle { float angle, radius, speed, size, phase; };

    void timerCallback() override;
    void addKnob (int index, const char* id, const char* name);
    void buildChips (Chips&, const char* id, int radioGroup);
    void setMainControlsVisible (bool);

    AuraPadProcessor& processor;
    EvoluneActivationOverlay activationOverlay;
    AuraLook look;
    juce::Image logo, themedLogo, brandLogo;
    int logoMode = 0;

    std::array<Knob, 14> knobs;
    Chips modes, rates, gateStyles;
    juce::TextButton freeze { "FREEZE" };
    GlitchModeButton glitchButton;
    EvoluneAboutButton aboutButton;
    std::unique_ptr<EvoluneAboutOverlay> aboutOverlay;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateEnabledAttachment;

    std::vector<Particle> particles;
    float time = 0.0f, energy = 0.0f, beatFlash = 0.0f;
};

class AuraPadEditor : public juce::AudioProcessorEditor
{
public:
    explicit AuraPadEditor (AuraPadProcessor&);
    void resized() override;

private:
    AuraView view;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AuraPadEditor)
};
