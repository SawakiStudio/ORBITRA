#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <iostream>

namespace
{
class SnapshotPlayHead final : public juce::AudioPlayHead
{
public:
    double ppq = 0.0;
    double bpm = 120.0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setTimeInSeconds (ppq * 60.0 / bpm);
        info.setIsPlaying (true);
        return info;
    }
};

int findPresetContaining (const juce::String& text)
{
    const auto& presets = atmos::getFactoryPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        if (juce::String (presets[(size_t) i].name).containsIgnoreCase (text))
            return i;
    return -1;
}

void processAudio (AtmosPannerAudioProcessor& processor,
                   SnapshotPlayHead& playHead,
                   int channels,
                   int blockSize,
                   int numberOfBlocks)
{
    juce::AudioBuffer<float> buffer (channels, blockSize);
    juce::MidiBuffer midi;
    const double quarterNotesPerSample = 120.0 / (60.0 * 48000.0);

    for (int block = 0; block < numberOfBlocks; ++block)
    {
        buffer.clear();
        for (int i = 0; i < blockSize; ++i)
        {
            const auto n = block * blockSize + i;
            const auto value = 0.16f * std::sin (2.0f * juce::MathConstants<float>::pi
                                                * 220.0f * (float) n / 48000.0f);
            buffer.setSample (0, i, value);
            if (channels > 1)
                buffer.setSample (1, i, value);
        }
        playHead.ppq += (double) blockSize * quarterNotesPerSample;
        processor.processBlock (buffer, midi);
    }
}

bool writePng (const juce::Image& image, const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (! stream.openedOk())
        return false;
    juce::PNGImageFormat format;
    return format.writeImageToStream (image, stream);
}

bool renderEditorSnapshot (AtmosPannerAudioProcessor& processor,
                           const juce::File& file,
                           int width,
                           int height)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    if (editor == nullptr)
        return false;

    editor->setSize (width, height);
    // One synchronous paint through the real editor. This is an in-process
    // render of our own component, not a desktop screenshot.
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    if (file.getFileName().startsWith ("11-"))
    {
        atmos::ui::ObjectView* object = nullptr;
        for (auto* child : editor->getChildren())
            if (auto* v = dynamic_cast<atmos::ui::ObjectView*> (child)) object = v;
        if (!object || !object->isVisible()) return false;
        const auto z = processor.apvts.getRawParameterValue ("objectZ")->load();
        auto dragTo = [&] (juce::Point<float> pos)
        {
            const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            juce::MouseEvent e (mouse,pos,{},0,0,0,0,0,object,object,now,pos,now,1,false);
            object->mouseDown(e);
            object->mouseUp(e);
            return std::abs(processor.apvts.getRawParameterValue ("objectX")->load()-.43f)<.002f
                && std::abs(processor.apvts.getRawParameterValue ("objectY")->load()+.25f)<.002f
                && std::abs(processor.apvts.getRawParameterValue ("objectZ")->load()-z)<.001f;
        };
        const auto iso = object->room();
        if (!dragTo (iso({.43f,-.25f,z}))) return false;
        bool switched = false;
        for (auto* child : object->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (child))
                if (b->getButtonText()=="TOP VIEW") { b->onClick(); switched=true; break; }
        if (!switched) return false;
        processor.applyPreset (findPresetContaining("IMPACT WAKE"));
        if (!writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.f),
                       file.getSiblingFile ("14-plan.png"))) return false;
        if (!dragTo ({343.f+181.f*.43f,253.f+181.f*.25f})) return false;
        std::cout << "Object 3D and plan drag: PASSED\n";
    }
    const auto ok = writePng (image, file);
    std::cout << (ok ? "wrote " : "FAILED ") << file.getFullPathName() << "\n";
    return ok;
}

struct Scenario
{
    const char* filename;
    const char* presetText;
    atmos::OutputLayout layout;
    double ppq;
    int width;
    int height;
    int blocks;
    int bypassChannel;
};

