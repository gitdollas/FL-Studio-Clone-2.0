#include "AudioEngine.h"

AudioEngine::~AudioEngine()
{
    saveSettings();
    preview.stop();
    preview.setSource (nullptr);
    player.setSource (nullptr);
    deviceManager.removeAudioCallback (&player);
}

juce::File AudioEngine::settingsFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("FlStudioClone")
               .getChildFile ("audio.json");
}

void AudioEngine::saveSettings()
{
    std::unique_ptr<juce::XmlElement> state (deviceManager.createStateXml());

    if (state == nullptr)
        return;

    settingsFile().getParentDirectory().createDirectory();
    state->writeTo (settingsFile());
}

juce::String AudioEngine::init()
{
    formatManager.registerBasicFormats();

    auto state = juce::parseXML (settingsFile());
    auto err = state != nullptr
                   ? deviceManager.initialise (0, 2, state.get(), true)
                   : deviceManager.initialiseWithDefaultDevices (0, 2);

    if (! err.isEmpty() && state != nullptr)
        err = deviceManager.initialiseWithDefaultDevices (0, 2);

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

namespace
{
SequencerSource::Lane makeLane (const Channel& ch)
{
    SequencerSource::Lane lane;
    lane.buffer = ch.data.buffer;
    lane.rate = ch.data.sampleRate;
    lane.volume = ch.volume;
    lane.muted = ch.muted;
    return lane;
}

void fillSteps (SequencerSource::Lane& lane, const Pattern& pat, int channelIndex)
{
    lane.steps.assign ((size_t) pat.numSteps, {});

    auto it = pat.channelNotes.find (channelIndex);

    if (it == pat.channelNotes.end())
        return;

    for (auto& [step, pitches] : it->second)
    {
        if (step >= 0 && step < pat.numSteps && ! pitches.empty())
            lane.steps[(size_t) step] = pitches;
    }
}
}

void AudioEngine::sync (const Project& project)
{
    if (project.playMode == 1)
        syncSong (project);
    else
        syncPattern (project);
}

void AudioEngine::syncPattern (const Project& project)
{
    auto snap = std::make_shared<SequencerSource::Snapshot>();
    const Pattern& pat = project.current();
    snap->numSteps = pat.numSteps;

    for (size_t i = 0; i < project.channels.size(); ++i)
    {
        SequencerSource::Lane lane = makeLane (project.channels[i]);
        fillSteps (lane, pat, (int) i);
        snap->lanes.push_back (std::move (lane));
    }

    sequencer.setSnapshot (std::move (snap));
    sequencer.setSongMode (false);
}

void AudioEngine::syncSong (const Project& project)
{
    auto snap = std::make_shared<SequencerSource::SongSnapshot>();

    for (const auto& ch : project.channels)
        snap->lanes.push_back (makeLane (ch));

    for (const auto& pat : project.patterns)
    {
        SequencerSource::PatternTable table;
        table.numSteps = pat.numSteps;
        table.channelSteps.resize (project.channels.size());

        for (size_t c = 0; c < table.channelSteps.size(); ++c)
        {
            table.channelSteps[c].assign ((size_t) pat.numSteps, {});

            auto it = pat.channelNotes.find ((int) c);

            if (it == pat.channelNotes.end())
                continue;

            for (auto& [step, pitches] : it->second)
            {
                if (step >= 0 && step < pat.numSteps && ! pitches.empty())
                    table.channelSteps[c][(size_t) step] = pitches;
            }
        }

        snap->patterns.push_back (std::move (table));
    }

    int total = 0;

    for (const auto& clip : project.playlist.clips)
    {
        if (clip.patternIndex < 0 || clip.patternIndex >= (int) project.patterns.size())
            continue;

        SequencerSource::SongSnapshot::Clip c;
        c.startStep = clip.bar * 16;
        c.patternIndex = clip.patternIndex;
        total = juce::jmax (total, c.startStep + project.patterns[(size_t) clip.patternIndex].numSteps);
        snap->clips.push_back (c);
    }

    snap->totalSteps = total;

    sequencer.setSongSnapshot (std::move (snap));
    sequencer.setSongMode (true);
}

void AudioEngine::audition (const Channel& channel)
{
    if (! channel.data.loaded())
        return;

    SequencerSource::PendingVoice pv;
    pv.buffer = channel.data.buffer;
    pv.rate = channel.data.sampleRate;
    pv.volume = channel.muted ? 0.0f : channel.volume;
    sequencer.audition (std::move (pv));
}
