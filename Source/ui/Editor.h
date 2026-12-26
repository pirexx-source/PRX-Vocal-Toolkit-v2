#pragma once
#include "../PluginProcessor.h"

namespace prx
{
class Rack;
class Look;

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void resized() override;
private:
    std::unique_ptr<Look> look;
    std::unique_ptr<Rack> rack;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace prx
