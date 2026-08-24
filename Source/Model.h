#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

struct SampleData
{
    std::shared_ptr<juce::AudioBuffer<float>> buffer;
    double sampleRate = 44100.0;

    bool loaded() const { return buffer != nullptr && buffer->getNumSamples() > 0; }
};

struct Channel
{
    juce::String name;
    juce::File file;
    SampleData data;
    float volume = 1.0f;
    bool muted = false;
};

struct Pattern
{
    juce::String name = "Pattern";
    int numSteps = 16;
    std::map<int, std::uint64_t> channelSteps;

    bool getStep (int ch, int step) const
    {
        auto it = channelSteps.find (ch);
        return it != channelSteps.end() && ((it->second >> step) & 1ULL) != 0;
    }

    void setStep (int ch, int step, bool on)
    {
        auto& m = channelSteps[ch];

        if (on)
            m |= (1ULL << step);
        else
            m &= ~(1ULL << step);

        if (m == 0)
            channelSteps.erase (ch);
    }
};

class Project
{
public:
    std::vector<Channel> channels;
    std::vector<Pattern> patterns;
    double bpm = 140.0;
    int currentPattern = 0;

    Project()
    {
        Pattern p;
        p.name = "Pattern 1";
        patterns.push_back (std::move (p));
    }

    Pattern& current()
    {
        auto i = (size_t) juce::jlimit (0, (int) patterns.size() - 1, currentPattern);
        return patterns[i];
    }

    const Pattern& current() const
    {
        auto i = (size_t) juce::jlimit (0, (int) patterns.size() - 1, currentPattern);
        return patterns[i];
    }

    void removeChannel (int index)
    {
        if (index < 0 || index >= (int) channels.size())
            return;

        channels.erase (channels.begin() + index);

        for (auto& p : patterns)
        {
            std::map<int, std::uint64_t> shifted;

            for (auto& [k, v] : p.channelSteps)
            {
                if (k == index)
                    continue;

                shifted[k < index ? k : k - 1] = v;
            }

            p.channelSteps = std::move (shifted);
        }
    }
};
