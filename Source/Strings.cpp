// FH Chorus: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.rate",    "Rate",    "Rate" },
        { "param.depth",   "Depth",   "Depth" },
        { "param.delay",   "Delay",   "Delay" },
        { "param.voices",  "Voices",  "Stimmen" },
        { "param.spread",  "Spread",  "Spread" },
        { "param.mix",     "Mix",     "Mix" },

        // Werks-Presets (Kategorien Gesang, Gitarre, Kreativ stehen im Kit)
        { "Gesang verbreitern",  "Wide Vocals",        "Gesang verbreitern" },
        { "Dopplung",            "Doubling",           "Dopplung" },
        { "Klassischer Chorus",  "Classic Chorus",     "Klassischer Chorus" },
        { "Achtziger",           "Eighties",           "Achtziger" },
        { "Pad schweben",        "Floating Pad",       "Pad schweben" },
        { "Dick und breit",      "Thick and Wide",     "Dick und breit" },
        { "Leiern",              "Warble",             "Leiern" },
        { "Seekrank",            "Seasick",            "Seekrank" },
    };
    return table;
}
