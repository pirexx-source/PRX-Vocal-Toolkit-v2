#pragma once
#include "Common.h"

namespace prx
{
struct Flanger : Module
{
    std::atomic<float> *rate, *depth, *fb, *mix;
    Line line[2]; double sr = 44100; float phase = 0; Smooth sd, sf, sm;
    explicit Flanger (APVTS& p) : rate (raw (p, "flg_rate")), depth (raw (p, "flg_depth")), fb (raw (p, "flg_feedback")), mix (raw (p, "flg_mix")) {}
    void prepare (double s, int) override
    {
        sr = s; for (auto& l : line) l.prepare (int (0.02 * s));
        sd.prepare (s); sf.prepare (s); sm.prepare (s); reset();
    }
    void reset() override { for (auto& l : line) l.reset(); phase = 0; }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        const float inc = rate->load() / (float) sr;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float d = sd (depth->load() / 100.f), f = sf (fb->load() / 100.f), m = sm (mix->load() / 100.f);
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                const float mod = 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * (phase + 0.25f * (float) c));
                const float x = b.getSample (c, i), y = line[c].read ((float) (sr * 0.001) * (1.f + 5.f * d * mod));
                line[c].push (x + y * f);
                b.setSample (c, i, x * (1 - 0.5f * m) + y * 0.5f * m);
            }
            phase += inc; if (phase >= 1) phase -= 1;
        }
    }
};

/** Gate rítmico de 16 pasos con filtro que sigue al patrón. */
struct FilterGate : Module
{
    std::atomic<float> *sync, *time, *ms, *filter, *thresh, *depth, *attack, *release, *step[16];
    double sr = 44100, freeSteps = 0; float g = 1, env = 0; Biquad bq; Coeffs coeffs;
    std::atomic<int> currentStep { 0 };
    explicit FilterGate (APVTS& p) : sync (raw (p, "fgate_sync")), time (raw (p, "fgate_time")), ms (raw (p, "fgate_ms")),
        filter (raw (p, "fgate_filter")), thresh (raw (p, "fgate_thresh")), depth (raw (p, "fgate_depth")),
        attack (raw (p, "fgate_attack")), release (raw (p, "fgate_release"))
    {
        for (int i = 0; i < 16; ++i) step[i] = raw (p, "fgate_step" + juce::String (i));
    }
    void prepare (double s, int) override { sr = s; reset(); }
    void reset() override { g = 1; env = 0; freeSteps = 0; bq.reset(); }
    void process (juce::AudioBuffer<float>& b, const Transport& t) override
    {
        const bool synced = sync->load() < 0.5f;
        const double beats = divisionBeats[(int) time->load()];
        const double inc = synced ? t.bpm / 60.0 / sr / beats : 1.0 / (ms->load() * 0.001 * sr);
        if (synced && t.playing) freeSteps = t.ppq / beats;
        const float floorG = dbToGain (depth->load()), th = dbToGain (thresh->load());
        const float ca = timeCoeff (attack->load(), sr), cr = timeCoeff (release->load(), sr), ce = timeCoeff (80.f, sr);
        const int ft = (int) filter->load();
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const int s = (int) (((long long) std::floor (freeSteps)) & 15);
            freeSteps += inc;
            float key = 0; for (int c = 0; c < b.getNumChannels(); ++c) key = std::max (key, std::abs (b.getSample (c, i)));
            env = key > env ? key : ce * env + (1 - ce) * key;
            // bajo el threshold la voz pasa sin efecto
            const float target = (env < th || step[s]->load() > 0.5f) ? 1.f : floorG;
            const float k = target > g ? ca : cr;
            g = target + k * (g - target);
            if ((i & 15) == 0 && ft < 3)
            {
                const float open = floorG < 0.999f ? juce::jlimit (0.f, 1.f, (g - floorG) / (1 - floorG)) : 1.f;
                if (ft == 0)      coeffs = Coeffs::make (Coeffs::lowPass, sr, 400.f * std::pow (45.f, open), 1.2f);
                else if (ft == 1) coeffs = Coeffs::make (Coeffs::highPass, sr, 2000.f * std::pow (0.01f, open), 0.9f);
                else              coeffs = Coeffs::make (Coeffs::bandPass, sr, 500.f * std::pow (6.f, open), 0.8f);
            }
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                float x = b.getSample (c, i);
                if (ft < 3) x = bq.process (coeffs, x, c);
                b.setSample (c, i, x * g);
            }
            currentStep.store (s, std::memory_order_relaxed);
        }
    }
};

