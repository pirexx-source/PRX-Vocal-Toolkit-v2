#include "PluginProcessor.h"
#include "ui/Editor.h"

namespace prx
{
Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PRX", createLayout()),
      mic (apvts), gate (apvts), tune (apvts), eq (apvts), deesser (apvts), comp (apvts), sat (apvts),
      exciter (apvts), flanger (apvts), dist (apvts), fgate (apvts), reverb (apvts), delay (apvts)
{
    Module* mods[] { &mic, &gate, &tune, &eq, &deesser, &comp, &sat, &exciter, &flanger, &dist, &fgate, &reverb, &delay };
    for (int i = 0; i < numModules; ++i)
    {
        slots[(size_t) i].module = mods[i];
        slots[(size_t) i].bypass = apvts.getRawParameterValue (juce::String (moduleIds[i]) + "_bypass");
        order[(size_t) i] = i;
    }
    bypassAll = apvts.getRawParameterValue ("bypass_all");
    apvts.state.setProperty ("presetName", "Vocal Clean", nullptr);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (out == mono && in == mono) || (out == stereo && (in == mono || in == stereo));
}

void Processor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    const int ch = std::max (1, getTotalNumOutputChannels());
    int total = 0;
    for (auto& s : slots)
    {
        s.module->prepare (sr, ch);
        const int lat = s.module->latency();
        total += lat;
        s.dry.setSize (ch, 64);
        for (auto& l : s.comp) l.prepare (lat + 8);
        s.wet = (s.bypass->load() > 0.5f || bypassAll->load() > 0.5f) ? 0.f : 1.f;
        s.idle = false;
    }
    setLatencySamples (total);
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), ch = std::min (2, getTotalNumOutputChannels());
    if (getTotalNumInputChannels() == 1 && ch == 2) buffer.copyFrom (1, 0, buffer, 0, 0, total);

    Transport t; t.ppq = ppqNext;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = juce::jlimit (20.0, 400.0, *bpm);
            t.playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) t.ppq = *q; else t.playing = false;
        }

    const float fadeStep = 1.f / (0.01f * (float) sr);       // bypass con fundido de 10 ms
    float peak = 0; bool clipped = false;

    for (int start = 0; start < total; start += 64)
    {
        const int n = std::min (64, total - start);
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), ch, start, n);

        for (int idx : order)
        {
            auto& s = slots[(size_t) idx];
            const float goal = (s.bypass->load() > 0.5f || bypassAll->load() > 0.5f) ? 0.f : 1.f;
            const int lat = s.module->latency();

            for (int c = 0; c < ch; ++c)
                for (int i = 0; i < n; ++i)
                {
                    s.comp[c].push (chunk.getSample (c, i));
                    s.dry.setSample (c, i, s.comp[c].read ((float) lat + 1.f));
                }

            if (goal == 0.f && s.wet == 0.f)
            {
                for (int c = 0; c < ch; ++c) chunk.copyFrom (c, 0, s.dry, c, 0, n);
                s.module->meter = 0; s.idle = true;
            }
            else
            {
                if (s.idle) { s.module->reset(); s.idle = false; }
                s.module->process (chunk, t);
                if (goal < 1.f || s.wet < 1.f)
                    for (int i = 0; i < n; ++i)
                    {
                        s.wet = goal > s.wet ? std::min (goal, s.wet + fadeStep) : std::max (goal, s.wet - fadeStep);
                        for (int c = 0; c < ch; ++c)
                            chunk.setSample (c, i, s.dry.getSample (c, i) + s.wet * (chunk.getSample (c, i) - s.dry.getSample (c, i)));
                    }
            }
            if (idx == 0)
            {
                const float m = chunk.getMagnitude (0, n);
                peak = std::max (peak, m); clipped = clipped || m >= 1.f;
            }
        }
        if (t.playing) t.ppq += n * t.bpm / 60.0 / sr;
    }
    ppqNext = t.ppq;

    mic.levelDb.store (std::max (gainToDb (peak), mic.levelDb.load() - 30.f * (float) total / (float) sr));
    if (clipped) mic.clip = true;

    int p = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < total; ++i, p = (p + 1) % scopeSize)
        scope[(size_t) p].store (buffer.getSample (0, i), std::memory_order_relaxed);
    scopePos.store (p, std::memory_order_relaxed);
}

void Processor::resetParameters()
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (r->getParameterID() != "bypass_all")
                r->setValueNotifyingHost (r->getDefaultValue());
}

void Processor::loadFactory (int index)
{
    const auto& list = factoryPresets();
    const auto& preset = list[(size_t) juce::jlimit (0, (int) list.size() - 1, index)];
    resetParameters();
    for (const auto& v : preset.values)
        if (auto* p = apvts.getParameter (v.id))
            p->setValueNotifyingHost (p->convertTo0to1 (v.v));
    apvts.state.setProperty ("presetName", juce::String (preset.name), nullptr);
}

void Processor::initialise() { resetParameters(); apvts.state.setProperty ("presetName", "Init", nullptr); }

juce::File Processor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("PRX Vocal Toolkit").getChildFile ("Presets");
}

bool Processor::savePreset (const juce::File& file)
{
    apvts.state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
    auto xml = apvts.copyState().createXml();
    return xml != nullptr && file.getParentDirectory().createDirectory().wasOk() && xml->writeTo (file);
}

bool Processor::applyState (const juce::ValueTree& tree)
{
    if (! tree.isValid() || ! tree.hasType (apvts.state.getType())) return false;
    apvts.replaceState (tree);
    return true;
}

bool Processor::loadPreset (const juce::File& file)
{
    auto xml = juce::parseXML (file);
    return xml != nullptr && applyState (juce::ValueTree::fromXml (*xml));
}

void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) applyState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
} // namespace prx

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new prx::Processor(); }
