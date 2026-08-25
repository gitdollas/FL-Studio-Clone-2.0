#include "ProjectIO.h"
#include "AudioEngine.h"

namespace
{
int getInt (const juce::var& v, int def)
{
    return v.isVoid() ? def : (int) v;
}

double getDouble (const juce::var& v, double def)
{
    return v.isVoid() ? def : (double) v;
}

bool getBool (const juce::var& v, bool def)
{
    return v.isVoid() ? def : (bool) v;
}
}

ProjectIO::Result ProjectIO::saveProject (const Project& project, const juce::File& file)
{
    Result res;

    juce::DynamicObject* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    root->setProperty ("bpm", project.bpm);
    root->setProperty ("currentPattern", project.currentPattern);
    root->setProperty ("playMode", project.playMode);

    juce::Array<juce::var> chans;

    for (const auto& c : project.channels)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", c.name);
        o->setProperty ("file", c.file.getFullPathName());
        o->setProperty ("volume", (double) c.volume);
        o->setProperty ("muted", c.muted);
        chans.add (juce::var (o));
    }

    root->setProperty ("channels", chans);

    juce::Array<juce::var> pats;

    for (const auto& p : project.patterns)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", p.name);
        o->setProperty ("numBars", p.numBars());

        juce::Array<juce::var> notes;

        for (auto& [chIdx, steps] : p.channelNotes)
            for (auto& [step, pitches] : steps)
            {
                if (pitches.empty())
                    continue;

                auto* n = new juce::DynamicObject();
                n->setProperty ("channel", chIdx);
                n->setProperty ("step", step);

                juce::Array<juce::var> ps;

                for (int v : pitches)
                    ps.add (v);

                n->setProperty ("pitches", ps);
                notes.add (juce::var (n));
            }

        o->setProperty ("notes", notes);
        pats.add (juce::var (o));
    }

    root->setProperty ("patterns", pats);

    auto* pl = new juce::DynamicObject();
    juce::Array<juce::var> clips;

    for (const auto& c : project.playlist.clips)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("pattern", c.patternIndex);
        o->setProperty ("track", c.track);
        o->setProperty ("bar", c.bar);
        clips.add (juce::var (o));
    }

    pl->setProperty ("clips", clips);
    root->setProperty ("playlist", juce::var (pl));

    if (! file.replaceWithText (juce::JSON::toString (juce::var (root), true)))
        res.error = "could not write: " + file.getFullPathName();

    return res;
}

ProjectIO::Result ProjectIO::loadProject (Project& project, AudioEngine& engine,
                                          const juce::File& file)
{
    Result res;

    auto parsed = juce::JSON::parse (file);
    auto* root = parsed.getDynamicObject();

    if (root == nullptr)
    {
        res.error = "not a valid project file: " + file.getFileName();
        return res;
    }

    Project loaded;

    loaded.bpm = juce::jlimit (20.0, 990.0, getDouble (root->getProperty ("bpm"), 140.0));
    loaded.currentPattern = getInt (root->getProperty ("currentPattern"), 0);
    loaded.playMode = juce::jlimit (0, 1, getInt (root->getProperty ("playMode"), 0));

    if (auto* arr = root->getProperty ("channels").getArray())
    {
        for (const auto& v : *arr)
        {
            auto* o = v.getDynamicObject();

            if (o == nullptr)
                continue;

            Channel ch;
            ch.name = o->getProperty ("name").toString();

            if (ch.name.isEmpty())
                ch.name = "channel";

            ch.file = juce::File (o->getProperty ("file").toString());
            ch.volume = (float) juce::jlimit (0.0, 2.0,
                                              getDouble (o->getProperty ("volume"), 1.0));
            ch.muted = getBool (o->getProperty ("muted"), false);
            loaded.channels.push_back (std::move (ch));
        }
    }

    if (auto* arr = root->getProperty ("patterns").getArray())
    {
        loaded.patterns.clear();

        for (const auto& v : *arr)
        {
            auto* o = v.getDynamicObject();

            if (o == nullptr)
                continue;

            Pattern p;
            p.name = o->getProperty ("name").toString();

            if (p.name.isEmpty())
                p.name = "Pattern";

            p.setNumBars (juce::jlimit (1, Pattern::maxBars,
                                        getInt (o->getProperty ("numBars"), 1)));

            if (auto* notes = o->getProperty ("notes").getArray())
            {
                for (const auto& nv : *notes)
                {
                    auto* no = nv.getDynamicObject();

                    if (no == nullptr)
                        continue;

                    const int chIdx = getInt (no->getProperty ("channel"), -1);

                    if (chIdx < 0 || chIdx >= (int) loaded.channels.size())
                        continue;

                    const int step = getInt (no->getProperty ("step"), -1);

                    if (step < 0 || step >= p.numSteps)
                        continue;

                    std::vector<int> pitches;

                    if (auto* ps = no->getProperty ("pitches").getArray())
                        for (const auto& pv : *ps)
                            pitches.push_back (juce::jlimit (-48, 48, getInt (pv, 0)));

                    if (pitches.empty())
                        pitches.push_back (0);

                    auto& slot = p.channelNotes[chIdx][step];

                    for (int pitch : pitches)
                        if (std::find (slot.begin(), slot.end(), pitch) == slot.end())
                            slot.push_back (pitch);
                }
            }

            loaded.patterns.push_back (std::move (p));
        }
    }

    if (loaded.patterns.empty())
    {
        Pattern p;
        p.name = "Pattern 1";
        loaded.patterns.push_back (std::move (p));
    }

    loaded.currentPattern = juce::jlimit (0, (int) loaded.patterns.size() - 1,
                                          loaded.currentPattern);

    if (auto* pl = root->getProperty ("playlist").getDynamicObject())
        if (auto* clips = pl->getProperty ("clips").getArray())
            for (const auto& cv : *clips)
            {
                auto* co = cv.getDynamicObject();

                if (co == nullptr)
                    continue;

                PlaylistClip c;
                c.patternIndex = getInt (co->getProperty ("pattern"), -1);

                if (c.patternIndex < 0 || c.patternIndex >= (int) loaded.patterns.size())
                    continue;

                c.track = juce::jlimit (0, Playlist::numTracks - 1,
                                        getInt (co->getProperty ("track"), 0));
                c.bar = juce::jmax (0, getInt (co->getProperty ("bar"), 0));
                loaded.playlist.clips.push_back (c);
            }

    project = std::move (loaded);

    int missing = 0;

    for (auto& ch : project.channels)
    {
        if (ch.file.existsAsFile())
            ch.data = engine.loadSample (ch.file);
        else
            ++missing;
    }

    if (missing > 0)
        res.warning = juce::String (missing) + " sample(s) missing";

    return res;
}