juce::AudioChannelSet channelSetForLayout (atmos::OutputLayout layout)
{
    switch (layout)
    {
        case atmos::OutputLayout::Binaural:    return juce::AudioChannelSet::stereo();
        case atmos::OutputLayout::SevenOneFour: return juce::AudioChannelSet::create7point1point4();
        case atmos::OutputLayout::SevenOneTwo:  return juce::AudioChannelSet::create7point1point2();
        case atmos::OutputLayout::FiveOneFour:  return juce::AudioChannelSet::create5point1point4();
        case atmos::OutputLayout::FiveOneTwo:   return juce::AudioChannelSet::create5point1point2();
        case atmos::OutputLayout::SevenOne:     return juce::AudioChannelSet::create7point1();
        case atmos::OutputLayout::FiveOne:      return juce::AudioChannelSet::create5point1();
        default:                                return juce::AudioChannelSet::stereo();
    }
}

bool checkOrbitInteraction (const juce::File& outputDirectory)
{
    AtmosPannerAudioProcessor processor;
    SnapshotPlayHead playHead;
    processor.setPlayHead (&playHead);
    juce::AudioProcessor::BusesLayout busesLayout;
    busesLayout.inputBuses.add (juce::AudioChannelSet::stereo());
    busesLayout.outputBuses.add (juce::AudioChannelSet::create7point1point2());
    if (! processor.setBusesLayout (busesLayout))
        return false;
    processor.applyPreset (findPresetContaining ("TELEPORT / 2 BARS"));
    processor.prepareToPlay (48000.0, 1024);
    playHead.ppq = 2.7;
    processAudio (processor, playHead, 10, 1024, 4);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    if (editor == nullptr)
        return false;
    editor->setSize (1120, 740);

    atmos::ui::PannerStage* stage = nullptr;
    for (int i = 0; i < editor->getNumChildComponents(); ++i)
        if (auto* candidate = dynamic_cast<atmos::ui::PannerStage*> (
                editor->getChildComponent (i)))
            stage = candidate;
    if (stage == nullptr)
    {
        std::cout << "FAILED to find the 3D PannerStage for the orbit check\n";
        return false;
    }

    const auto azBefore = processor.apvts.getRawParameterValue (atmos::paramIds::azimuth)->load();
    const auto elBefore = processor.apvts.getRawParameterValue (atmos::paramIds::elevation)->load();
    const auto before = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);

    const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> start { 45.0f, 135.0f };
    const juce::Point<float> end { 135.0f, 150.0f };
    juce::MouseEvent down (mouse, start, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f,
                           0.0f, 0.0f, stage, stage, now, start, now, 1, false);
    juce::MouseEvent drag (mouse, end, juce::ModifierKeys(), 0.5f, 0.0f, 0.0f,
                           0.0f, 0.0f, stage, stage, now, start, now, 1, true);
    stage->mouseDown (down);
    stage->mouseDrag (drag);
    stage->mouseUp (drag);

    const auto after = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    const auto movedObject = std::abs (
        processor.apvts.getRawParameterValue (atmos::paramIds::azimuth)->load() - azBefore) > 0.01f
        || std::abs (
        processor.apvts.getRawParameterValue (atmos::paramIds::elevation)->load() - elBefore) > 0.01f;
    if (movedObject)
    {
        std::cout << "FAILED: orbit drag changed the object position instead of the camera\n";
        return false;
    }

    long long changedPixels = 0;
    for (int y = 0; y < after.getHeight(); y += 3)
        for (int x = 0; x < after.getWidth(); x += 3)
        {
            const auto a = before.getPixelAt (x, y);
            const auto b = after.getPixelAt (x, y);
            if (std::abs (a.getRed() - b.getRed())
                    + std::abs (a.getGreen() - b.getGreen())
                    + std::abs (a.getBlue() - b.getBlue()) > 20)
                ++changedPixels;
        }

    const auto wrote = writePng (after, outputDirectory.getChildFile (
        "08-orbit-rotated-712.png"));
    const auto passed = changedPixels > 2000 && wrote;
    std::cout << (passed ? "3D view orbit drag: PASSED" : "3D view orbit drag: FAILED")
              << " (changed sample pixels " << changedPixels << ")\n";
    return passed;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    auto outputDirectory = juce::File::getCurrentWorkingDirectory().getChildFile ("docs/screenshots");
    if (argc > 1)
        outputDirectory = juce::File (juce::String::fromUTF8 (argv[1]));
    outputDirectory.createDirectory();
    std::cout << "Rendering editor snapshots into " << outputDirectory.getFullPathName() << "\n";

    const Scenario scenarios[] = {
        { "13-compact.png", "PAD TIDE", atmos::OutputLayout::Binaural, 2.9, 1010, 690, 3, -1 },
        { "11-phrase.png", "IMPACT WAKE", atmos::OutputLayout::Binaural, 2.9, 1120, 740, 3, -1 },
        { "12-phrase.png", "CHOIR L", atmos::OutputLayout::SevenOneTwo, 18.2, 1010, 690, 4, -1 },
        { "09-object.png", "ORBIT", atmos::OutputLayout::Binaural, 6.2, 1120, 740, 4, -1 },
        { "01-manual-binaural.png", "WIDE & DIFFUSE", atmos::OutputLayout::Binaural, 0.0, 1120, 740, 4, -1 },
        { "02-automation-orbit.png", "ORBIT", atmos::OutputLayout::Binaural, 6.2, 1120, 740, 4, -1 },
        { "03-speakers-714.png", "OVERHEAD ORBIT", atmos::OutputLayout::SevenOneFour, 3.3, 1120, 740, 4, -1 },
        { "04-compact.png", "REAR LEFT", atmos::OutputLayout::Binaural, 0.0, 1010, 690, 3, -1 },
        { "05-logic-bed-712.png", "OVERHEAD ORBIT", atmos::OutputLayout::SevenOneTwo, 5.1, 1120, 740, 4, -1 },
        { "06-jump-teleport-712.png", "TELEPORT / 2 BARS", atmos::OutputLayout::SevenOneTwo, 2.7, 1120, 740, 4, -1 },
        { "07-bypass-centre-712.png", "TELEPORT / 2 BARS", atmos::OutputLayout::SevenOneTwo, 2.7, 1120, 740, 4, 2 }
    };

    bool allOk = true;
    for (const auto& scenario : scenarios)
    {
        AtmosPannerAudioProcessor processor;
        SnapshotPlayHead playHead;
        processor.setPlayHead (&playHead);

        const auto layout = atmos::getLayoutInfo ((int) scenario.layout);
        if (scenario.layout != atmos::OutputLayout::Binaural)
        {
            juce::AudioProcessor::BusesLayout layout;
            layout.inputBuses.add (juce::AudioChannelSet::stereo());
            layout.outputBuses.add (channelSetForLayout (scenario.layout));
            if (! processor.setBusesLayout (layout))
            {
                std::cout << "FAILED to set layout for " << scenario.filename << "\n";
                allOk = false;
                continue;
            }
        }

        const auto presetIndex = findPresetContaining (scenario.presetText);
        if (presetIndex < 0)
        {
            std::cout << "FAILED to find preset: " << scenario.presetText << "\n";
            allOk = false;
            continue;
        }

        if (juce::String (scenario.filename).startsWith ("13-") || juce::String (scenario.filename).startsWith ("09-") || juce::String (scenario.filename).startsWith ("11-"))
            processor.apvts.getParameter ("objectMode")->setValueNotifyingHost (1);
        processor.applyPreset (presetIndex);
        if (scenario.bypassChannel >= 0 && scenario.bypassChannel < atmos::kSpeakerCount)
            if (auto* param = processor.apvts.getParameter (
                    atmos::paramIds::channelBypassIds[scenario.bypassChannel]))
                param->setValueNotifyingHost (1.0f);
        processor.prepareToPlay (48000.0, 1024);
        playHead.ppq = scenario.ppq;
        processAudio (processor, playHead, layout.numChannels, 1024, scenario.blocks);

        allOk = renderEditorSnapshot (processor, outputDirectory.getChildFile (scenario.filename),
                                      scenario.width, scenario.height)
             && allOk;
        processor.setPlayHead (nullptr);
    }

    allOk = checkOrbitInteraction (outputDirectory) && allOk;
    std::cout << (allOk ? "All snapshots rendered.\n" : "Some snapshots failed.\n");
    return allOk ? 0 : 1;
}
