#include "PluginProcessor.h"
#include "PluginEditor.h"

AuraPadProcessor::AuraPadProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AuraPad", createLayout())
{
    std::string id, error;
    if (! evolune_activation::getMachineCopyId (id, error))
    {
        activationError = error;
        return;
    }

    machineCopyId = id;
    const auto file = getActivationFile();
    if (! file.existsAsFile())
        return;

    if (evolune_activation::verifyCode (activationProductId, machineCopyId.toStdString(),
                                        file.loadFileAsString().trim().toStdString(), error))
        activated.store (true, std::memory_order_relaxed);
    else
        activationError = "Saved activation code is invalid for this PC.";
}

juce::AudioProcessorValueTreeState::ParameterLayout AuraPadProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = [&layout] (const char* id, const char* name, float def, float max = 1.0f)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, max), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    };

    percent ("atmos", "Atmosphere", 0.5f);
    percent ("pad", "Pad", 0.7f);
    percent ("size", "Size", 0.55f);
    percent ("shimmer", "Shimmer", 0.3f);
    percent ("tone", "Tone", 0.55f);
    percent ("motion", "Motion", 0.4f);
    percent ("texture", "Texture", 0.15f);
    percent ("echo", "Echo", 0.2f);
    percent ("pulse", "Pulse", 0.25f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "alien", 1 }, "Angel", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bubbles", 1 }, "Bubbles", juce::NormalisableRange<float> (0.0f, 1.0f, 0.25f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int)
            {
                static const char* rates[] = { "Off", "1/2x", "1x", "2x", "3x" };
                return juce::String (rates[juce::jlimit (0, 4, juce::roundToInt (v * 4.0f))]);
            })));
    percent ("width", "Width", 1.0f, 1.5f);
    percent ("mix", "Mix", 0.5f);

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output", juce::NormalisableRange<float> (-18.0f, 12.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 1) + " dB"; })));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Mode",
        juce::StringArray { "Heaven", "Warm", "Ocean", "Space", "Dark", "Lo-Fi" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "rate", 1 }, "Sync Rate",
        juce::StringArray { "1/1", "1/2", "1/4", "1/8", "1/16" }, 2));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "gateStyle", 1 }, "Gate Style",
        juce::StringArray { "Steady", "Alternate", "Stutter", "Triplet", "Glitch" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gateEnabled", 1 }, "Gate Enabled", false));

    return layout;
}

void AuraPadProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    work.setSize (2, juce::jmax (samplesPerBlock, 8192));
}

bool AuraPadProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void AuraPadProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    if (! isActivated())
    {
        buffer.clear();
        midiMessages.clear();
        level.store (0.0f, std::memory_order_relaxed);
        return;
    }

    const int total = buffer.getNumSamples();
    if (total == 0 || buffer.getNumChannels() == 0)
        return;

    auto value = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    aura::Params p;
    p.atmos = value ("atmos");     p.pad = value ("pad");         p.size = value ("size");
    p.shimmer = value ("shimmer"); p.tone = value ("tone");       p.motion = value ("motion");
    p.texture = value ("texture"); p.echo = value ("echo");       p.pulse = value ("pulse");
    p.angel = value ("alien");     p.bubbles = value ("bubbles");
    p.width = value ("width");     p.mix = value ("mix");         p.outputDb = value ("output");
    p.mode = (int) value ("mode"); p.rate = (int) value ("rate");
    p.gateStyle = (int) value ("gateStyle");
    p.freeze = value ("freeze") > 0.5f; p.gateEnabled = value ("gateEnabled") > 0.5f;

    double bpm = 120.0, ppq = -1.0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = *b;
            if (pos->getIsPlaying())
                if (auto q = pos->getPpqPosition())
                    ppq = juce::jmax (0.0, *q);
        }

    const bool monoIn = getTotalNumInputChannels() < 2 || buffer.getNumChannels() < 2;

    // process in chunks so that any host block size works without allocating
    for (int start = 0; start < total; start += work.getNumSamples())
    {
        const int n = juce::jmin (total - start, work.getNumSamples());
        work.copyFrom (0, 0, buffer, 0, start, n);
        work.copyFrom (1, 0, buffer, monoIn ? 0 : 1, start, n);

        const double chunkPpq = ppq < 0 ? -1.0 : ppq + start * bpm / (60.0 * getSampleRate());
        engine.process (work.getWritePointer (0), work.getWritePointer (1), n, p, bpm, chunkPpq);

        for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
            buffer.copyFrom (ch, start, work, ch, 0, n);
    }

    level = juce::jmax (buffer.getMagnitude (0, total), level.load() * 0.85f);
    bpmNow = (float) bpm;
    freeBeat = ppq >= 0 ? ppq : freeBeat + total * bpm / (60.0 * getSampleRate());
    beatNow = freeBeat;
}

juce::File AuraPadProcessor::getActivationFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("HeavenCode")
        .getChildFile ("Evolune")
        .getChildFile (EVOLUNE_VERSION)
        .getChildFile ("activation.dat");
}

bool AuraPadProcessor::activateWithCode (const juce::String& suppliedCode, juce::String& error)
{
    if (machineCopyId.isEmpty())
    {
        error = activationError.isNotEmpty() ? activationError : "Plugin Copy ID is unavailable.";
        return false;
    }

    const auto code = suppliedCode.trim().toUpperCase();
    std::string verificationError;
    if (! evolune_activation::verifyCode (activationProductId, machineCopyId.toStdString(),
                                           code.toStdString(), verificationError))
    {
        error = verificationError;
        return false;
    }

    const auto file = getActivationFile();
    const auto directoryResult = file.getParentDirectory().createDirectory();
    if (directoryResult.failed())
    {
        error = "Could not save activation: " + directoryResult.getErrorMessage();
        return false;
    }
    if (! file.replaceWithText (code))
    {
        error = "Could not save the activation code.";
        return false;
    }

    activationError.clear();
    activated.store (true, std::memory_order_relaxed);
    return true;
}

void AuraPadProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AuraPadProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AuraPadProcessor::createEditor() { return new AuraPadEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AuraPadProcessor(); }
