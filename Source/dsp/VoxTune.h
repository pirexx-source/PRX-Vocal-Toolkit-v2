#pragma once
#include "Common.h"

namespace prx
{
/** Afinador monofónico: detección de F0 con YIN y corrección TD-PSOLA. */
struct VoxTune : Module
{
    static constexpr int size = 1 << 15, mask = size - 1, hop = 256;
    std::atomic<float> *key, *scale, *amount, *human, *vibrato, *speed, *note[12];

    double sr = 44100;
    int minP = 44, maxP = 551, lat = 1515, sinceDetect = 0;
    long long n = 0;                       // muestras recibidas
    std::vector<float> mono, in[2], out[2], wsum, frame, diff;
    double synth = 0, mark = 0;
    float period = 256, ratio = 1, corr = 0, lfo = 0, lastPeriod = 256;
    bool voiced = false;
    int target = -1; float noteAge = 0;
    std::atomic<float> detectedHz { 0.f };

    explicit VoxTune (APVTS& p) : key (raw (p, "tune_key")), scale (raw (p, "tune_scale")), amount (raw (p, "tune_amount")),
        human (raw (p, "tune_human")), vibrato (raw (p, "tune_vibrato")), speed (raw (p, "tune_speed"))
    {
        for (int i = 0; i < 12; ++i) note[i] = raw (p, "tune_note" + juce::String (i));
    }
    int latency() const override { return lat; }

    void prepare (double s, int) override
    {
        sr = s;
        minP = int (sr / 1000.0); maxP = int (sr / 80.0);        // 80 Hz a 1 kHz
        lat = maxP * 11 / 4;
        jassert (maxP * 6 < size);
        mono.assign (size, 0.f); wsum.assign (size, 0.f);
        for (int c = 0; c < 2; ++c) { in[c].assign (size, 0.f); out[c].assign (size, 0.f); }
        frame.assign ((size_t) maxP * 2, 0.f); diff.assign ((size_t) maxP + 1, 0.f);
        reset();
    }
    void reset() override
    {
        std::fill (mono.begin(), mono.end(), 0.f); std::fill (wsum.begin(), wsum.end(), 0.f);
        for (int c = 0; c < 2; ++c) { std::fill (in[c].begin(), in[c].end(), 0.f); std::fill (out[c].begin(), out[c].end(), 0.f); }
        n = 0; synth = mark = 0; period = lastPeriod = 256; ratio = 1; corr = 0; voiced = false; target = -1; noteAge = 0; sinceDetect = 0;
    }

    bool allowed (int midi) const
    {
        static constexpr bool major[12] { 1,0,1,0,1,1,0,1,0,1,0,1 }, minor[12] { 1,0,1,1,0,1,0,1,1,0,1,0 };
        const int sc = (int) scale->load(), pc = ((midi % 12) + 12) % 12, rel = (pc - (int) key->load() + 12) % 12;
        if (sc == 0) return major[rel];
        if (sc == 1) return minor[rel];
        if (sc == 3) return note[pc]->load() > 0.5f;
        return true;
    }

    void detect()
    {
        const int W = maxP;
        float energy = 0;
        for (int i = 0; i < 2 * W; ++i) { frame[(size_t) i] = mono[(size_t) ((n - 2 * W + i) & mask)]; energy += frame[(size_t) i] * frame[(size_t) i]; }
        voiced = false;
        if (energy / (2.f * W) < 1.0e-6f) { detectedHz = 0; return; }

        float running = 0; diff[0] = 1;
        int best = -1;
        for (int tau = 1; tau <= maxP; ++tau)
        {
            float d = 0;
            for (int i = 0; i < W; ++i) { const float e = frame[(size_t) i] - frame[(size_t) (i + tau)]; d += e * e; }
            running += d;
            diff[(size_t) tau] = running > 0 ? d * (float) tau / running : 1.f;
            if (tau > minP + 1 && diff[(size_t) tau - 1] < 0.15f && diff[(size_t) tau] >= diff[(size_t) tau - 1]) { best = tau - 1; break; }
        }
        if (best < 0) { detectedHz = 0; return; }

        const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const float den = a - 2 * b + c;
        period = (float) best + (std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.f);
        voiced = true;
        detectedHz = (float) sr / period;
    }

