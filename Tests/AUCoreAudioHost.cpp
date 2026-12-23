// Native CoreAudio/AudioToolbox smoke test for the installed ORBITRA AU.
// This deliberately does not link JUCE: it exercises the same AudioUnit API
// path a DAW host uses, including Logic's Atmos 7.1.2 and 7.1.4 layout tags.

#include <AudioToolbox/AudioToolbox.h>
#include <cmath>
#include <dlfcn.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
AudioComponent localComponent = nullptr;
double phase = 0.0;

OSStatus inputCallback (void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*,
                        UInt32, UInt32 frames, AudioBufferList* ioData)
{
    for (UInt32 buffer = 0; buffer < ioData->mNumberBuffers; ++buffer)
    {
        auto* data = static_cast<float*> (ioData->mBuffers[buffer].mData);
        if (data == nullptr)
            return -1;
        for (UInt32 i = 0; i < frames; ++i)
            data[i] = 0.12f * (float) std::sin (2.0 * M_PI * 330.0 * (phase + i) / 48000.0);
    }
    phase += frames;
    return noErr;
}

void printStatus (const char* what, OSStatus status)
{
    std::printf ("  %-44s %d%s\n", what, (int) status, status == noErr ? "" : "  <-- FAILED");
}

AudioUnit makeUnit (AudioChannelLayoutTag outputLayoutTag,
                    UInt32 outputChannels,
                    UInt32 inputChannels)
{
    AudioComponentDescription description {};
    description.componentType = kAudioUnitType_Effect;
    description.componentSubType = 'Atmp';
    description.componentManufacturer = 'WshP';
    AudioComponent component = localComponent ? localComponent : AudioComponentFindNext (nullptr, &description);
    if (component == nullptr)
    {
        std::printf ("  component not registered. Run scripts/install.sh and restart Logic.\n");
        return nullptr;
    }

    AudioUnit unit = nullptr;
    auto status = AudioComponentInstanceNew (component, &unit);
    if (status != noErr)
    {
        std::printf ("  AudioComponentInstanceNew failed: %d\n", (int) status);
        return nullptr;
    }

    AudioStreamBasicDescription input {};
    input.mSampleRate = 48000.0;
    input.mFormatID = kAudioFormatLinearPCM;
    input.mFormatFlags = kAudioFormatFlagsNativeFloatPacked
                       | kAudioFormatFlagIsNonInterleaved
                       | kAudioFormatFlagsNativeEndian;
    input.mFramesPerPacket = 1;
    input.mBytesPerPacket = 4;
    input.mBytesPerFrame = 4;
    input.mBitsPerChannel = 32;
    input.mChannelsPerFrame = inputChannels;
    auto output = input;
    output.mChannelsPerFrame = outputChannels;

    status = AudioUnitSetProperty (unit, kAudioUnitProperty_StreamFormat,
                                   kAudioUnitScope_Input, 0, &input, sizeof (input));
    if (status != noErr)
    {
        std::printf ("  set input stream format failed: %d\n", (int) status);
        AudioComponentInstanceDispose (unit);
        return nullptr;
    }
    status = AudioUnitSetProperty (unit, kAudioUnitProperty_StreamFormat,
                                   kAudioUnitScope_Output, 0, &output, sizeof (output));
    if (status != noErr)
    {
        std::printf ("  set output stream format failed: %d\n", (int) status);
        AudioComponentInstanceDispose (unit);
        return nullptr;
    }

    AudioChannelLayout inputLayout {};
    inputLayout.mChannelLayoutTag = inputChannels == 1
        ? kAudioChannelLayoutTag_Mono
        : kAudioChannelLayoutTag_Stereo;
    AudioChannelLayout outputLayout {};
    outputLayout.mChannelLayoutTag = outputLayoutTag;
    AudioUnitSetProperty (unit, kAudioUnitProperty_AudioChannelLayout,
                          kAudioUnitScope_Input, 0, &inputLayout, sizeof (inputLayout));
    AudioUnitSetProperty (unit, kAudioUnitProperty_AudioChannelLayout,
                          kAudioUnitScope_Output, 0, &outputLayout, sizeof (outputLayout));

    UInt32 maxFrames = 8192;
    AudioUnitSetProperty (unit, kAudioUnitProperty_MaximumFramesPerSlice,
                          kAudioUnitScope_Global, 0, &maxFrames, sizeof (maxFrames));
    AURenderCallbackStruct callback {};
    callback.inputProc = inputCallback;
    AudioUnitSetProperty (unit, kAudioUnitProperty_SetRenderCallback,
                          kAudioUnitScope_Input, 0, &callback, sizeof (callback));
    return unit;
}

