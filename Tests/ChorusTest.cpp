// Messprogramm für FH Chorus - läuft im Release-CI, Release nur wenn alles grün ist.
#include "ChorusDsp.h"
#include "PbTest.h"

using namespace pbtest;
using juce::String;

namespace
{
    constexpr double sr = 48000.0;

    /** Verarbeitet in 512er-Blöcken wie ein Host. */
    void run (ChorusDsp& dsp, Buffer& b, const ChorusDsp::Settings& s, int start = 0, int length = -1)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        for (int pos = start; pos < start + length; pos += 512)
        {
            const int n = juce::jmin (512, start + length - pos);
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
            dsp.process (view, s);
        }
    }

    void run (std::unique_ptr<ChorusDsp>& dsp, Buffer& b, const ChorusDsp::Settings& s, int start = 0, int length = -1)
    {
        run (*dsp, b, s, start, length);
    }

    std::unique_ptr<ChorusDsp> make (const ChorusDsp::Settings& s)
    {
        auto dsp = std::make_unique<ChorusDsp>();
        dsp->prepare (sr, 512, 2);
        auto warm = silence (0.2, sr);   // Glättung auf Zielwerte bringen
        run (*dsp, warm, s);
        dsp->reset();
        return dsp;
    }
}

int main()
{
    Report r ("FH Chorus");

    // Mix 0: unverändert, ohne Latenz
    {
        ChorusDsp::Settings s;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = impulse (4096, 100);
        run (dsp, x, s);
        r.check (indexOfPeak (x) == 100 && near (x.getSample (0, 100), 1.0f, 1.0e-6f) && near (peak (x, 101), 0.0f, 1.0e-6f),
                 "Mix 0: Signal unverändert, Latenz 0 Samples");
    }

    // Mix 50: trockener Anteil kommt sofort (keine Latenz), nasser Anteil nach der Grundverzögerung
    {
        ChorusDsp::Settings s;
        s.mix = 0.5f;
        s.depth = 0.0f;
        s.voices = 1;
        s.delayMs = 12.0f;
        auto dsp = make (s);
        auto x = impulse (4096, 100);
        run (dsp, x, s);
        const int wetAt = 100 + juce::roundToInt (12.0 * sr / 1000.0);
        r.check (near (x.getSample (0, 100), 0.5f, 1.0e-4f), "Mix 50 %: trockener Anteil sofort, halber Pegel");
        float wetPeak = 0.0f;
        int wetIndex = 0;
        for (int i = 200; i < 4096; ++i)
            if (std::abs (x.getSample (0, i)) > wetPeak) { wetPeak = std::abs (x.getSample (0, i)); wetIndex = i; }
        r.check (std::abs (wetIndex - wetAt) <= 1 && near (wetPeak, 0.5f, 0.02f),
                 "Delay 12 ms: nasser Impuls bei Sample " + String (wetIndex) + " (soll " + String (wetAt) + ")");
    }

    // Modulation wirkt: 1 kHz wird bei voller Tiefe in der Tonhöhe verschmiert
    {
        ChorusDsp::Settings s;
        s.mix = 1.0f;
        s.depth = 1.0f;
        s.rateHz = 1.0f;
        s.voices = 1;
        auto dsp = make (s);
        auto x = sine (1000.0, 2.0, sr, 0.5f);
        run (dsp, x, s);
        const float m = magnitudeAt (x, 1000.0, sr, 0, 48000, 48000);
        r.check (m < 0.25f, "Tiefe 100 %: 1-kHz-Anteil verschmiert auf " + fmt (m, 3) + " (Eingang 0,5)");
    }

    // Pegel: 4 Stimmen auf Rauschen bleiben etwa so laut wie das Original
    {
        ChorusDsp::Settings s;
        s.mix = 1.0f;
        s.voices = 4;
        auto dsp = make (s);
        auto x = noise (2.0, sr, 0.5f);
        const float inDb = rmsDb (x, 48000, 48000);
        run (dsp, x, s);
        const float outDb = rmsDb (x, 48000, 48000);
        r.check (near (outDb, inDb, 1.5f), "4 Stimmen, Rauschen: Pegel " + fmt (outDb - inDb) + " dB zum Original (soll +-1,5)");
    }

    // Spread: 0 % -> links = rechts, 100 % -> Kanäle verschieden
    {
        for (float spread : { 0.0f, 1.0f })
        {
            ChorusDsp::Settings s;
            s.mix = 1.0f;
            s.depth = 1.0f;
            s.spread = spread;
            auto dsp = make (s);
            auto x = sine (440.0, 1.0, sr, 0.5f);
            run (dsp, x, s);
            float diff = 0.0f;
            for (int i = 24000; i < 48000; ++i)
                diff = juce::jmax (diff, std::abs (x.getSample (0, i) - x.getSample (1, i)));
            if (spread == 0.0f)
                r.check (diff < 1.0e-5f, "Spread 0 %: links und rechts gleich");
            else
                r.check (diff > 0.05f, "Spread 100 %: links und rechts verschieden (Abstand " + fmt (diff, 3) + ")");
        }
    }

    // Stimmen und Tiefe umschalten ohne Knackser
    {
        ChorusDsp::Settings a, b;
        a.voices = 1; a.depth = 0.1f; a.delayMs = 8.0f; a.mix = 1.0f;
        b.voices = 4; b.depth = 1.0f; b.delayMs = 30.0f; b.mix = 1.0f;
        auto dsp = make (a);
        auto x = sine (200.0, 2.0, sr, 0.5f);
        run (dsp, x, a, 0, 48000);
        run (dsp, x, b, 48000, 48000);
        const float step = maxStep (Buffer (x.getArrayOfWritePointers(), 2, 2400, 93600));
        r.check (step < 0.06f, "Stimmen 1->4, Delay 8->30 ms: ohne Sprung (größter Schritt " + fmt (step, 4) + ")");
    }

    // Mono, extreme Einstellungen, Stille
    {
        ChorusDsp::Settings s;
        s.mix = 1.0f; s.depth = 1.0f; s.rateHz = 8.0f; s.delayMs = 5.0f; s.voices = 4;
        ChorusDsp dsp;
        dsp.prepare (sr, 512, 1);
        auto mono = noise (1.0, sr, 1.0f, 1);
        run (dsp, mono, s);
        r.check (allFinite (mono) && rms (mono, 24000, 24000) > 0.1f, "Mono, Extremwerte, lautes Rauschen: gültig");

        auto quiet = silence (0.5, sr);
        ChorusDsp dsp2;
        dsp2.prepare (sr, 512, 2);
        run (dsp2, quiet, s);
        r.check (peak (quiet) < 1.0e-6f, "Stille bleibt still");
    }

    return r.finish();
}
