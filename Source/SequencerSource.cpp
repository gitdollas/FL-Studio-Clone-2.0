#include "SequencerSource.h"

void SequencerSource::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    info.clearActiveBufferRegion();

    auto& out = *info.buffer;
    const int n = info.numSamples;

    {
        juce::SpinLock::ScopedLockType sl (lock);

        for (auto& pv : pending)
            if (pv.buffer && pv.buffer->getNumSamples() > 1)
                startVoice (pv.buffer, pv.rate, pv.volume, 0);

        pending.clear();

        std::shared_ptr<const Snapshot> snap = snapshot;
        std::shared_ptr<const SongSnapshot> ssong = songSnapshot;
        const bool song = songMode.load();

        if (snap != nullptr && snap->numSteps > 0 && playing.load() && ! song)
        {
            const double sps = (60.0 / juce::jmax (1.0, bpm.load()) / 4.0) * sampleRate;
            int pos = 0;

            while (pos < n)
            {
                if (phase <= 0.0)
                {
                    const int step = counter;
                    triggerStep (*snap, step, pos);
                    stepIndex.store (step);
                    counter = (step + 1) % snap->numSteps;
                    phase += sps;
                }

                const double run = std::min ((double) (n - pos), phase);
                pos += (int) run;
                phase -= run;
            }
        }
        else if (ssong != nullptr && ssong->totalSteps > 0 && playing.load() && song)
        {
            const double sps = (60.0 / juce::jmax (1.0, bpm.load()) / 4.0) * sampleRate;
            int pos = 0;

            while (pos < n)
            {
                if (phase <= 0.0)
                {
                    const int step = counter % ssong->totalSteps;
                    triggerSongStep (*ssong, step, pos);
                    stepIndex.store (step);
                    counter = (step + 1) % ssong->totalSteps;
                    phase += sps;
                }

                const double run = std::min ((double) (n - pos), phase);
                pos += (int) run;
                phase -= run;
            }
        }
    }

    renderVoices (out, n);
}

void SequencerSource::renderVoices (juce::AudioBuffer<float>& buffer, int numSamples)
{
    const int numOutChans = buffer.getNumChannels();

    for (auto& v : voices)
    {
        if (! v.active || ! v.buffer)
            continue;

        const auto& sb = *v.buffer;
        const int srcLen = sb.getNumSamples();
        const int srcChans = sb.getNumChannels();
        const double ratio = v.rate / sampleRate;
        const int startI = v.startOffset >= 0 ? v.startOffset : 0;
        v.startOffset = -1;

        double p = v.pos;

        for (int i = startI; i < numSamples; ++i)
        {
            const int i0 = (int) p;

            if (i0 >= srcLen - 1)
            {
                v.active = false;
                break;
            }

            const double frac = p - (double) i0;

            for (int ch = 0; ch < numOutChans; ++ch)
            {
                const float* src = sb.getReadPointer (std::min (ch, srcChans - 1));
                const float s = src[i0] + (float) frac * (src[i0 + 1] - src[i0]);
                buffer.getWritePointer (ch)[i] += s * v.volume;
            }

            p += ratio;
        }

        v.pos = p;
    }
}
