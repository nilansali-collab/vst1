#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Activation.h"
#include "PadEngine.h"

#ifndef EVOLUNE_VERSION
 #define EVOLUNE_VERSION "1.0.0"
#endif

class AuraPadProcessor : public juce::AudioProcessor
{
public:
    static constexpr char activationProductId[] = "com.heavencode.evolune.v" EVOLUNE_VERSION;

    AuraPadProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Evolune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    bool isActivated() const noexcept { return activated.load (std::memory_order_relaxed); }
    juce::String getCopyId() const { return machineCopyId; }
    juce::String getActivationError() const { return activationError; }
    bool activateWithCode (const juce::String& suppliedCode, juce::String& error);
    juce::File getActivationFile() const;

    // read by the editor for the animations
    std::atomic<float> level { 0.0f };
    std::atomic<float> bpmNow { 120.0f };
    std::atomic<double> beatNow { 0.0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    aura::Engine engine;
    juce::AudioBuffer<float> work;
    double freeBeat = 0.0;
    juce::String machineCopyId, activationError;
    std::atomic<bool> activated { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AuraPadProcessor)
};
