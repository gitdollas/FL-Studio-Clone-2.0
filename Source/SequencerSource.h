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
        std::uint64_t mask = 0;
    };

    struct Snapshot
    {
        int numSteps = 16;
        std::vector<Lane> lanes;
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
            if (lane.muted || ! lane.buffer || lane.mask == 0)
                continue;

            if (((lane.mask >> step) & 1ULL) == 0)
                continue;

            startVoice (lane.buffer, lane.rate, lane.volume, offset);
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

    static constexpr int maxVoices = 64;

    juce::SpinLock lock;
    std::shared_ptr<const Snapshot> snapshot;
    std::vector<PendingVoice> pending;

    std::array<Voice, maxVoices> voices {};
    size_t nextVoice = 0;

    std::atomic<bool> playing { false };
    std::atomic<double> bpm { 140.0 };
    std::atomic<int> stepIndex { -1 };

    double sampleRate = 44100.0;
    double phase = 0.0;
    int counter = 0;
};
