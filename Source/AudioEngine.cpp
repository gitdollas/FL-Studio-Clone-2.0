#include "AudioEngine.h"

AudioEngine::~AudioEngine()
{
    preview.stop();
    preview.setSource (nullptr);
    player.setSource (nullptr);
    deviceManager.removeAudioCallback (&player);
}

juce::String AudioEngine::init()
{
    formatManager.registerBasicFormats();
    auto err = deviceManager.initialiseWithDefaultDevices (0, 2);

    if (err.isEmpty())
    {
        mixer.addInputSource (&preview, false);
        mixer.addInputSource (&sequencer, false);
        player.setSource (&mixer);
        deviceManager.addAudioCallback (&player);
    }

    return err;
}

SampleData AudioEngine::loadSample (const juce::File& file)
{
    SampleData data;
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

    if (reader == nullptr)
        return data;

    auto len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, 60 * 60 * 44100);

    if (len <= 0)
        return data;

    auto buf = std::make_shared<juce::AudioBuffer<float>> ((int) reader->numChannels, len);
    reader->read (buf.get(), 0, len, 0, true, true);
    data.buffer = std::move (buf);
    data.sampleRate = reader->sampleRate;
    return data;
}

void AudioEngine::playPreview (const juce::File& f)
{
    auto* reader = formatManager.createReaderFor (f);

    if (reader == nullptr)
        return;

    preview.stop();
    preview.setSource (nullptr);

    previewReader = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
    preview.setSource (previewReader.get(), 0, nullptr, reader->sampleRate);
    previewFile = f;
    preview.start();
}

void AudioEngine::retriggerPreview()
{
    if (previewReader == nullptr || ! previewFile.existsAsFile())
        return;

    preview.stop();
    preview.setPosition (0.0);
    preview.start();
}

void AudioEngine::stopPreview()
{
    preview.stop();
}

bool AudioEngine::isPlaying() const
{
    return sequencer.isPlaying();
}

void AudioEngine::play()
{
    sequencer.setPlaying (true);
}

void AudioEngine::stop()
{
    sequencer.setPlaying (false);
}

void AudioEngine::sync (const Project& project)
{
    auto snap = std::make_shared<SequencerSource::Snapshot>();
    const Pattern& pat = project.current();
    snap->numSteps = pat.numSteps;

    for (size_t i = 0; i < project.channels.size(); ++i)
    {
        const Channel& ch = project.channels[i];
        SequencerSource::Lane lane;
        lane.buffer = ch.data.buffer;
        lane.rate = ch.data.sampleRate;
        lane.volume = ch.volume;
        lane.muted = ch.muted;

        auto it = pat.channelSteps.find ((int) i);
        lane.mask = it != pat.channelSteps.end() ? it->second : 0ULL;

        snap->lanes.push_back (std::move (lane));
    }

    sequencer.setSnapshot (std::move (snap));
}

void AudioEngine::audition (const Channel& channel)
{
    SequencerSource::PendingVoice pv;
    pv.buffer = channel.data.buffer;
    pv.rate = channel.data.sampleRate;
    pv.volume = channel.muted ? 0.0f : channel.volume;
    sequencer.audition (std::move (pv));
}
