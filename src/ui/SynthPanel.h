#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace fd2
{

/**
    Tabbed synth strip:
      0 = Synth (Amp env, Mod env, LFO, Frame mod, Output)
      1 = Voice (Unison, Voice/Tuning, Sub Osc, Filter)
      2 = FX    (Frame routes, Distortion, Chorus, Phaser, Delay, Reverb)

    Frame routes: drag a FRAME chip onto an FX or filter knob (or right-click the knob) so the frame
    position moves it. A routed knob shows an inner ring (how far frame 1 takes it) and a dot (where it is now).
*/
class SynthPanel : public juce::Component,
                   public juce::DragAndDropTarget,
                   private juce::Timer
{
public:
    explicit SynthPanel (FD2Processor&);
    ~SynthPanel() override;

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void showTab (int index) { setTab (index); }
    static int preferredHeight();

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    struct Knob;
    class KnobSlider;
    class ModChip;
    class FrameRoutesView;

    struct Group
    {
        int tab = 0;
        juce::String title;
        std::vector<Knob*> knobs;
        std::vector<juce::Component*> extras;
        int knobWidth = 58;
        int extraWidth = 0;
        int width = 0;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    void setTab (int index);
    bool isTabActive (int index) const noexcept;

    Knob* makeKnob (const char* paramId, const juce::String& label, const juce::String& tooltip);
    juce::ComboBox* makeCombo (const char* paramId, const juce::StringArray& items, const juce::String& tooltip);
    juce::ToggleButton* makeToggle (const char* paramId, const juce::String& text, const juce::String& tooltip);

    /** The visible, routable knob at a point (panel coordinates), or nullptr. */
    Knob* routableKnobAt (juce::Point<int> position) const;
    void showFrameMenu (Knob&);
    /** Shows each knob's frame route (ring and dot); repaints only what changed. */
    void updateFrameRoutes();

    FD2Processor& proc;
    int currentTab = 0;
    std::array<juce::Rectangle<int>, 3> tabRects {};
    std::array<bool, 3> lastTabDot {};
    int ticks = 0;
    Knob* dropKnob = nullptr;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<ModChip>> chips;
    std::unique_ptr<FrameRoutesView> routesView;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> toggleAttachments;
    std::vector<Group> groups;
};

} // namespace fd2