    void updateCorrection (int samples)
    {
        const float dt = (float) samples / (float) sr;
        float wanted = 0;
        if (voiced)
        {
            const float midi = 69.f + 12.f * std::log2 ((float) sr / period / 440.f);
            int nearest = -1; float dist = 1000;
            for (int m = (int) midi - 6; m <= (int) midi + 7; ++m)
                if (allowed (m) && std::abs ((float) m - midi) < dist) { dist = std::abs ((float) m - midi); nearest = m; }

            // histéresis: no saltar de nota por una diferencia mínima
            if (nearest >= 0 && (target < 0 || ! allowed (target) || std::abs ((float) target - midi) > dist + 0.2f))
            { target = nearest; noteAge = 0; }
            noteAge += dt;
            if (target >= 0) wanted = ((float) target - midi) * amount->load() / 100.f;
        }
        else { target = -1; noteAge = 0; }

        // Humanizer: en notas sostenidas la corrección se vuelve más lenta
        const float sustain = juce::jlimit (0.f, 1.f, (noteAge - 0.1f) / 0.3f);
        const float tau = 0.001f * speed->load() + 0.35f * sustain * human->load() / 100.f;
        const float k = tau > 0.0005f ? std::exp (-dt / tau) : 0.f;
        corr = wanted + k * (corr - wanted);

        lfo = std::fmod (lfo + dt * 5.5f * juce::MathConstants<float>::twoPi, juce::MathConstants<float>::twoPi);
        const float vib = voiced ? 0.5f * vibrato->load() / 100.f * sustain * std::sin (lfo) : 0.f;
        ratio = juce::jlimit (0.5f, 2.f, std::pow (2.f, (corr + vib) / 12.f));
    }

    void grain (int channels)
    {
        const float P = voiced ? period : lastPeriod;
        if (voiced) lastPeriod = period;
        const float r = voiced ? ratio : 1.f;
        const int half = juce::jlimit (minP, maxP, juce::roundToInt (P));

        if (! voiced) mark = synth;                      // sin tono: la señal pasa intacta
        else
        {
            if (std::abs (mark - synth) > 2.0 * half) mark = synth;
            while (mark + half * 0.5 < synth)
            {
                const long long prev = (long long) mark, guess = prev + half;
                const int range = half / 8;
                float bestScore = -1.0e30f; int bestOff = 0;
                for (int off = -range; off <= range; ++off)
                {
                    float score = 0;
                    for (int k = -half / 2; k < half / 2; k += 3)
                        score += mono[(size_t) ((guess + off + k) & mask)] * mono[(size_t) ((prev + k) & mask)];
                    if (score > bestScore) { bestScore = score; bestOff = off; }
                }
                mark = (double) (guess + bestOff);
            }
        }

        const long long a = (long long) std::llround (mark), s = (long long) std::llround (synth);
        for (int k = -half; k < half; ++k)
        {
            const float w = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) k / (float) half);
            const auto src = (size_t) ((a + k) & mask), dst = (size_t) ((s + k) & mask);
            for (int c = 0; c < channels; ++c) out[c][dst] += in[c][src] * w;
            wsum[dst] += w;
        }
        synth += (double) ((float) half / r);
    }

    void process (juce::AudioBuffer<float>& b, const Transport&) override
    {
        const int ch = b.getNumChannels();
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float m = 0;
            for (int c = 0; c < ch; ++c) { const float x = b.getSample (c, i); in[c][(size_t) (n & mask)] = x; m += x; }
            mono[(size_t) (n & mask)] = m / (float) ch;
            ++n;

            if (++sinceDetect >= hop) { sinceDetect = 0; detect(); updateCorrection (hop); }

            const int half = juce::jlimit (minP, maxP, juce::roundToInt (voiced ? period : lastPeriod));
            while (synth + half * 1.625 < (double) n) grain (ch);

            const long long r = n - 1 - lat;
            const auto idx = (size_t) (r & mask);
            const float norm = 1.f / std::max (wsum[idx], 0.35f);
            for (int c = 0; c < ch; ++c)
            {
                b.setSample (c, i, r >= 0 ? out[c][idx] * norm : 0.f);
                out[c][idx] = 0;
            }
            wsum[idx] = 0;
        }
    }
};
} // namespace prx
