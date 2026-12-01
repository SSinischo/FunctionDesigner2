#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

/** Knobs for the user's parameters. Each one is bound to a host-automatable slot. */
class ParamPanel : public juce::Component,
                   private FD2Processor::Listener
{
public:
    explicit ParamPanel (FD2Processor&);
    ~ParamPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Knob;

    void documentChanged() override;

    FD2Processor& proc;
    juce::TextButton addButton { "+ New" };
    juce::OwnedArray<Knob> knobs;
    std::vector<int> shownSlots;
};

} // namespace fd2
