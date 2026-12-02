#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

/**
    Explains the selected node in plain language: what it does to the sound, its inputs and their
    defaults, and for sound blocks the math inside. Offers the actions that apply to it.
*/
class Inspector : public juce::Component,
                  private FD2Processor::Listener
{
public:
    explicit Inspector (FD2Processor&);
    ~Inspector() override;

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void documentChanged() override;
    void updateButtons();

    float scrollY = 0.0f;
    uint64_t shownId = 0;

    FD2Processor& proc;
    juce::TextButton openButton { "Open block" };
    juce::TextButton bypassButton { "Bypass" };
    juce::TextButton unwrapButton { "Unwrap" };
    juce::TextButton paramButton { "Make parameter" };
    juce::TextButton saveButton { "Save..." };
    juce::TextButton reimportButton { "Re-import" };
    void showReimportMenu();
    juce::TextLayout layout;
    juce::Rectangle<int> textArea;
};

} // namespace fd2
