#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fd2
{

/**
    The harmonic editor strips above the wave view (as in Serum's FFT area). There are two:

    - Levels: the level of each harmonic.
    - Phases: the phase of each harmonic (0 to 360 degrees). This strip can be folded away
      (click its title) and resized with the splitter under it.

    Each has two looks:

    - Derived (green): what the selected node's formula produces at the current frame,
      following the frame slider and the playing note's frame modulation.
    - Drawn (orange): when a 'drawn' node is selected, that node's own drawing, which you edit by
      dragging. Every drawn node has its own levels and phases, shared by every frame.

    Clicking while no drawn node is selected offers Copy Harmonics (a new drawn node holding the shown
    harmonics) or Draw New (an empty one); either is added ('+ drawn') and selected.
    Right-click for Serum's harmonic editor commands (clear, generate saw, randomize, shift octave, ...)
    and drawing options (even/odd harmonics only, snap to quarters, scale by harmonic).
*/
class HarmonicsView : public juce::Component,
                      public juce::SettableTooltipClient,
                      private FD2Processor::Listener,
                      private juce::Timer
{
public:
    HarmonicsView (FD2Processor&, HarmonicChannel channel = HarmonicChannel::Levels);
    ~HarmonicsView() override;

    /** The phase strip folds away to a title bar this tall. */
    static constexpr int kCollapsedHeight = 22;
    static int collapsedHeight();

    bool isPhaseView() const noexcept { return channel == HarmonicChannel::Phases; }
    bool isCollapsed() const noexcept { return isPhaseView() && proc.uiPhaseCollapsed.load(); }
    void setCollapsed (bool shouldCollapse);
    /** Called after the phase strip is folded or unfolded, so the editor can lay itself out again. */
    std::function<void()> onCollapsedChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void renderUpdated() override { repaint(); }
    void documentChanged() override { repaint(); }
    void timerCallback() override;
    float displayPosition() const;
    void paintCollapsed (juce::Graphics&);
    void paintTitle (juce::Graphics&, juce::Rectangle<int>& labels);
    void paintGrid (juce::Graphics&);
    void paintDerived (juce::Graphics&, float position);
    void paintDrawn (juce::Graphics&, const Node& drawnNode);
    void showMenu (int bar);
    void showNewMenu();
    /** The harmonic under the mouse: its column lit, and its number and value in a tag under it. */
    void paintHover (juce::Graphics&);
    void setHoverBar (int bar);

    void drawAt (juce::Point<int> p);
    bool canDrawBar (int bar) const noexcept;
    float storedValue (int bar, float shown) const noexcept;
    float shownValue (int bar, float stored) const noexcept;
    int barAt (int x) const;
    float valueAt (int y) const;

    FD2Processor& proc;
    const HarmonicChannel channel;
    juce::Rectangle<int> barsArea, labelArea, titleArea;
    int shownFrame = -1;
    static constexpr int kBars = kDrawnHarmonics;
    bool drawing = false;
    int lastBar = -1;
    float lastValue = 0.0f;
    int hoverBar = -1;               // the harmonic under the mouse (0-based), or -1
    juce::String hoverValue;         // its value, as the last paint showed it ("-12 dB", "90 deg")

    // Drawing options from the right-click menu (as in Serum).
    bool evenOnly = false, oddOnly = false, snapQuarters = false, scaleByHarmonic = false;
};

} // namespace fd2
