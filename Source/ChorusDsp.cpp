#include "ChorusDsp.h"

void ChorusDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    for (auto& l : lines)
        l.prepare ((int) std::ceil (0.1 * sr));   // max. 40 ms * 1,39 + 16 ms < 100 ms

    for (auto* v : { &depth, &delay, &spread, &mix })
        v->reset (sr, 0.05);
    for (auto& g : gains)
        g.reset (sr, 0.05);

    reset();
}

void ChorusDsp::reset()
{
    for (auto& l : lines)
        l.reset();
    phase = 0.0;
    phaseOut = 0.0f;

    for (auto* v : { &depth, &delay, &spread, &mix })
        v->setCurrentAndTargetValue (v->getTargetValue());
    for (auto& g : gains)
        g.setCurrentAndTargetValue (g.getTargetValue());
}

void ChorusDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int voices = juce::jlimit (1, maxVoices, s.voices);

    depth.setTargetValue (juce::jlimit (0.0f, 1.0f, s.depth));
    delay.setTargetValue (juce::jlimit (5.0f, 40.0f, s.delayMs));
    spread.setTargetValue (juce::jlimit (0.0f, 1.0f, s.spread));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));
    for (int v = 0; v < maxVoices; ++v)
        gains[(size_t) v].setTargetValue (v < voices ? 1.0f : 0.0f);

    const double increment = juce::jlimit (0.0, 50.0, (double) s.rateHz) / sampleRate;
    const float msToSamples = (float) (sampleRate / 1000.0);

    for (int i = 0; i < numSamples; ++i)
    {
        const float d = depth.getNextValue(), dl = delay.getNextValue(), sp = spread.getNextValue(), m = mix.getNextValue();

        float g[maxVoices], energy = 0.0f;
        for (int v = 0; v < maxVoices; ++v)
        {
            g[v] = gains[(size_t) v].getNextValue();
            energy += g[v] * g[v];
        }
        const float norm = 1.0f / std::sqrt (juce::jmax (1.0f, energy));   // gleiche Lautheit bei mehr Stimmen

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            const float x = data[i];
            auto& line = lines[(size_t) ch];
            line.push (x);

            const float p = (float) phase + (ch == 1 ? 0.25f * sp : 0.0f);
            float wet = 0.0f;
            for (int v = 0; v < maxVoices; ++v)
                if (g[v] > 0.0f)
                    wet += g[v] * line.read (voiceDelayMs (dl, d, v, p) * msToSamples);

            data[i] = x + m * (wet * norm - x);
        }

        phase += increment;
        if (phase >= 1.0)
            phase -= 1.0;
    }

    phaseOut = (float) phase;
}
