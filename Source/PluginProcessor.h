#pragma once
#include "dsp/Dynamics.h"
#include "dsp/VoxTune.h"
#include "dsp/Color.h"
#include "dsp/Time.h"
#include "Presets.h"

namespace prx
{
class Processor : public juce::AudioProcessor
{
public:
    Processor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PRX Vocal Toolkit"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass_all"); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Presets (solo desde el hilo de mensajes)
    void loadFactory (int index);
    void initialise();
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    static juce::File userPresetFolder();
    juce::String presetName() const { return apvts.state.getProperty ("presetName", "Vocal Clean").toString(); }

    APVTS apvts;

    MicGain mic; Gate gate; VoxTune tune; Eq eq; DeEsser deesser; Multiband comp; Saturator sat;
    Exciter exciter; Flanger flanger; Distortion dist; FilterGate fgate; Reverb reverb; Delay delay;

    static constexpr int scopeSize = 2048;
    std::array<std::atomic<float>, scopeSize> scope {};
    std::atomic<int> scopePos { 0 };

private:
    void resetParameters();
    bool applyState (const juce::ValueTree&);

    struct Slot
    {
        Module* module = nullptr; std::atomic<float>* bypass = nullptr;
        juce::AudioBuffer<float> dry; Line comp[2]; float wet = 1.f; bool idle = false;
    };
    std::array<Slot, numModules> slots;
    std::array<int, numModules> order {};     // preparado para reordenar módulos
    std::atomic<float>* bypassAll = nullptr;
    double sr = 44100, ppqNext = 0;
};
} // namespace prx
