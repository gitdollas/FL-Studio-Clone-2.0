#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

class SequencerSource : public juce::AudioSource
{
public:
    struct Lane
    {
        std::shared_ptr<juce::AudioBuffer<float>> buffer;
        double rate = 44100.0;
        float volume = 1.0f;
        bool muted = false;
        std::vector<std::vector<int>> steps;
    };

    struct Snapshot
    {
        int numSteps = 16;
        std::vector<Lane> lanes;
    };

    struct PatternTable
    {
        int numSteps = 16;
        std::vector<std::vector<std::vector<int>>> channelSteps;
    };

    struct SongSnapshot
    {
        struct Clip
        {
            int startStep = 0;
            int patternIndex = 0;
        };

        std::vector<Lane> lanes;
        std::vector<PatternTable> patterns;
        std::vector<Clip> clips;
        int totalSteps = 0;
    };

    struct PendingVoice
    {
        std::shared_ptr<juce::AudioBuffer<float>> buffer;
        double rate = 44100.0;
        float volume = 1.0f;
    };

    void setSnapshot (std::shared_ptr<const Snapshot> s)
    {
        juce::SpinLock::ScopedLockType sl (lock);
        snapshot = std::move (s);
    }

    void setSongSnapshot (std::shared_ptr<const SongSnapshot> s)
    {
        juce::SpinLock::ScopedLockType sl (lock);
        songSnapshot = std::move (s);
    }

    void setSongMode (bool m)
    {
        if (songMode.exchange (m) == m)
            return;

        juce::SpinLock::ScopedLockType sl (lock);
        counter = 0;
        phase = 0.0;
        stepIndex.store (-1);
        killVoices();
    }

    bool inSongMode() const { return songMode.load(); }

    void audition (PendingVoice pv)
    {
        juce::SpinLock::ScopedLockType sl (lock);
        pending.push_back (std::move (pv));
    }

    void setPlaying (bool p)
    {
        if (playing.load() == p)
            return;

        playing.store (p);

        if (! p)
        {
            counter = 0;
            phase = 0.0;
            stepIndex.store (-1);
            killVoices();
        }
    }

    bool isPlaying() const { return playing.load(); }

    void setBpm (double b) { bpm.store (b); }

    int currentStep() const { return stepIndex.load(); }

    void prepareToPlay (int samplesPerBlockExpected, double newSampleRate) override
    {
        juce::ignoreUnused (samplesPerBlockExpected);
        sampleRate = newSampleRate > 0 ? newSampleRate : 44100.0;
    }

    void releaseResources() override {}

    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override;

private:
    struct Voice
    {
        std::shared_ptr<juce::AudioBuffer<float>> buffer;
        double rate = 44100.0;
        float volume = 1.0f;
        double pos = 0.0;
        int startOffset = -1;
        bool active = false;
    };

    static double pitchRatio (int semitones)
    {
        return std::pow (2.0, (double) juce::jlimit (-48, 48, semitones) / 12.0);
    }

    void startVoice (const std::shared_ptr<juce::AudioBuffer<float>>& buf,
                     double rate, float vol, int offset)
    {
        auto& v = voices[nextVoice];
        nextVoice = (nextVoice + 1) % voices.size();
        v.buffer = buf;
        v.rate = rate > 0 ? rate : 44100.0;
        v.volume = vol;
        v.pos = 0.0;
        v.startOffset = offset;
        v.active = true;
    }

    void triggerStep (const Snapshot& snap, int step, int offset)
    {
        for (const auto& lane : snap.lanes)
        {
            if (lane.muted || ! lane.buffer || lane.steps.empty())
                continue;

            if (step < 0 || step >= (int) lane.steps.size())
                continue;

            for (int p : lane.steps[(size_t) step])
                startVoice (lane.buffer, lane.rate * pitchRatio (p), lane.volume, offset);
        }
    }

    void triggerSongStep (const SongSnapshot& s, int gstep, int offset)
    {
        if (gstep < 0)
            return;

        for (const auto& clip : s.clips)
        {
            if (clip.patternIndex < 0 || clip.patternIndex >= (int) s.patterns.size())
                continue;

            const auto& table = s.patterns[(size_t) clip.patternIndex];

            if (gstep < clip.startStep || gstep >= clip.startStep + table.numSteps)
                continue;

            const int local = gstep - clip.startStep;

            for (size_t c = 0; c < s.lanes.size() && c < table.channelSteps.size(); ++c)
            {
                const auto& lane = s.lanes[c];

                if (lane.muted || ! lane.buffer)
                    continue;

                const auto& cell = table.channelSteps[c][(size_t) local];

                for (int p : cell)
                    startVoice (lane.buffer, lane.rate * pitchRatio (p), lane.volume, offset);
            }
        }
    }

    void killVoices()
    {
        for (auto& v : voices)
        {
            v.active = false;
            v.buffer.reset();
        }
    }

    void renderVoices (juce::AudioBuffer<float>& buffer, int numSamples);

    static constexpr int maxVoices = 128;

    juce::SpinLock lock;
    std::shared_ptr<const Snapshot> snapshot;
    std::shared_ptr<const SongSnapshot> songSnapshot;
    std::vector<PendingVoice> pending;

    std::array<Voice, maxVoices> voices {};
    size_t nextVoice = 0;

    std::atomic<bool> playing { false };
    std::atomic<bool> songMode { false };
    std::atomic<double> bpm { 140.0 };
    std::atomic<int> stepIndex { -1 };

    double sampleRate = 44100.0;
    double phase = 0.0;
    int counter = 0;
};
