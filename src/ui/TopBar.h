#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

class TopBar : public juce::Component,
               private FD2Processor::Listener,
               private juce::Timer
{
public:
    void lookAndFeelChanged() override;
    explicit TopBar (FD2Processor&);
    ~TopBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

    std::function<void()> onMutate;
    std::function<void (juce::Component&)> onHelp;
    /** The Menu button: undo and redo, new, templates, patches, init patch, and what to show. */
    std::function<void (juce::Component&)> onMenu;

private:
    void documentChanged() override { refresh(); }
    void renderUpdated() override { repaint(); }
    void timerCallback() override { updateDroneLabel(); }
    void updateDroneLabel();
    juce::Rectangle<int> logoArea() const;

    FD2Processor& proc;

    juce::TextButton menuButton { "Menu" };
    juce::TextButton waveformButton { "Waveform" }, spectralButton { "Spectral" };
    juce::TextButton safeButton { "Safe output" };
    juce::TextButton hearButton { "Hear selection" };
    juce::TextButton helpButton { "?" };
    juce::TextButton droneButton { "Drone" };
    juce::TextButton mutateButton { "Mutate" };

    juce::Rectangle<int> readoutArea;
};

} // namespace fd2