AudioUnitParameterID findParameter (AudioUnit unit, const char* wantedName)
{
    UInt32 listSize = 0;
    if (AudioUnitGetPropertyInfo (unit, kAudioUnitProperty_ParameterList,
                                  kAudioUnitScope_Global, 0, &listSize, nullptr) != noErr
        || listSize == 0)
        return 0;

    std::vector<AudioUnitParameterID> ids (listSize / sizeof (AudioUnitParameterID));
    if (AudioUnitGetProperty (unit, kAudioUnitProperty_ParameterList,
                              kAudioUnitScope_Global, 0, ids.data(), &listSize) != noErr)
        return 0;

    for (const auto id : ids)
    {
        AudioUnitParameterInfo info {};
        UInt32 infoSize = sizeof (info);
        if (AudioUnitGetProperty (unit, kAudioUnitProperty_ParameterInfo,
                                  kAudioUnitScope_Global, id, &info, &infoSize) == noErr
            && std::strcmp (info.name, wantedName) == 0)
            return id;
    }
    return 0;
}

bool renderAndMeasure (AudioUnit unit,
                       UInt32 outputChannels,
                       UInt32 frames,
                       std::vector<double>& energies)
{
    AudioBufferList* outputList = static_cast<AudioBufferList*> (
        std::calloc (1, sizeof (AudioBufferList)
                        + (outputChannels - 1) * sizeof (AudioBuffer)));
    if (outputList == nullptr)
        return false;
    outputList->mNumberBuffers = outputChannels;
    std::vector<std::vector<float>> buffers (outputChannels, std::vector<float> (frames));
    for (UInt32 c = 0; c < outputChannels; ++c)
    {
        outputList->mBuffers[c].mNumberChannels = 1;
        outputList->mBuffers[c].mDataByteSize = frames * sizeof (float);
        outputList->mBuffers[c].mData = buffers[c].data();
    }

    AudioUnitRenderActionFlags flags = 0;
    AudioTimeStamp timestamp {};
    timestamp.mSampleTime = 0.0;
    timestamp.mFlags = kAudioTimeStampSampleTimeValid;
    const auto status = AudioUnitRender (unit, &flags, &timestamp, 0, frames, outputList);
    if (status != noErr)
    {
        std::printf ("  AudioUnitRender failed: %d\n", (int) status);
        std::free (outputList);
        return false;
    }

    energies.assign (outputChannels, 0.0);
    for (UInt32 c = 0; c < outputChannels; ++c)
        for (const auto sample : buffers[c])
            energies[c] += (double) sample * (double) sample;
    std::free (outputList);
    return true;
}

