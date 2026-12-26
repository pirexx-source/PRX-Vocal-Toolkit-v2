#pragma once
#include "Common.h"

namespace prx
{
struct MicGain : Module
{
    std::atomic<float>* gain; Smooth s;
    std::atomic<float> levelDb { -100.f }; std::atomic<bool> clip { false };
    explicit MicGain (APVTS& p) : gain (raw (p, "mic_gain")) {}
    void prepare (double sr, int) override { s.prepare (sr); }
    void reset() override {}
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        const int ch = b.getNumChannels();
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float g = s (dbToGain (gain->load()));
            for (int c = 0; c < ch; ++c) b.getWritePointer (c)[i] *= g;
        }
    }
};

struct Gate : Module
{
    std::atomic<float> *thresh, *attack, *hold, *release;
    double sr = 44100; float env = 0, g = 1; int held = 0; bool open = false;
    explicit Gate (APVTS& p) : thresh (raw (p, "gate_thresh")), attack (raw (p, "gate_attack")),
                               hold (raw (p, "gate_hold")), release (raw (p, "gate_release")) {}
    void prepare (double s, int) override { sr = s; reset(); }
    void reset() override { env = 0; g = 1; held = 0; open = false; meter = 0; }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        const float openAt = dbToGain (thresh->load()), closeAt = openAt * 0.7f;   // histéresis de 3 dB
        const float ca = timeCoeff (attack->load(), sr), cr = timeCoeff (release->load(), sr), ce = timeCoeff (15.f, sr);
        const int holdSamples = int (hold->load() * 0.001 * sr), ch = b.getNumChannels();
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float x = 0; for (int c = 0; c < ch; ++c) x = std::max (x, std::abs (b.getSample (c, i)));
            env = x > env ? x : ce * env + (1 - ce) * x;
            if (env >= openAt)                 { open = true; held = holdSamples; }
            else if (env < closeAt)            { if (held > 0) --held; else open = false; }
            const float target = open ? 1.f : 0.001f;                               // -60 dB
            const float k = target > g ? ca : cr;
            g = target + k * (g - target);
            for (int c = 0; c < ch; ++c) b.getWritePointer (c)[i] *= g;
        }
        meter = -gainToDb (g);
    }
};

/** Reduce solo la banda alta. Con 0 dB de reducción la señal se reconstruye exacta. */
struct DeEsser : Module
{
    std::atomic<float> *thresh, *range, *freq;
    double sr = 44100; Biquad split, detect; float env = 0, gr = 0;
    explicit DeEsser (APVTS& p) : thresh (raw (p, "deess_thresh")), range (raw (p, "deess_range")), freq (raw (p, "deess_freq")) {}
    void prepare (double s, int) override { sr = s; reset(); }
    void reset() override { split.reset(); detect.reset(); env = gr = 0; meter = 0; }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        const auto hp = Coeffs::make (Coeffs::highPass, sr, freq->load(), 0.707f);
        const float th = thresh->load(), maxGr = -range->load();
        const float ca = timeCoeff (0.5f, sr), cr = timeCoeff (60.f, sr);
        const int ch = b.getNumChannels();
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float high[2] {}, key = 0;
            for (int c = 0; c < ch; ++c)
            {
                high[c] = split.process (hp, b.getSample (c, i), c);
                key = std::max (key, std::abs (detect.process (hp, high[c], c)));
            }
            env = key > env ? ca * env + (1 - ca) * key : cr * env + (1 - cr) * key;
            gr = juce::jlimit (0.f, maxGr, gainToDb (env) - th);
            const float cut = dbToGain (-gr) - 1.f;
            for (int c = 0; c < ch; ++c) b.getWritePointer (c)[i] += cut * high[c];
        }
        meter = gr;
    }
};

struct Multiband : Module
{
    using LR = juce::dsp::LinkwitzRileyFilter<float>;
    struct Band { std::atomic<float> *th, *ratio, *att, *rel, *makeup; float env = 0; std::atomic<float> gr { 0 }; Smooth mk; };
    Band band[3];
    std::atomic<float> *x1, *x2;
    LR split1, split2, align;
    double sr = 44100;

    explicit Multiband (APVTS& p) : x1 (raw (p, "comp_x1")), x2 (raw (p, "comp_x2"))
    {
        const char* n[] { "low", "mid", "high" };
        for (int i = 0; i < 3; ++i)
        {
            const juce::String id = "comp_" + juce::String (n[i]);
            band[i].th = raw (p, id + "_thresh"); band[i].ratio = raw (p, id + "_ratio");
            band[i].att = raw (p, id + "_attack"); band[i].rel = raw (p, id + "_release");
            band[i].makeup = raw (p, id + "_makeup");
        }
        align.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
    }
    void prepare (double s, int channels) override
    {
        sr = s;
        const juce::dsp::ProcessSpec spec { s, 64, (juce::uint32) channels };
        split1.prepare (spec); split2.prepare (spec); align.prepare (spec);
        for (auto& b : band) b.mk.prepare (s);
        reset();
    }
    void reset() override { split1.reset(); split2.reset(); align.reset(); for (auto& b : band) { b.env = 0; b.gr = 0; } }
    void process (juce::AudioBuffer<float>& buf, const Transport&) override
    {
        split1.setCutoffFrequency (x1->load()); split2.setCutoffFrequency (x2->load()); align.setCutoffFrequency (x2->load());
        const int ch = buf.getNumChannels();
        float ca[3], cr[3];
        for (int k = 0; k < 3; ++k) { ca[k] = timeCoeff (band[k].att->load(), sr); cr[k] = timeCoeff (band[k].rel->load(), sr); }
        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            float v[3][2] {};
            for (int c = 0; c < ch; ++c)
            {
                float low, rest;
                split1.processSample (c, buf.getSample (c, i), low, rest);
                split2.processSample (c, rest, v[1][c], v[2][c]);
                v[0][c] = align.processSample (c, low);
            }
            float out[2] {};
            for (int k = 0; k < 3; ++k)
            {
                auto& b = band[k];
                const float key = std::max (std::abs (v[k][0]), std::abs (v[k][1]));
                b.env = key > b.env ? ca[k] * b.env + (1 - ca[k]) * key : cr[k] * b.env + (1 - cr[k]) * key;
                const float over = std::max (0.f, gainToDb (b.env) - b.th->load());
                const float gr = over * (1.f - 1.f / b.ratio->load());
                b.gr.store (gr, std::memory_order_relaxed);
                const float g = dbToGain (-gr) * b.mk (dbToGain (b.makeup->load()));
                for (int c = 0; c < ch; ++c) out[c] += v[k][c] * g;
            }
            for (int c = 0; c < ch; ++c) buf.setSample (c, i, out[c]);
        }
    }
};
} // namespace prx
