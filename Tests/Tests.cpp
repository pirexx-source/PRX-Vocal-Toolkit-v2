#include "../Source/PluginProcessor.h"
#include "../Source/ui/Editor.h"
#include <iostream>

using namespace prx;
static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FALLA ") << what << std::endl;
    if (! ok) ++failures;
}
static void set (Processor& p, const juce::String& id, float v)
{
    auto* r = p.apvts.getParameter (id); r->setValueNotifyingHost (r->convertTo0to1 (v));
}
static float get (Processor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }

// Voz sintética: fundamental + armónicos
static juce::AudioBuffer<float> voice (double sr, int ch, double hz, double secs)
{
    juce::AudioBuffer<float> b (ch, int (sr * secs));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        double v = 0;
        for (int h = 1; h <= 12; ++h) v += std::sin (juce::MathConstants<double>::twoPi * hz * h * i / sr) / h;
        for (int c = 0; c < ch; ++c) b.setSample (c, i, float (0.15 * v));
    }
    return b;
}
static juce::AudioBuffer<float> render (Processor& p, juce::AudioBuffer<float> b, double sr, int block = 480)
{
    p.setPlayConfigDetails (b.getNumChannels(), b.getNumChannels(), sr, block);
    p.prepareToPlay (sr, block);
    juce::MidiBuffer m;
    for (int s = 0; s < b.getNumSamples(); s += block)
    {
        juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), b.getNumChannels(), s, std::min (block, b.getNumSamples() - s));
        p.processBlock (part, m);
    }
    return b;
}
static float peakOf (const juce::AudioBuffer<float>& b)
{
    float m = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (c, i);
            if (! std::isfinite (v)) return 1.0e9f;
            m = std::max (m, std::abs (v));
        }
    return m;
}
static double pitchOf (const juce::AudioBuffer<float>& b, double sr)
{
    const int start = b.getNumSamples() / 2, W = int (sr * 0.3);
    const auto* d = b.getReadPointer (0) + start;
    auto corr = [&] (int lag) { double a = 0, e1 = 0, e2 = 0; for (int i = 0; i < W; ++i) { a += d[i] * d[i + lag]; e1 += d[i] * d[i]; e2 += d[i + lag] * d[i + lag]; } return a / std::sqrt (e1 * e2 + 1e-12); };
    int best = 0; double bv = -1;
    for (int l = int (sr / 330); l < int (sr / 160); ++l) if (double v = corr (l); v > bv) { bv = v; best = l; }
    const double a = corr (best - 1), c = corr (best + 1);
    return sr / (best + 0.5 * (a - c) / (a - 2 * bv + c));
}
static void onlyModule (Processor& p, const char* id)
{
    p.initialise();
    for (auto* m : moduleIds) set (p, juce::String (m) + "_bypass", juce::String (m) == id ? 0.f : 1.f);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    Processor p;

    std::cout << "Presets, frecuencias de muestreo, mono y estereo" << std::endl;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int ch : { 1, 2 })
        {
            bool ok = true; float worst = 0;
            for (int i = 0; i < (int) factoryPresets().size(); ++i)
            {
                p.loadFactory (i);
                const float pk = peakOf (render (p, voice (sr, ch, 205, 0.6), sr, i % 2 ? 1024 : 63));
                worst = std::max (worst, pk);
                ok = ok && pk > 0.01f && pk < 4.f;
            }
            check (ok, juce::String (sr) + " Hz, " + juce::String (ch) + " canal(es), pico max " + juce::String (worst, 2));
        }

    std::cout << "Vox-Tune" << std::endl;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        onlyModule (p, "tune");
        set (p, "tune_scale", 0); set (p, "tune_amount", 100); set (p, "tune_human", 0); set (p, "tune_speed", 0);
        for (double in : { 226.0, 214.0, 253.0 })   // A3 desafinada arriba/abajo y B3
        {
            const double want = in > 240 ? 246.94 : 220.0;
            const double out = pitchOf (render (p, voice (sr, 1, in, 2.0), sr), sr);
            const double cents = 1200 * std::log2 (out / want);
            check (std::abs (cents) < 10, juce::String (sr) + ": " + juce::String (in) + " Hz -> " + juce::String (out, 2) + " Hz (" + juce::String (cents, 1) + " cents)");
        }
    }

    std::cout << "Bypass" << std::endl;
    {
        p.loadFactory (11); set (p, "bypass_all", 1);
        auto src = voice (48000, 2, 205, 0.5), out = render (p, src, 48000);
        const int lat = p.getLatencySamples();
        float err = 0;
        for (int i = lat; i < src.getNumSamples(); ++i) err = std::max (err, std::abs (out.getSample (0, i) - src.getSample (0, i - lat)));
        check (err < 1.0e-6f, "BYPASS ALL devuelve la entrada intacta (latencia " + juce::String (lat) + " muestras)");
        set (p, "bypass_all", 0);
        check (std::abs (get (p, "dly_mix") - 30.f) < 0.01f, "BYPASS ALL no modifica ajustes");
    }
    for (auto* id : moduleIds)
    {
        onlyModule (p, id);
        set (p, "mic_gain", 6); set (p, "gate_thresh", -5); set (p, "deess_thresh", -60); set (p, "deess_freq", 2000);
        set (p, "tune_speed", 0); set (p, "tune_amount", 100);
        auto src = voice (48000, 2, 226, 1.0), active = render (p, src, 48000);
        set (p, juce::String (id) + "_bypass", 1);
        auto off = render (p, src, 48000);
        float diff = 0;
        for (int i = 0; i < src.getNumSamples(); ++i) diff = std::max (diff, std::abs (active.getSample (0, i) - off.getSample (0, i)));
        check (diff > 0.005f, juce::String (id) + " procesa audio y su bypass lo anula (dif " + juce::String (diff, 3) + ")");
    }

    std::cout << "Filtros" << std::endl;
    onlyModule (p, "eq");
    set (p, "eq_hpf", 400); set (p, "eq_mid_gain", 0);
    float previous = 1;
    for (int slope = 0; slope < 4; ++slope)
    {
        set (p, "eq_hpf_slope", (float) slope);
        auto out = render (p, voice (48000, 1, 100, 1.0), 48000);
        const float rms = out.getRMSLevel (0, 24000, 24000);
        check (rms < previous, "HPF " + juce::String (12 * (slope + 1)) + " dB/oct, RMS " + juce::String (rms, 5));
        previous = rms;
    }

    std::cout << "Estado y presets" << std::endl;
    {
        p.loadFactory (6); set (p, "rev_mix", 77);
        juce::MemoryBlock state; p.getStateInformation (state);
        Processor q; q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (get (q, "rev_mix") - 77) < 0.01f && q.presetName() == "Vocal Trap", "el estado del DAW se recupera");
        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("prueba.prxpreset");
        check (p.savePreset (f), "guardar preset");
        p.initialise();
        check (p.loadPreset (f) && std::abs (get (p, "rev_mix") - 77) < 0.01f, "cargar preset");
        f.replaceWithText ("basura");
        check (! p.loadPreset (f), "un archivo invalido se rechaza");
        f.deleteFile();
    }

    std::cout << "Automatizacion durante el audio (parametros aleatorios)" << std::endl;
    {
        juce::Random r (7);
        p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256);
        auto src = voice (48000, 2, 190, 6.0);
        juce::MidiBuffer m; bool ok = true;
        for (int s = 0; s + 256 <= src.getNumSamples(); s += 256)
        {
            for (int k = 0; k < 4; ++k) p.getParameters()[r.nextInt (p.getParameters().size())]->setValueNotifyingHost (r.nextFloat());
            juce::AudioBuffer<float> part (src.getArrayOfWritePointers(), 2, s, 256);
            const auto t0 = peakOf (part); juce::ignoreUnused (t0);
            p.processBlock (part, m);
            ok = ok && peakOf (part) < 1.0e4f;
        }
        check (ok, "sin NaN ni inestabilidad");
    }
    {
        p.loadFactory (0);
        auto src = voice (48000, 2, 205, 10.0);
        const auto t = juce::Time::getMillisecondCounterHiRes();
        render (p, src, 48000, 256);
        std::cout << "  CPU (un nucleo de este servidor): " << (juce::Time::getMillisecondCounterHiRes() - t) / 100.0 << " %" << std::endl;
    }

    if (argc > 1)
    {
        p.loadFactory (0);
        p.setPlayConfigDetails (2, 2, 48000, 480); p.prepareToPlay (48000, 480);
        auto src = voice (48000, 2, 226, 1.0); juce::MidiBuffer m;
        for (int s = 0; s < src.getNumSamples(); s += 480) { juce::AudioBuffer<float> part (src.getArrayOfWritePointers(), 2, s, 480); p.processBlock (part, m); }
        p.mic.clip = false;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        juce::Thread::sleep (100); juce::Timer::callPendingTimersSynchronously();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File out (argv[1]); out.deleteFile();
        juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    std::cout << (failures == 0 ? "TODO OK" : "HAY FALLOS: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
