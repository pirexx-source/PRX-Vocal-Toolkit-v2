#pragma once
#include "Common.h"

namespace prx
{
struct Eq : Module
{
    std::atomic<float> *hpf, *hpfSlope, *hpfQ, *lf, *lg, *lq, *mf, *mg, *mq, *lpf, *lpfSlope, *lpfQ;
    double sr = 44100;
    Smooth sh, sl, sm, sg, smg;
    struct Design { Coeffs c[10]; int n = 0; };
    Biquad hp[4], lp[4], low, mid;

    explicit Eq (APVTS& p) : hpf (raw (p, "eq_hpf")), hpfSlope (raw (p, "eq_hpf_slope")), hpfQ (raw (p, "eq_hpf_q")),
        lf (raw (p, "eq_low_freq")), lg (raw (p, "eq_low_gain")), lq (raw (p, "eq_low_q")),
        mf (raw (p, "eq_mid_freq")), mg (raw (p, "eq_mid_gain")), mq (raw (p, "eq_mid_q")),
        lpf (raw (p, "eq_lpf")), lpfSlope (raw (p, "eq_lpf_slope")), lpfQ (raw (p, "eq_lpf_q")) {}

    // Butterworth de orden 2*stages; la resonancia multiplica la Q de la etapa más aguda
    static float butterQ (int stage, int stages, float res)
    {
        const float q = 1.f / (2.f * std::cos (juce::MathConstants<float>::pi * (float) (2 * stage + 1) / (float) (4 * stages)));
        return stage == stages - 1 ? q * res : q;
    }
    void prepare (double s, int) override
    {
        sr = s;
        for (auto* x : { &sh, &sl, &sm, &sg, &smg }) x->prepare (s, 30.f);
        reset();
    }
    void reset() override { for (auto& f : hp) f.reset(); for (auto& f : lp) f.reset(); low.reset(); mid.reset(); }

    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        const int num = b.getNumSamples();
        const int hn = (int) hpfSlope->load() + 1, ln = (int) lpfSlope->load() + 1;
        const float fh = sh.block (hpf->load(), num), fl = sl.block (lpf->load(), num);
        Coeffs ch[4], cl[4];
        for (int i = 0; i < hn; ++i) ch[i] = Coeffs::make (Coeffs::highPass, sr, fh, butterQ (i, hn, hpfQ->load()));
        for (int i = 0; i < ln; ++i) cl[i] = Coeffs::make (Coeffs::lowPass, sr, fl, butterQ (i, ln, lpfQ->load()));
        const auto cLow = Coeffs::make (Coeffs::peak, sr, lf->load(), lq->load(), sg.block (lg->load(), num));
        const auto cMid = Coeffs::make (Coeffs::peak, sr, sm.block (mf->load(), num), mq->load(), smg.block (mg->load(), num));
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            auto* d = b.getWritePointer (c);
            for (int i = 0; i < num; ++i)
            {
                float x = d[i];
                for (int k = 0; k < hn; ++k) x = hp[k].process (ch[k], x, c);
                x = mid.process (cMid, low.process (cLow, x, c), c);
                for (int k = 0; k < ln; ++k) x = lp[k].process (cl[k], x, c);
                d[i] = x;
            }
        }
    }
    /** Curva para la GUI (solo lee atómicos). */
    float responseDb (double freq) const
    {
        const double fs = std::max (sr, 44100.0);
        const int hn = (int) hpfSlope->load() + 1, ln = (int) lpfSlope->load() + 1;
        float m = Coeffs::make (Coeffs::peak, fs, lf->load(), lq->load(), lg->load()).magnitude (fs, freq)
                * Coeffs::make (Coeffs::peak, fs, mf->load(), mq->load(), mg->load()).magnitude (fs, freq);
        for (int i = 0; i < hn; ++i) m *= Coeffs::make (Coeffs::highPass, fs, hpf->load(), butterQ (i, hn, hpfQ->load())).magnitude (fs, freq);
        for (int i = 0; i < ln; ++i) m *= Coeffs::make (Coeffs::lowPass, fs, lpf->load(), butterQ (i, ln, lpfQ->load())).magnitude (fs, freq);
        return gainToDb (m);
    }
};

/** Oversampling 4x compartido, con retardo de la señal seca para mezclar en fase. */
struct Oversampled : Module
{
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::AudioBuffer<float> dry;
    Line dryLine[2]; int lat = 0; double sr = 44100;
    int latency() const override { return lat; }
    void prepare (double s, int channels) override
    {
        sr = s;
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) channels, 2,
                juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing (64);
        lat = juce::roundToInt (os->getLatencyInSamples());
        dry.setSize (channels, 64);
        for (auto& l : dryLine) l.prepare (lat + 8);
        reset();
    }
    void reset() override { if (os) os->reset(); for (auto& l : dryLine) l.reset(); }
    void storeDry (const juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                dryLine[c].push (b.getSample (c, i));
                dry.setSample (c, i, dryLine[c].read ((float) lat + 1.f));
            }
    }
};

