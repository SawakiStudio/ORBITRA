#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <iostream>

namespace
{
double energy (const juce::AudioBuffer<float>& buffer, int channel)
{
    double sum = 0.0;
    const auto* data = buffer.getReadPointer (channel);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
        sum += (double) data[i] * (double) data[i];
    return sum;
}

void fillSine (juce::AudioBuffer<float>& buffer, int inputChannels, int outputChannels)
{
    buffer.clear();
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto value = 0.12f * std::sin (2.0f * juce::MathConstants<float>::pi * 330.0f
                                            * (float) i / 48000.0f);
        for (int c = 0; c < inputChannels; ++c)
            buffer.setSample (c, i, value);
        juce::ignoreUnused (outputChannels);
    }
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2)
    {
        std::cout << "usage: AtmosPannerHostCheck <path-to-VST3>\n";
        return 2;
    }

    const auto path = juce::String::fromUTF8 (argv[1]);
    std::cout << "Host-loading " << path << "\n";

    juce::VST3PluginFormat vst3Format;
    #if JUCE_PLUGINHOST_AU
    juce::AudioUnitPluginFormat auFormat;
    #endif
    juce::AudioPluginFormat* format = &vst3Format;
    bool isAu = false;
    #if JUCE_PLUGINHOST_AU
    if (path.containsIgnoreCase ("component") || path.startsWith ("AudioUnit:"))
    {
        format = &auFormat;
        isAu = true;
    }
    #endif

    juce::PluginDescription description;
    std::unique_ptr<juce::AudioPluginInstance> instance;
    juce::String error;

    if (isAu)
    {
        // JUCE's AU host scans via the component manager. Constructing the
        // probe description directly also works for a component in the user
        // Components folder, and avoids a synchronous scan of every AudioUnit.
        description.fileOrIdentifier = path;
        description.uniqueId = description.deprecatedUid = 0;
        instance = format->createInstanceFromDescription (description, 48000.0, 512, error);
        if (instance == nullptr)
        {
            std::cout << "FAIL: AU instantiation: " << error << "\n";
            return 1;
        }
        description = instance->getPluginDescription();
    }
    else
    {
        juce::OwnedArray<juce::PluginDescription> descriptions;
        format->findAllTypesForFile (descriptions, path);
        if (descriptions.isEmpty())
        {
            std::cout << "FAIL: no VST3 plugin description found\n";
            return 1;
        }
        description = *descriptions[0];
    }

    std::cout << "  found: " << description.name << "  /  " << description.manufacturerName
              << "  /  " << description.pluginFormatName << "\n";
    if (description.name != "ORBITRA" || description.manufacturerName != "Sawaki Studio")
    {
        std::cout << "FAIL: unexpected plugin metadata\n";
        return 1;
    }

    if (instance == nullptr)
        instance = format->createInstanceFromDescription (description, 48000.0, 512, error);
    if (instance == nullptr)
    {
        std::cout << "FAIL: createInstanceFromDescription: " << error << "\n";
        return 1;
    }

    std::cout << "  loaded: " << instance->getName() << "  /  "
              << instance->getParameters().size() << " parameters, "
              << instance->getTotalNumInputChannels() << " in, "
              << instance->getTotalNumOutputChannels() << " out\n";

    if (instance->getParameters().size() < 9)
    {
        std::cout << "FAIL: expected at least 9 automatable parameters\n";
        return 1;
    }

    // ------------------------------------------------ stereo default layout
    instance->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> stereo (2, 4096);
    juce::MidiBuffer midi;
    fillSine (stereo, 2, 2);
    instance->processBlock (stereo, midi);
    const auto stereoEnergy = energy (stereo, 0) + energy (stereo, 1);
    if (stereoEnergy < 1.0e-2)
    {
        std::cout << "FAIL: VST3 stereo output is silent, energy=" << stereoEnergy << "\n";
        return 1;
    }
    std::cout << "  stereo processing: energy=" << stereoEnergy << " OK\n";

    // ------------------------------------------- 7.1.4 surround bus layout
    instance->releaseResources();
    juce::AudioProcessor::BusesLayout surroundLayout;
    surroundLayout.inputBuses.add (juce::AudioChannelSet::stereo());
    surroundLayout.outputBuses.add (juce::AudioChannelSet::create7point1point4());
    if (! instance->setBusesLayout (surroundLayout))
    {
        std::cout << "FAIL: VST3 wrapper rejected stereo -> 7.1.4 layout\n";
        return 1;
    }
    std::cout << "  layout after request: " << instance->getTotalNumInputChannels() << " in, "
              << instance->getTotalNumOutputChannels() << " out, "
              << instance->getBusesLayout().getMainOutputChannelSet().getDescription() << "\n";
    instance->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> surround (12, 4096);
    fillSine (surround, 2, 12);
    instance->processBlock (surround, midi);

    double total = 0.0;
    double centre = 0.0;
    double lfe = 0.0;
    for (int c = 0; c < 12; ++c)
    {
        const auto e = energy (surround, c);
        total += e;
        if (c == 2) centre = e;
        if (c == 3) lfe = e;
        std::cout << "    ch " << c << ": " << e << "\n";
    }
    if (total < 1.0e-2 || centre < total * 0.8 || lfe > 1.0e-9)
    {
        std::cout << "FAIL: surround routing total=" << total << " centre=" << centre
                  << " lfe=" << lfe << "\n";
        return 1;
    }
    std::cout << "  surround processing: centre=" << (100.0 * centre / total)
              << "% of energy, LFE=" << lfe << " OK\n";

    // ----------------------------------------- state round-trip through host
    juce::MemoryBlock state;
    instance->getStateInformation (state);
    if (state.getSize() == 0)
    {
        std::cout << "FAIL: empty VST3 state\n";
        return 1;
    }
    instance->setStateInformation (state.getData(), (int) state.getSize());
    std::cout << "  state round-trip: " << state.getSize() << " bytes OK\n";

    // ------------------------------------ host-visible automation is live
    juce::AudioProcessorParameter* azimuth = nullptr;
    for (auto* parameter : instance->getParameters())
        if (parameter->getName (64) == "Azimuth")
            azimuth = parameter;
    if (azimuth == nullptr)
    {
        std::cout << "FAIL: host does not expose the Azimuth parameter\n";
        return 1;
    }
    azimuth->beginChangeGesture();
    azimuth->setValueNotifyingHost (1.0f);
    azimuth->endChangeGesture();
    juce::AudioProcessor::BusesLayout stereoLayout;
    stereoLayout.inputBuses.add (juce::AudioChannelSet::stereo());
    stereoLayout.outputBuses.add (juce::AudioChannelSet::stereo());
    instance->releaseResources();
    if (! instance->setBusesLayout (stereoLayout))
    {
        std::cout << "FAIL: could not restore stereo layout for automation check\n";
        return 1;
    }
    instance->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> hardRight (2, 4096);
    fillSine (hardRight, 2, 2);
    instance->processBlock (hardRight, midi);
    const auto right = energy (hardRight, 1);
    const auto left = energy (hardRight, 0);
    if (right <= left * 1.05)
    {
        std::cout << "FAIL: host automation of azimuth to +180 did not change the image: L="
                  << left << " R=" << right << "\n";
        return 1;
    }
    std::cout << "  automation: azimuth 100% -> L=" << left << " R=" << right << " OK\n";

    std::cout << "\nHost validation passed.\n";
    return 0;
}
