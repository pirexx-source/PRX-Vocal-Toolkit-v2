#pragma once
#include <juce_dsp/juce_dsp.h>
#include "../Params.h"

namespace prx
{
struct Transport { double bpm = 120.0, ppq = 0.0; bool playing = false; };

/** Base de todos los módulos. process() recibe bloques de 64 muestras como máximo. */
struct Module
{
    virtual ~Module() = default;
    virtual void prepare (double sampleRate, int channels) = 0;
    virtual void reset() = 0;
    virtual void process (juce::AudioBuffer<float>&, const Transport&) = 0;
    virtual int latency() const { return 0; }
    std::atomic<float> meter { 0.f };          // reducción de ganancia en dB, para la GUI
protected:
    static std::atomic<float>* raw (APVTS& s, const juce::String& id)
    {
        auto* p = s.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    }
};

inline float dbToGain (float db) { return std::pow (10.f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.f * std::log10 (std::max (g, 1.0e-6f)); }
inline float timeCoeff (float ms, double sr) { return std::exp (-1.f / (0.001f * std::max (ms, 0.01f) * (float) sr)); }

/** Suavizado exponencial de un parámetro (evita clicks). */
struct Smooth
{
    float z = 0.f, a = 0.f; bool first = true;
    void prepare (double sr, float ms = 20.f) { a = timeCoeff (ms, sr); first = true; }
    float operator() (float target)
    {
        if (first) { z = target; first = false; }
        return z = target + a * (z - target);
    }
    float block (float target, int n)          // avanza n muestras de una vez
    {
        if (first) { z = target; first = false; }
        return z = target + std::pow (a, (float) n) * (z - target);
    }
};

/** Biquad RBJ sin reservas de memoria. */
struct Coeffs
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    enum Type { lowPass, highPass, bandPass, peak };
    static Coeffs make (Type type, double sr, float freq, float q, float gainDb = 0.f)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.49, (double) freq) / sr;
        const double cs = std::cos (w), al = std::sin (w) / (2.0 * q), A = std::pow (10.0, gainDb / 40.0);
        double b0, b1, b2, a0 = 1 + al, a1 = -2 * cs, a2 = 1 - al;
        switch (type)
        {
            case lowPass:  b1 = 1 - cs;    b0 = b2 = b1 / 2; break;
            case highPass: b1 = -(1 + cs); b0 = b2 = (1 + cs) / 2; break;
            case bandPass: b0 = al; b1 = 0; b2 = -al; break;
            default:       b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A; a0 = 1 + al / A; a2 = 1 - al / A; break;
        }
        return { float (b0 / a0), float (b1 / a0), float (b2 / a0), float (a1 / a0), float (a2 / a0) };
    }
    float magnitude (double sr, double freq) const
    {
        const double w = juce::MathConstants<double>::twoPi * freq / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return (float) std::abs (((double) b0 + (double) b1 * z1 + (double) b2 * z2) / (1.0 + (double) a1 * z1 + (double) a2 * z2));
    }
};

struct Biquad
{
    float s1[2] {}, s2[2] {};
    void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
    float process (const Coeffs& c, float x, int ch)
    {
        const float y = c.b0 * x + s1[ch];
        s1[ch] = c.b1 * x - c.a1 * y + s2[ch];
        s2[ch] = c.b2 * x - c.a2 * y;
        return y;
    }
};

/** Línea de retardo con lectura fraccional. */
struct Line
{
    std::vector<float> d; int w = 0, mask = 0;
    void prepare (int maxSamples)
    {
        const int n = juce::nextPowerOfTwo (maxSamples + 4);
        d.assign ((size_t) n, 0.f); mask = n - 1; w = 0;
    }
    void reset() { std::fill (d.begin(), d.end(), 0.f); }
    void push (float x) { d[(size_t) w] = x; w = (w + 1) & mask; }
    float read (float delay) const              // delay >= 1
    {
        const int i = (int) delay; const float fr = delay - (float) i;
        const float a = d[(size_t) ((w - i) & mask)], b = d[(size_t) ((w - i - 1) & mask)];
        return a + fr * (b - a);
    }
};
} // namespace prx