struct Saturator : Oversampled
{
    std::atomic<float> *drive, *mix, *outGain, *mode;
    Smooth sd, sm, so; float dcX[2] {}, dcY[2] {}, tape[2] {};
    explicit Saturator (APVTS& p) : drive (raw (p, "sat_drive")), mix (raw (p, "sat_mix")), outGain (raw (p, "sat_out")), mode (raw (p, "sat_mode")) {}
    void prepare (double s, int ch) override { Oversampled::prepare (s, ch); sd.prepare (s); sm.prepare (s); so.prepare (s); }
    void reset() override { Oversampled::reset(); for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = tape[c] = 0; }
    static float shape (int m, float x)
    {
        switch (m)
        {
            case 0:  return std::tanh (x);
            case 1:  return x >= 0 ? std::tanh (x) : std::tanh (0.7f * x) / 0.7f;    // armónicos pares
            case 2:  return x / std::sqrt (1.f + x * x);
            default: return std::tanh (x + 0.2f) - std::tanh (0.2f);
        }
    }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        storeDry (b);
        juce::dsp::AudioBlock<float> block (b);
        auto up = os->processSamplesUp (block);
        const int m = (int) mode->load();
        const float g = dbToGain (sd.block (drive->load(), b.getNumSamples()) * 0.24f);   // 0..24 dB
        const float comp = 1.f / std::sqrt (g);
        const float tapeK = 1.f - std::exp (-juce::MathConstants<float>::twoPi * 14000.f / float (sr * 4));
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                float y = shape (m, d[i] * g) * comp;
                if (m == 2) y = tape[c] += tapeK * (y - tape[c]);
                d[i] = y;
            }
        }
        os->processSamplesDown (block);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float wet = sm (mix->load() / 100.f), og = so (dbToGain (outGain->load()));
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                const float x = b.getSample (c, i), y = x - dcX[c] + 0.9995f * dcY[c];
                dcX[c] = x; dcY[c] = y;
                b.setSample (c, i, (dry.getSample (c, i) * (1 - wet) + y * wet) * og);
            }
        }
    }
};

struct Exciter : Oversampled
{
    std::atomic<float> *amount, *mix, *color, *outGain;
    Smooth sa, so; Biquad pre, post;
    explicit Exciter (APVTS& p) : amount (raw (p, "exc_amount")), mix (raw (p, "exc_mix")), color (raw (p, "exc_color")), outGain (raw (p, "exc_out")) {}
    void prepare (double s, int ch) override { Oversampled::prepare (s, ch); sa.prepare (s); so.prepare (s); }
    void reset() override { Oversampled::reset(); pre.reset(); post.reset(); }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        storeDry (b);
        const float freqs[] { 3000.f, 5000.f, 8000.f };
        const auto hp = Coeffs::make (Coeffs::highPass, sr, freqs[(int) color->load()], 0.707f);
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, pre.process (hp, b.getSample (c, i), c));
        juce::dsp::AudioBlock<float> block (b);
        auto up = os->processSamplesUp (block);
        const float g = 1.f + amount->load() * 0.08f;
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i) d[i] = std::tanh (d[i] * g + 0.15f) - std::tanh (0.15f);
        }
        os->processSamplesDown (block);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float a = sa (amount->load() * mix->load() / 10000.f), og = so (dbToGain (outGain->load()));
            for (int c = 0; c < b.getNumChannels(); ++c)
                b.setSample (c, i, (dry.getSample (c, i) + 2.f * a * post.process (hp, b.getSample (c, i), c)) * og);
        }
    }
};

struct Distortion : Oversampled
{
    std::atomic<float> *drive, *tone, *mix, *outGain, *mode;
    Smooth sm, so; Biquad lp; float dcX[2] {}, dcY[2] {};
    explicit Distortion (APVTS& p) : drive (raw (p, "dist_drive")), tone (raw (p, "dist_tone")), mix (raw (p, "dist_mix")),
                                     outGain (raw (p, "dist_out")), mode (raw (p, "dist_mode")) {}
    void prepare (double s, int ch) override { Oversampled::prepare (s, ch); sm.prepare (s); so.prepare (s); }
    void reset() override { Oversampled::reset(); lp.reset(); for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0; }
    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        storeDry (b);
        juce::dsp::AudioBlock<float> block (b);
        auto up = os->processSamplesUp (block);
        const int m = (int) mode->load();
        const float g = dbToGain (drive->load() * 0.36f);      // 0..36 dB
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                const float x = d[i] * g;
                float y;
                if (m == 0)      y = std::tanh (x);
                else if (m == 1) y = juce::jlimit (-0.7f, 0.7f, x);
                else if (m == 2) y = x >= 0 ? 1.f - std::exp (-x) : -0.8f * (1.f - std::exp (1.25f * x));
                else             y = std::copysign (1.f - std::exp (-3.f * std::abs (x + 0.25f)), x + 0.25f) - 0.53f;
                d[i] = y * 0.6f;
            }
        }
        os->processSamplesDown (block);
        const auto c_lp = Coeffs::make (Coeffs::lowPass, sr, 1000.f * std::pow (16.f, tone->load() / 100.f), 0.707f);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float wet = sm (mix->load() / 100.f), og = so (dbToGain (outGain->load()));
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                const float x = b.getSample (c, i), y = x - dcX[c] + 0.9995f * dcY[c];
                dcX[c] = x; dcY[c] = y;
                b.setSample (c, i, (dry.getSample (c, i) * (1 - wet) + lp.process (c_lp, y, c) * wet) * og);
            }
        }
    }
};
} // namespace prx
