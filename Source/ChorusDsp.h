#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include "ModDelay.h"

/** DSP von FH Chorus - ohne JUCE-Processor, damit der Test ihn direkt messen kann.
    Bis zu 4 Stimmen lesen aus einer Verzögerung, deren Zeit ein Sinus-LFO moduliert. Das trockene Signal läuft
    unverzögert durch (Latenz 0). Rechts läuft der LFO um bis zu 90° versetzt (Spread). */
class ChorusDsp
{
public:
    static constexpr int maxVoices = 4;

    struct Settings
    {
        float rateHz = 0.8f;    // LFO-Geschwindigkeit
        float depth = 0.5f;     // 0..1: Modulation bis +-40 % der Grundverzögerung
        float delayMs = 12.0f;  // Grundverzögerung 5..40 ms
        int voices = 2;         // 1..4
        float spread = 0.6f;    // 0..1: LFO rechts um bis zu 90° versetzt
        float mix = 0.5f;       // 0..1
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    /** Verarbeitet den Block an Ort und Stelle. Einstellungen werden pro Block übernommen und geglättet. */
    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Aktuelle LFO-Phase 0..1 (für die Anzeige). */
    float getPhase() const noexcept { return phaseOut.load(); }

    /** Verzögerung einer Stimme in ms bei LFO-Phase 'phase' (Zyklen) - gemeinsam für DSP und Anzeige. */
    static float voiceDelayMs (float delayMs, float depth, int voice, float phase) noexcept
    {
        constexpr float offsets[maxVoices] = { 0.0f, 0.5f, 0.25f, 0.75f };
        const float base = delayMs * (1.0f + 0.13f * (float) voice);
        return base + depth * 0.4f * delayMs * std::sin (juce::MathConstants<float>::twoPi * (phase + offsets[voice]));
    }

private:
    double sampleRate = 44100.0, phase = 0.0;
    std::array<ModDelay, 2> lines;
    juce::SmoothedValue<float> depth { 0.5f }, delay { 12.0f }, spread { 0.6f }, mix { 0.5f };
    std::array<juce::SmoothedValue<float>, maxVoices> gains;
    std::atomic<float> phaseOut { 0.0f };
};
