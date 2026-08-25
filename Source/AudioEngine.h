#pragma once

#include <memory>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "Model.h"
#include "SequencerSource.h"

class AudioEngine
{
public:
    AudioEngine() = default;
    ~AudioEngine();

    juce::String init();
    juce::AudioDeviceManager& getDeviceManager() { return deviceManager; }
    SampleData loadSample (const juce::File& file);

    static juce::File settingsFile();
    void saveSettings();

    void playPreview (const juce::File&);
    void retriggerPreview();
    void stopPreview();
    const juce::File& currentPreviewFile() const { return previewFile; }

    void play();
    void stop();
    bool isPlaying() const;
    void setBpm (double b) { sequencer.setBpm (b); }
    int currentStep() const { return sequencer.currentStep(); }
    void sync (const Project& project);
    void audition (const Channel& channel);

private:
    void syncPattern (const Project& project);
    void syncSong (const Project& project);
    juce::AudioDeviceManager deviceManager;
    juce::AudioSourcePlayer player;
    juce::AudioFormatManager formatManager;
    juce::MixerAudioSource mixer;
    juce::AudioTransportSource preview;
    std::unique_ptr<juce::AudioFormatReaderSource> previewReader;
    juce::File previewFile;
    SequencerSource sequencer;
};
