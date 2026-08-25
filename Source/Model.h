#pragma once

#include <algorithm>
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
    static constexpr int maxBars = 8;
    static constexpr int rootNote = 72;

    juce::String name = "Pattern";
    int numSteps = 16;

    std::map<int, std::map<int, std::vector<int>>> channelNotes;

    int numBars() const { return juce::jmax (1, (numSteps + 15) / 16); }

    void setNumBars (int b)
    {
        numSteps = juce::jlimit (1, maxBars, b) * 16;
        pruneBeyondEnd();
    }

    void pruneBeyondEnd()
    {
        for (auto it = channelNotes.begin(); it != channelNotes.end();)
        {
            auto& steps = it->second;

            for (auto s = steps.begin(); s != steps.end();)
            {
                if (s->first >= numSteps)
                    s = steps.erase (s);
                else
                    ++s;
            }

            if (steps.empty())
                it = channelNotes.erase (it);
            else
                ++it;
        }
    }

    bool hasStep (int ch, int step) const
    {
        auto cit = channelNotes.find (ch);

        if (cit == channelNotes.end() || step < 0 || step >= numSteps)
            return false;

        auto sit = cit->second.find (step);
        return sit != cit->second.end() && ! sit->second.empty();
    }

    const std::vector<int>* pitchesAt (int ch, int step) const
    {
        auto cit = channelNotes.find (ch);

        if (cit == channelNotes.end())
            return nullptr;

        auto sit = cit->second.find (step);
        return sit != cit->second.end() ? &sit->second : nullptr;
    }

    void toggleStep (int ch, int step)
    {
        if (step < 0 || step >= numSteps)
            return;

        if (hasStep (ch, step))
        {
            removeStep (ch, step);
        }
        else
        {
            channelNotes[ch][step] = { 0 };
        }
    }

    void addNote (int ch, int step, int pitch)
    {
        if (step < 0 || step >= numSteps)
            return;

        auto& v = channelNotes[ch][step];

        if (std::find (v.begin(), v.end(), pitch) == v.end())
            v.push_back (pitch);
    }

    bool removeNote (int ch, int step, int pitch)
    {
        auto cit = channelNotes.find (ch);

        if (cit == channelNotes.end())
            return false;

        auto sit = cit->second.find (step);

        if (sit == cit->second.end())
            return false;

        auto& v = sit->second;
        auto pit = std::find (v.begin(), v.end(), pitch);

        if (pit == v.end())
            return false;

        v.erase (pit);

        if (v.empty())
            cit->second.erase (sit);

        if (cit->second.empty())
            channelNotes.erase (cit);

        return true;
    }

    void moveNote (int ch, int fromStep, int pitch, int toStep)
    {
        if (! removeNote (ch, fromStep, pitch))
            return;

        addNote (ch, toStep, pitch);
    }

    void clearStep (int ch, int step)
    {
        removeStep (ch, step);
    }

    void removeStep (int ch, int step)
    {
        auto cit = channelNotes.find (ch);

        if (cit == channelNotes.end())
            return;

        cit->second.erase (step);

        if (cit->second.empty())
            channelNotes.erase (cit);
    }
};

struct PlaylistClip
{
    int patternIndex = 0;
    int track = 0;
    int bar = 0;
};

class Playlist
{
public:
    static constexpr int numTracks = 8;

    std::vector<PlaylistClip> clips;

    static int clipLenBars (const std::vector<Pattern>& pats, const PlaylistClip& c)
    {
        if (c.patternIndex < 0 || c.patternIndex >= (int) pats.size())
            return 1;

        return juce::jmax (1, (pats[(size_t) c.patternIndex].numSteps + 15) / 16);
    }

    const PlaylistClip* clipAt (const std::vector<Pattern>& pats, int track, int bar) const
    {
        for (const auto& c : clips)
        {
            if (c.track != track)
                continue;

            if (bar >= c.bar && bar < c.bar + clipLenBars (pats, c))
                return &c;
        }

        return nullptr;
    }

    void removeCovering (int track, int barFrom, int barTo)
    {
        clips.erase (std::remove_if (clips.begin(), clips.end(),
                                     [track, barFrom, barTo] (const PlaylistClip& c)
                                     { return c.track == track && c.bar < barTo && c.bar >= barFrom; }),
                     clips.end());
    }

    void removeClip (const PlaylistClip* c)
    {
        if (c == nullptr)
            return;

        for (auto it = clips.begin(); it != clips.end(); ++it)
        {
            if (&*it == c)
            {
                clips.erase (it);
                return;
            }
        }
    }

    int songLengthBars (const std::vector<Pattern>& pats) const
    {
        int end = 1;

        for (const auto& c : clips)
            end = juce::jmax (end, c.bar + clipLenBars (pats, c));

        return end;
    }
};

class Project
{
public:
    std::vector<Channel> channels;
    std::vector<Pattern> patterns;
    double bpm = 140.0;
    int currentPattern = 0;
    int playMode = 0;
    Playlist playlist;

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
            std::map<int, std::map<int, std::vector<int>>> shifted;

            for (auto& [k, v] : p.channelNotes)
            {
                if (k == index)
                    continue;

                shifted[k < index ? k : k - 1] = std::move (v);
            }

            p.channelNotes = std::move (shifted);
        }
    }
};
