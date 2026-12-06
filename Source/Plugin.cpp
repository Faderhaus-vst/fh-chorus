#include "PbPlugin.h"
#include "ChorusDsp.h"

using namespace juce;

/** FH Chorus: Rate, Depth, Delay, Stimmen, Spread, Mix - ohne Latenz. */
class ChorusProcessor : public pb::Processor
{
public:
    ChorusProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::floatParam ("rate", "param.rate", 0.05f, 8.0f, 0.8f, "Hz", 0.8f, 2));
        layout.add (pb::percentParam ("depth", "param.depth", 0.5f));
        layout.add (pb::msParam ("delay", "param.delay", 5.0f, 40.0f, 12.0f));
        layout.add (pb::choiceParam ("voices", "param.voices", { "1", "2", "3", "4" }, 1));
        layout.add (pb::percentParam ("spread", "param.spread", 0.6f));
        layout.add (pb::percentParam ("mix", "param.mix", 0.5f));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "rate", "depth", "delay", "voices", "spread", "mix" }; }
    Point<int> getEditorSize() const override { return { 640, 340 }; }
    std::unique_ptr<Component> createDisplay() override;
    Colour getPluginColour() const override { return Colour (0xFF7A5CFF); }
    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Rate 0,8 Hz, Depth 50 %, Delay 12 ms, 2 Stimmen, Spread 60 %, Mix 50 %). Stimmen: Index 0..3 = 1..4.
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Gesang", "Gesang verbreitern",   { { "rate", 0.4f }, { "depth", 25 }, { "delay", 15 }, { "spread", 80 }, { "mix", 30 } } },
            { "Gesang", "Dopplung",             { { "rate", 0.6f }, { "depth", 35 }, { "delay", 20 }, { "voices", 2 }, { "spread", 100 }, { "mix", 45 } } },

            { "Gitarre", "Klassischer Chorus",  { { "delay", 10 }, { "voices", 0 } } },
            { "Gitarre", "Achtziger",           { { "rate", 1.2f }, { "depth", 70 }, { "delay", 8 } } },

            { "Synth", "Pad schweben",          { { "rate", 0.25f }, { "depth", 60 }, { "delay", 18 }, { "voices", 3 }, { "spread", 100 }, { "mix", 55 } } },
            { "Synth", "Dick und breit",        { { "rate", 0.5f }, { "depth", 80 }, { "delay", 25 }, { "voices", 3 }, { "spread", 100 }, { "mix", 60 } } },

            { "Kreativ", "Leiern",              { { "rate", 3 }, { "depth", 60 }, { "voices", 0 }, { "mix", 100 } } },
            { "Kreativ", "Seekrank",            { { "rate", 6 }, { "depth", 100 }, { "delay", 30 }, { "voices", 3 }, { "spread", 100 }, { "mix", 70 } } },
        };
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, currentSettings());
    }

    ChorusDsp::Settings currentSettings() const
    {
        ChorusDsp::Settings s;
        s.rateHz = param ("rate");
        s.depth = param ("depth");
        s.delayMs = param ("delay");
        s.voices = (int) param ("voices") + 1;
        s.spread = param ("spread");
        s.mix = param ("mix");
        return s;
    }

    ChorusDsp dsp;
};

/** Anzeige: wie sich die Verzögerung jeder Stimme über einen LFO-Durchlauf bewegt (links voll, rechts blass). */
class ChorusDisplay : public pb::Display, private Timer
{
public:
    explicit ChorusDisplay (ChorusProcessor& p) : processor (p) { startTimerHz (30); }

    void paintBackground (Graphics& g, Rectangle<float> area, const ds::AluTheme& t, Colour) override
    {
        const auto plot = plotFor (area);
        g.setColour (t.grid);
        for (int i = 0; i < 4; ++i)
            g.fillRect (Rectangle<float> (plot.getX(), plot.getY() + plot.getHeight() * (float) i / 4.0f, plot.getWidth(), 1.0f));
        for (int i = 1; i < 4; ++i)
            g.fillRect (Rectangle<float> (plot.getX() + plot.getWidth() * (float) i / 4.0f, plot.getY(), 1.0f, plot.getHeight()));
        g.setColour (t.gridStrong);
        g.fillRect (Rectangle<float> (plot.getX(), plot.getBottom(), plot.getWidth(), 1.0f));
    }

    void paintContent (Graphics& g, Rectangle<float> area, const ds::AluTheme& t, Colour pc) override
    {
        const auto s = processor.currentSettings();
        // Achse passt sich an: von 0 bis knapp über die längste Verzögerung der aktiven Stimmen
        const float longest = s.delayMs * (1.0f + 0.13f * (float) (s.voices - 1) + 0.4f);
        const float maxMs = std::ceil (longest * 1.15f / 5.0f) * 5.0f;

        const auto plot = plotFor (area);
        g.setColour (t.scale);
        g.setFont (ds::alu::scaleFont());
        g.drawText ("0 ms", Rectangle<float> (area.getX() + 8.0f, plot.getBottom() - 7.0f, 40.0f, 14.0f), Justification::centredLeft);
        g.drawText (String (roundToInt (maxMs)) + " ms", Rectangle<float> (area.getX() + 8.0f, plot.getY() - 7.0f, 40.0f, 14.0f),
                    Justification::centredLeft);

        auto yFor = [&] (float ms) { return plot.getBottom() - plot.getHeight() * ms / maxMs; };

        for (int ch = 1; ch >= 0; --ch)
        {
            if (ch == 1 && s.spread < 0.01f)
                continue;

            for (int v = 0; v < s.voices; ++v)
            {
                Path path;
                const float offset = ch == 1 ? 0.25f * s.spread : 0.0f;
                for (int x = 0; x <= 120; ++x)
                {
                    const float ph = (float) x / 120.0f;
                    const auto pt = Point<float> (plot.getX() + ph * plot.getWidth(),
                                                  yFor (ChorusDsp::voiceDelayMs (s.delayMs, s.depth, v, ph + offset)));
                    x == 0 ? path.startNewSubPath (pt) : path.lineTo (pt);
                }
                if (ch == 1)
                {
                    g.setColour (pc.withAlpha (0.35f));   // rechter Kanal (Spread) gedämpft
                    g.strokePath (path, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
                }
                else
                {
                    ds::alu::strokeGlow (g, path, pc, 2.0f, 2.2f);
                }
            }
        }

        // aktuelle Position des LFO
        const float ph = processor.dsp.getPhase();
        const float x = plot.getX() + ph * plot.getWidth();
        g.setColour (t.gridStrong);
        g.fillRect (Rectangle<float> (x, plot.getY(), 1.0f, plot.getHeight()));
        for (int v = 0; v < s.voices; ++v)
            ds::alu::drawHandle (g, { x, yFor (ChorusDsp::voiceDelayMs (s.delayMs, s.depth, v, ph)) }, pc, t);

        // Statuszeile oben rechts (Schema 7a, Kit)
        drawStatus (g, area, String (s.voices) + " " + pb::tr ("param.voices") + String::fromUTF8 (" · ") + String (s.rateHz, 2) + " Hz");
    }

private:
    static Rectangle<float> plotFor (Rectangle<float> area) { return area.reduced (16.0f, 14.0f).withTrimmedLeft (44.0f); }

    void timerCallback() override { repaint(); }

    ChorusProcessor& processor;
};

std::unique_ptr<Component> ChorusProcessor::createDisplay() { return std::make_unique<ChorusDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChorusProcessor(); }
