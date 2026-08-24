#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static constexpr double sr = 44100.0;

static void writeWav16Mono (const fs::path& path, const std::vector<double>& x)
{
    std::vector<int16_t> pcm (x.size());

    double peak = 0.0;
    for (double v : x)
        peak = std::max (peak, std::abs (v));

    const double g = peak > 0.0 ? 0.85 / peak : 0.0;
    for (size_t i = 0; i < x.size(); ++i)
        pcm[i] = (int16_t) std::lround (x[i] * g * 32000.0);

    std::ofstream f (path, std::ios::binary);
    uint32_t dataSize = (uint32_t) (pcm.size() * 2);
    uint32_t byteRate = (uint32_t) (sr * 2);

    auto w4 = [&] (const char* s) { f.write (s, 4); };
    auto u32 = [&] (uint32_t v) { f.write ((char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((char*) &v, 2); };

    w4 ("RIFF"); u32 (36 + dataSize); w4 ("WAVE");
    w4 ("fmt "); u32 (16); u16 (1); u16 (1); u32 ((uint32_t) sr); u32 (byteRate); u16 (2); u16 (16);
    w4 ("data"); u32 (dataSize);
    f.write ((char*) pcm.data(), dataSize);
}

int main (int argc, char** argv)
{
    fs::path root = argc > 1 ? argv[1] : "Packs";
    fs::path drums = root / "Drums";
    fs::path mel = root / "Melodies";
    fs::create_directories (drums);
    fs::create_directories (mel);

    std::mt19937 rng (1234);
    std::uniform_real_distribution<double> noise (-1.0, 1.0);

    auto nSamples = [] (double sec) { return (size_t) (sec * sr); };

    {
        std::vector<double> x (nSamples (0.45));
        double ph = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            double t = i / sr;
            double f = 46.0 + 140.0 * std::exp (-t * 30.0);
            ph += 2.0 * M_PI * f / sr;
            x[i] = std::tanh (1.6 * std::sin (ph)) * std::exp (-t * 7.0);
        }
        writeWav16Mono (drums / "Kick.wav", x);
    }

    {
        std::vector<double> x (nSamples (0.26));
        double prev = 0.0, hp = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            double t = i / sr;
            double n = noise (rng);
            hp = n - prev + 0.96 * hp;
            prev = n;
            double body = std::sin (2.0 * M_PI * 186.0 * t) * std::exp (-t * 24.0) * 0.55;
            x[i] = 0.65 * hp * std::exp (-t * 19.0) + body;
        }
        writeWav16Mono (drums / "Snare.wav", x);
    }

    {
        std::vector<double> x (nSamples (0.10));
        double prev = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            double t = i / sr;
            double n = noise (rng);
            double d = n - prev;
            prev = n;
            x[i] = d * std::exp (-t * 60.0) * 0.8;
        }
        writeWav16Mono (drums / "ClosedHat.wav", x);
    }

    {
        std::vector<double> x (nSamples (0.38));
        for (size_t i = 0; i < x.size(); ++i)
        {
            double t = i / sr;
            double a = 0.0;
            for (int k = 0; k < 3; ++k)
                if (t > k * 0.017)
                    a += std::exp (-(t - k * 0.017) * 42.0);
            if (t > 0.051)
                a += std::exp (-(t - 0.051) * 11.0) * 0.85;
            x[i] = std::clamp (a * noise (rng) * 0.9, -1.0, 1.0);
        }
        writeWav16Mono (drums / "Clap.wav", x);
    }

    {
        const double notes[] = { 261.63, 329.63, 392.00, 523.25 };
        const double noteDur = 0.45;
        std::vector<double> x (nSamples (noteDur * 4));
        for (size_t i = 0; i < x.size(); ++i)
        {
            double t = i / sr;
            int ni = (int) (t / noteDur);
            if (ni > 3) ni = 3;
            double lt = t - ni * noteDur;
            double f = notes[ni];
            double v = std::sin (2.0 * M_PI * f * lt)
                     + 0.22 * std::sin (4.0 * M_PI * f * lt)
                     + 0.10 * std::sin (6.0 * M_PI * f * lt);
            double env = std::min (lt / 0.008, 1.0);
            if (lt > noteDur - 0.08)
                env *= (noteDur - lt) / 0.08;
            x[i] = v * env * 0.5;
        }
        writeWav16Mono (mel / "Arp C Major.wav", x);
    }

    std::printf ("samples written to %s\n", fs::absolute (root).string().c_str());
    return 0;
}
