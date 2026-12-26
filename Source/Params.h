#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace prx
{
using APVTS = juce::AudioProcessorValueTreeState;

inline juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

// Figuras rítmicas en negras (quarter notes)
inline const juce::StringArray divisionNames { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32",
                                               "1/2.", "1/4.", "1/8.", "1/16.", "1/2T", "1/4T", "1/8T", "1/16T" };
inline constexpr float divisionBeats[] { 4.f, 2.f, 1.f, .5f, .25f, .125f,
                                         3.f, 1.5f, .75f, .375f, 4.f / 3.f, 2.f / 3.f, 1.f / 3.f, 1.f / 6.f };

inline const char* const moduleIds[] { "mic", "gate", "tune", "eq", "deess", "comp", "sat", "exc", "flg", "dist", "fgate", "rev", "dly" };
inline constexpr int numModules = 13;

inline APVTS::ParameterLayout createLayout()
{
    APVTS::ParameterLayout layout;

    auto f = [&] (const juce::String& id, const juce::String& name, float lo, float hi, float def, const juce::String& unit, float centre = 0.f)
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (centre > 0.f) r.setSkewForCentre (centre);
        auto attr = juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([unit] (float v, int)
            {
                if (unit == "Hz" && v >= 1000.f) return juce::String (v / 1000.f, 1) + " kHz";
                if (unit == "Hz")  return juce::String (v, v < 20.f ? 2 : 0) + " Hz";
                if (unit == "%")   return juce::String (juce::roundToInt (v)) + "%";
                if (unit == ":1")  return juce::String (v, 1) + ":1";
                return juce::String (v, unit == "s" || unit == "" ? 2 : 1) + " " + unit;
            })
            .withValueFromStringFunction ([] (const juce::String& t)
            {
                const float v = t.getFloatValue();
                return t.containsIgnoreCase ("k") ? v * 1000.f : v;
            });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, attr));
    };
    auto c = [&] (const juce::String& id, const juce::String& name, const juce::StringArray& items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };
    auto b = [&] (const juce::String& id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };

    b ("bypass_all", "Bypass All", false);
    const char* moduleNames[] { "Mic Gain", "Gate", "Vox-Tune", "EQ", "De-Esser", "Multiband", "Saturator", "Exciter", "Flanger", "Distortion", "Filter Gate", "Reverb", "Delay" };
    for (int i = 0; i < numModules; ++i)   // los efectos creativos parten desactivados
        b (juce::String (moduleIds[i]) + "_bypass", juce::String (moduleNames[i]) + " Bypass", i >= 8 && i <= 10);

    f ("mic_gain", "Input Gain", -24, 24, 0, "dB");

    f ("gate_thresh", "Gate Threshold", -80, 0, -45, "dB");
    f ("gate_attack", "Gate Attack", 0.1f, 100, 5, "ms", 10);
    f ("gate_hold", "Gate Hold", 0, 500, 60, "ms", 100);
    f ("gate_release", "Gate Release", 10, 1000, 120, "ms", 150);

    c ("tune_key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    c ("tune_scale", "Scale", { "Major", "Minor", "Chromatic", "Personalizada" }, 1);
    f ("tune_amount", "Tune Intensity", 0, 100, 70, "%");
    f ("tune_human", "Humanizer", 0, 100, 50, "%");
    f ("tune_vibrato", "Vibrato", 0, 100, 0, "%");
    f ("tune_speed", "Retune Speed", 0, 400, 30, "ms", 80);
    const char* notes[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (int i = 0; i < 12; ++i)
        b ("tune_note" + juce::String (i), juce::String ("Nota ") + notes[i], true);

    const juce::StringArray slopes { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" };
    f ("eq_hpf", "HPF Freq", 20, 1000, 80, "Hz", 120);
    c ("eq_hpf_slope", "HPF Slope", slopes, 1);
    f ("eq_hpf_q", "HPF Resonance", 0.5f, 2.f, 1, "", 1);
    f ("eq_low_freq", "Low Freq", 60, 1000, 250, "Hz", 250);
    f ("eq_low_gain", "Low Gain", -12, 12, 0, "dB");
    f ("eq_low_q", "Low Q", 0.2f, 8, 1, "", 1);
    f ("eq_mid_freq", "Mid High Freq", 500, 12000, 4000, "Hz", 3000);
    f ("eq_mid_gain", "Mid High Gain", -12, 12, 2, "dB");
    f ("eq_mid_q", "Mid High Q", 0.2f, 8, 1, "", 1);
    f ("eq_lpf", "LPF Freq", 2000, 20000, 16000, "Hz", 8000);
    c ("eq_lpf_slope", "LPF Slope", slopes, 0);
    f ("eq_lpf_q", "LPF Resonance", 0.5f, 2.f, 1, "", 1);

    f ("deess_thresh", "De-Esser Threshold", -60, 0, -28, "dB");
    f ("deess_range", "De-Esser Range", -18, 0, -6, "dB");
    f ("deess_freq", "De-Esser Frequency", 2000, 12000, 6500, "Hz", 6000);

    f ("comp_x1", "Crossover Low/Mid", 80, 800, 250, "Hz", 250);
    f ("comp_x2", "Crossover Mid/High", 1500, 10000, 4000, "Hz", 4000);
    const char* bands[] { "low", "mid", "high" };
    const float th[] { -18, -20, -22 };
    for (int i = 0; i < 3; ++i)
    {
        const juce::String p = "comp_" + juce::String (bands[i]), n = juce::String (bands[i]).toUpperCase() + " ";
        f (p + "_thresh", n + "Threshold", -60, 0, th[i], "dB");
        f (p + "_ratio", n + "Ratio", 1, 20, 2, ":1", 4);
        f (p + "_attack", n + "Attack", 0.1f, 200, i == 0 ? 20.f : 8.f, "ms", 20);
        f (p + "_release", n + "Release", 10, 1000, i == 0 ? 180.f : 100.f, "ms", 150);
        f (p + "_makeup", n + "Makeup", 0, 18, 0, "dB");
    }

    f ("sat_drive", "Saturator Drive", 0, 100, 25, "%");
    f ("sat_mix", "Saturator Mix", 0, 100, 100, "%");
    f ("sat_out", "Saturator Output", -18, 12, 0, "dB");
    c ("sat_mode", "Saturator Mode", { "Warm", "Tube", "Tape", "Analog" }, 0);

    f ("exc_amount", "Exciter Amount", 0, 100, 40, "%");
    f ("exc_mix", "Exciter Mix", 0, 100, 40, "%");
    c ("exc_color", "Exciter Color", { "Presence", "Bright", "Air" }, 2);
    f ("exc_out", "Exciter Output", -18, 12, 0, "dB");

    f ("flg_rate", "Flanger Rate", 0.05f, 5, 0.3f, "Hz", 0.8f);
    f ("flg_depth", "Flanger Depth", 0, 100, 60, "%");
    f ("flg_feedback", "Flanger Feedback", -90, 90, 30, "%");
    f ("flg_mix", "Flanger Mix", 0, 100, 40, "%");

    f ("dist_drive", "Distortion Drive", 0, 100, 50, "%");
    f ("dist_tone", "Distortion Tone", 0, 100, 60, "%");
    f ("dist_mix", "Distortion Mix", 0, 100, 40, "%");
    f ("dist_out", "Distortion Output", -24, 12, -3, "dB");
    c ("dist_mode", "Distortion Mode", { "Soft", "Hard", "Analog", "Fuzz" }, 0);

    c ("fgate_sync", "Filter Gate Modo", { "Sync", "Libre" }, 0);
    c ("fgate_time", "Filter Gate Time", divisionNames, 3);
    f ("fgate_ms", "Filter Gate Tiempo libre", 20, 2000, 250, "ms", 250);
    c ("fgate_filter", "Filter Gate Filtro", { "LPF", "HPF", "BPF", "OFF" }, 0);
    f ("fgate_thresh", "Filter Gate Threshold", -60, 0, -30, "dB");
    f ("fgate_depth", "Filter Gate Depth", -60, 0, -24, "dB");
    f ("fgate_attack", "Filter Gate Attack", 0.5f, 100, 3, "ms", 10);
    f ("fgate_release", "Filter Gate Release", 5, 500, 40, "ms", 60);
    for (int i = 0; i < 16; ++i)
        b ("fgate_step" + juce::String (i), "Paso " + juce::String (i + 1), i % 4 < 2);

    f ("rev_mix", "Reverb Mix", 0, 100, 15, "%");
    f ("rev_decay", "Reverb Decay", 0.2f, 10, 2.5f, "s", 2);
    f ("rev_predelay", "Reverb Pre-Delay", 0, 200, 25, "ms");
    f ("rev_tone", "Reverb Tone", 0, 100, 50, "%");
    f ("rev_size", "Reverb Size", 0, 100, 50, "%");
    c ("rev_type", "Reverb Type", { "Plate", "Hall", "Room", "Studio" }, 0);

    f ("dly_mix", "Delay Mix", 0, 100, 12, "%");
    c ("dly_sync", "Delay Modo", { "Sync", "Libre" }, 0);
    c ("dly_time", "Delay Time", divisionNames, 2);
    f ("dly_ms", "Delay Tiempo libre", 1, 2000, 375, "ms", 300);
    f ("dly_feedback", "Delay Feedback", 0, 95, 35, "%");
    f ("dly_tone", "Delay Tone", 0, 100, 50, "%");
    b ("dly_pingpong", "Ping Pong", false);
    f ("dly_width", "Stereo Width", 0, 100, 100, "%");

    return layout;
}
} // namespace prx
