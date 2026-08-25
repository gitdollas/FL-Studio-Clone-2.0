#pragma once

#include <algorithm>
#include <map>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "Model.h"

struct MidiImport
{
    struct TrackNotes
    {
        juce::String name;
        std::map<int, std::vector<int>> notes;
        int maxStep = -1;
    };

    static bool isMidiFile (const juce::File& f)
    {
        return f.hasFileExtension (".mid;.midi");
    }

    static std::vector<TrackNotes> parseFile (const juce::File& file)
    {
        std::vector<TrackNotes> result;

        juce::FileInputStream in (file);

        if (! in.openedOk())
            return result;

        juce::MidiFile mf;

        if (! mf.readFrom (in))
            return result;

        const double tpqn = mf.getTimeFormat() > 0 ? (double) mf.getTimeFormat() : 480.0;

        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            const auto* seq = mf.getTrack (t);

            if (seq == nullptr)
                continue;

            TrackNotes tn;
            tn.name = "track " + juce::String (result.size() + 1);

            for (int ev = 0; ev < seq->getNumEvents(); ++ev)
            {
                auto* holder = seq->getEventPointer (ev);

                if (holder == nullptr)
                    continue;

                const auto& msg = holder->message;

                if (msg.isTrackNameEvent())
                {
                    auto txt = juce::String::fromUTF8 ((const char*) msg.getMetaEventData(),
                                                       msg.getMetaEventLength()).trim();

                    if (txt.isNotEmpty())
                        tn.name = txt;
                }
                else if (msg.isNoteOnOrOff() && msg.isNoteOn())
                {
                    const int step = (int) std::llround (msg.getTimeStamp() * 4.0 / tpqn);

                    if (step < 0 || step >= Pattern::maxBars * 16)
                        continue;

                    const int pitch = juce::jlimit (-48, 48,
                                                    msg.getNoteNumber() - Pattern::rootNote);
                    auto& v = tn.notes[step];

                    if (std::find (v.begin(), v.end(), pitch) == v.end())
                        v.push_back (pitch);

                    tn.maxStep = juce::jmax (tn.maxStep, step);
                }
            }

            if (! tn.notes.empty())
                result.push_back (std::move (tn));
        }

        return result;
    }
};