/** Reverb FDN de 8 líneas (matriz Householder) con difusores de entrada. */
struct Reverb : Module
{
    static constexpr int N = 8;
    std::atomic<float> *mix, *decay, *pre, *tone, *size, *type;
    double sr = 44100;
    Line line[N], diffuser[4], preLine;
    float damp[N] {}; Smooth sm, sp, sLen;
    explicit Reverb (APVTS& p) : mix (raw (p, "rev_mix")), decay (raw (p, "rev_decay")), pre (raw (p, "rev_predelay")),
        tone (raw (p, "rev_tone")), size (raw (p, "rev_size")), type (raw (p, "rev_type")) {}
    void prepare (double s, int) override
    {
        sr = s;
        for (auto& l : line) l.prepare (int (0.2 * s));
        for (auto& l : diffuser) l.prepare (int (0.03 * s));
        preLine.prepare (int (0.21 * s));
        sm.prepare (s); sp.prepare (s, 60.f); sLen.prepare (s, 120.f);
        reset();
    }
    void reset() override { for (auto& l : line) l.reset(); for (auto& l : diffuser) l.reset(); preLine.reset(); std::fill (damp, damp + N, 0.f); }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        static constexpr float base[N] { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.7f, 73.3f };
        const float typeScale[] { 0.8f, 1.6f, 0.45f, 0.65f }, typeDiff[] { 0.72f, 0.65f, 0.55f, 0.6f };
        const int t = (int) type->load(), ch = b.getNumChannels();
        const float scale = sLen.block (typeScale[t] * (0.5f + size->load() / 100.f), b.getNumSamples());
        const float rt = decay->load(), k = typeDiff[t];
        const float cut = 1500.f * std::pow (12.f, tone->load() / 100.f);
        const float a = 1.f - std::exp (-juce::MathConstants<float>::twoPi * cut / (float) sr);
        float len[N], fbg[N];
        for (int j = 0; j < N; ++j)
        {
            len[j] = base[j] * scale * 0.001f * (float) sr;
            fbg[j] = std::pow (10.f, -3.f * len[j] / (rt * (float) sr));       // -60 dB tras "decay" segundos
        }
        const float dms[] { 4.7f, 3.6f, 12.7f, 9.3f };
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float m = sm (mix->load() / 100.f), pd = sp (pre->load() * 0.001f * (float) sr);
            float in = 0; for (int c = 0; c < ch; ++c) in += b.getSample (c, i);
            preLine.push (in / (float) ch);
            float x = preLine.read (pd + 1.f);
            for (int j = 0; j < 4; ++j)
            {
                const float d = diffuser[j].read (dms[j] * 0.001f * (float) sr), v = x + k * d;
                diffuser[j].push (v); x = d - k * v;
            }
            float o[N], sum = 0;
            for (int j = 0; j < N; ++j)
            {
                damp[j] += a * (line[j].read (len[j]) - damp[j]);
                o[j] = damp[j] * fbg[j]; sum += o[j];
            }
            for (int j = 0; j < N; ++j) line[j].push (x + o[j] - sum * (2.f / N));
            const float wet[2] { (o[0] - o[2] + o[4] - o[6]) * 0.6f, (o[1] - o[3] + o[5] - o[7]) * 0.6f };
            for (int c = 0; c < ch; ++c)
                b.setSample (c, i, b.getSample (c, i) * (1 - 0.5f * m) + (ch == 1 ? 0.5f * (wet[0] + wet[1]) : wet[c]) * m);
        }
    }
};

struct Delay : Module
{
    std::atomic<float> *mix, *sync, *time, *ms, *fb, *tone, *ping, *width;
    double sr = 44100; Line line[2]; float damp[2] {}; Smooth sm, sf, st;
    explicit Delay (APVTS& p) : mix (raw (p, "dly_mix")), sync (raw (p, "dly_sync")), time (raw (p, "dly_time")), ms (raw (p, "dly_ms")),
        fb (raw (p, "dly_feedback")), tone (raw (p, "dly_tone")), ping (raw (p, "dly_pingpong")), width (raw (p, "dly_width")) {}
    void prepare (double s, int) override
    {
        sr = s; for (auto& l : line) l.prepare (int (8.0 * s));
        sm.prepare (s); sf.prepare (s); st.prepare (s, 120.f); reset();
    }
    void reset() override { for (auto& l : line) l.reset(); damp[0] = damp[1] = 0; }
    void process (juce::AudioBuffer<float>& b, const Transport& t) override
    {
        const int ch = b.getNumChannels();
        const double seconds = sync->load() < 0.5f ? divisionBeats[(int) time->load()] * 60.0 / t.bpm : ms->load() * 0.001;
        const float target = (float) juce::jlimit (1.0, 8.0 * sr, seconds * sr);
        const float a = 1.f - std::exp (-juce::MathConstants<float>::twoPi * 800.f * std::pow (20.f, tone->load() / 100.f) / (float) sr);
        const bool pp = ch == 2 && ping->load() > 0.5f;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float d = st (target), m = sm (mix->load() / 100.f), f = sf (fb->load() / 100.f);
            float y[2] {};
            for (int c = 0; c < ch; ++c) { damp[c] += a * (line[c].read (d) - damp[c]); y[c] = damp[c]; }
            if (pp)
            {
                line[0].push (0.5f * (b.getSample (0, i) + b.getSample (1, i)) + y[1] * f);
                line[1].push (y[0] * f);
            }
            else for (int c = 0; c < ch; ++c) line[c].push (b.getSample (c, i) + y[c] * f);
            if (ch == 2)
            {
                const float mid = 0.5f * (y[0] + y[1]), side = 0.5f * (y[0] - y[1]) * width->load() / 100.f;
                y[0] = mid + side; y[1] = mid - side;
            }
            for (int c = 0; c < ch; ++c) b.setSample (c, i, b.getSample (c, i) + y[c] * m);
        }
    }
};
} // namespace prx