int runLayoutTest (const char* name,
                   AudioChannelLayoutTag layoutTag,
                   UInt32 channels,
                   UInt32 inputChannels,
                   float azimuth,
                   float elevation,
                   UInt32 expectedDominantChannel)
{
    std::printf ("\n[%s] input %u ch, output %u ch, az %.0f deg, el %.0f deg\n", name,
                 (unsigned) inputChannels, (unsigned) channels,
                 (double) azimuth, (double) elevation);
    auto unit = makeUnit (layoutTag, channels, inputChannels);
    if (unit == nullptr)
        return 1;

    const auto initStatus = AudioUnitInitialize (unit);
    printStatus ("AudioUnitInitialize", initStatus);
    if (initStatus != noErr)
    {
        AudioComponentInstanceDispose (unit);
        return 1;
    }

    // As in a DAW, automation is written after the AudioUnit is initialized.
    if (azimuth != 0.0f || elevation != 0.0f)
    {
        const auto azimuthId = findParameter (unit, "Azimuth");
        const auto elevationId = findParameter (unit, "Elevation");
        if (azimuthId == 0 || elevationId == 0)
        {
            std::printf ("  could not find Azimuth/Elevation parameters (found %u, %u)\n",
                         (unsigned) azimuthId, (unsigned) elevationId);
            AudioComponentInstanceDispose (unit);
            return 1;
        }
        // JUCE's AUv2 wrapper uses normalised values on the AudioUnit parameter
        // interface (as Logic automation does), even though the parameter's
        // displayed unit is degrees.
        const auto normalisedAzimuth = (azimuth + 180.0f) / 360.0f;
        const auto normalisedElevation = elevation / 90.0f;
        const auto setAz = AudioUnitSetParameter (unit, azimuthId, kAudioUnitScope_Global,
                                                   0, normalisedAzimuth, 0);
        const auto setEl = AudioUnitSetParameter (unit, elevationId, kAudioUnitScope_Global,
                                                   0, normalisedElevation, 0);
        printStatus ("set Azimuth parameter", setAz);
        printStatus ("set Elevation parameter", setEl);
        if (setAz != noErr || setEl != noErr)
        {
            AudioComponentInstanceDispose (unit);
            return 1;
        }
        Float32 readAz = 0.0f, readEl = 0.0f;
        AudioUnitGetParameter (unit, azimuthId, kAudioUnitScope_Global, 0, &readAz);
        AudioUnitGetParameter (unit, elevationId, kAudioUnitScope_Global, 0, &readEl);
        std::printf ("  readback Azimuth=%.1f, Elevation=%.1f\n",
                     (double) readAz, (double) readEl);
    }

    std::vector<double> energies;
    // 8192 frames at 48k gives parameter smoothing and the 45 ms control ramp
    // plenty of time to settle.
    const auto rendered = renderAndMeasure (unit, channels, 8192, energies);
    double total = 0.0;
    for (const auto e : energies)
        total += e;
    for (UInt32 c = 0; c < channels; ++c)
        std::printf ("  ch %2u  %10.6f\n", (unsigned) c, energies[c]);

    const auto dominant = energies[expectedDominantChannel];
    const auto lfe = energies[3];
    const bool passed = rendered && total > 1.0
                     && dominant > total * 0.78
                     && lfe < 1.0e-9;
    std::printf ("  dominant channel %u: %.1f%% of energy; LFE %.9f -> %s\n",
                 (unsigned) expectedDominantChannel,
                 total > 0.0 ? 100.0 * dominant / total : 0.0, lfe,
                 passed ? "PASS" : "FAIL");

    AudioUnitUninitialize (unit);
    AudioComponentInstanceDispose (unit);
    return passed ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    // Load an uninstalled build for this process only.
    if (argc == 2)
    {
        auto* lib = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
        if (!lib) { std::puts (dlerror()); return 1; }
        auto factory = (AudioComponentFactoryFunction) dlsym (lib, "ORBITRAAUFactory");
        if (!factory) { puts (dlerror()); return 1; }
        AudioComponentDescription desc { kAudioUnitType_Effect, 'Atmp', 'WshP', 0, 0 };
        localComponent = AudioComponentRegister (&desc, CFSTR ("WishPool: Local Test"), 0x10700, factory);
        if (!localComponent) { puts ("register failed"); return 1; }
    }

    phase = 0.0;
    std::printf ("ORBITRA native CoreAudio AU host check\n");
    std::printf ("==========================================\n");

    int failures = 0;
    for (UInt32 n : {1u, 2u})
    {
        auto unit = makeUnit (n == 1 ? kAudioChannelLayoutTag_Mono : kAudioChannelLayoutTag_Stereo, n, n);
        if (!unit || AudioUnitInitialize (unit) != noErr) return 1;
        auto mode = findParameter (unit, "Object Dry Through");
        auto x = findParameter (unit, "Object Left-Right");
        std::vector<double> energies;
        phase = 0;
        bool ok = mode && x && !AudioUnitSetParameter (unit, mode, kAudioUnitScope_Global, 0, 1, 0)
                && !AudioUnitSetParameter (unit, x, kAudioUnitScope_Global, 0, .25f, 0)
                && renderAndMeasure (unit, n, 512, energies);
        double expected = 0;
        for (int i=0; i<512; ++i)
            expected += std::pow (.12 * std::sin (2 * M_PI * 330 * i / 48000.), 2);
        for (auto energy : energies) ok &= std::abs (energy-expected) < .0001;
        std::printf ("Object %u ch dry: %s\n", n, ok ? "PASS" : "FAIL");
        failures += ok ? 0 : 1;
        AudioUnitUninitialize (unit);
        AudioComponentInstanceDispose (unit);
    }
    phase = 0;
    failures += runLayoutTest ("Logic / Dolby 7.1.4 centre (mono input)",
                               kAudioChannelLayoutTag_Atmos_7_1_4,
                               12, 1, 0.0f, 0.0f, 2);
    failures += runLayoutTest ("Logic / Dolby 7.1.2 stereo object at top-side right",
                               kAudioChannelLayoutTag_Atmos_7_1_2,
                               10, 2, 90.0f, 45.0f, 9);
    failures += runLayoutTest ("Logic / Dolby 5.1.4 centre (mono input)",
                               kAudioChannelLayoutTag_Atmos_5_1_4,
                               10, 1, 0.0f, 0.0f, 2);
    failures += runLayoutTest ("Logic / Dolby 5.1.2 centre (mono input)",
                               kAudioChannelLayoutTag_Atmos_5_1_2,
                               8, 1, 0.0f, 0.0f, 2);

    std::printf ("\n%s\n", failures == 0 ? "Native AU smoke test PASSED." : "Native AU smoke test FAILED.");
    return failures == 0 ? 0 : 1;
}
