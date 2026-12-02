#pragma once

#include "core/Mutator.h"
#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace fd2
{

/**
    Shows a grid of variations of the formula (or of the selected part). Click one to hear it
    (keep playing notes); Keep commits it as one undoable edit, Cancel restores the original.

    - "Start from" chooses between changing your sound and building something new.
    - "Vary" chooses what may change: the wave's shape, how it changes across the wavetable, or anything.
    - "Where in the wavetable" is one distribution shared by every tile: mixed (each tile its own),
      start -> end, end -> start, or anchored at the frame you are on (around here, except here,
      from here on, up to here). Changing it, here or from a tile's menu, reshapes every tile.
    - "Mutate this one" breeds from the chosen tile; the trail of generations can be stepped back.

    Each tile shows the variation at the current frame over your sound (faint), and a strip showing
    where in the wavetable it differs from what it was made from. The overlay has its own frame slider
    because it covers the preview panel.
*/
class MutateOverlay : public juce::Component,
                      private FD2Processor::Listener,
                      private juce::Timer
{
public:
    void lookAndFeelChanged() override;
    explicit MutateOverlay (FD2Processor&);
    ~MutateOverlay() override;

    void open();
    void cancel();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    /** The distributions offered in the "Where in the wavetable" row (Mixed = each tile picks its own). */
    enum class Where { Mixed, Forward, Reverse, Around, Except, After, Before };

    /** For tests: choose a distribution as if its button were clicked. */
    void setWhere (Where w);
    /** For tests: the variations currently shown. */
    const std::vector<Variation>& shownVariations() const { return gen().variations; }
    /** For tests: audition tile `index`, as a click would. */
    void choose (int index);
    /** For tests: mutate the chosen tile again (one generation deeper). */
    void breedFromChosen();
    int generationCount() const { return (int) history.size(); }

private:
    /** One batch of variations, made from `baseTree` (the formula, or a chosen variation when breeding). */
    struct Generation
    {
        NodePtr baseTree;
        uint64_t scopeId = 0;                 // 0 = the whole tree, otherwise only this part was mutated
        std::vector<Variation> sources;       // as generated
        std::vector<Variation> variations;    // as shown (with the distribution applied)
        std::vector<float> basePreview;       // previewOf (baseTree): the ghost wave and the change strips
        int chosen = -1;
        juce::String label;                   // "Your sound", "#3", ...
    };

    class WhereButton;

    void documentChanged() override;
    void timerCallback() override;
    void generate();
    void keep (FD2Processor::AuditionUse use);
    void close();
    std::string documentSignature() const;
    void setFocus (MutateFocus f);
    void setFresh (bool f);
    void goBackTo (int generationIndex);
    void showTileMenu (int index);
    void applyDistribution (std::optional<SweepProfile> profile, bool announce);
    std::optional<SweepProfile> profileFor (Where w, double anchor) const;
    const Node* originalScope() const;
    void updateButtons();
    int tileAt (juce::Point<int> p) const;
    float currentFrame() const;
    float sliderFrame() const;
    juce::String baseName() const;
    juce::String whereExplanation() const;
    void paintTile (juce::Graphics&, int index, juce::Rectangle<int> area) const;

    Generation& gen() { return history.back(); }
    const Generation& gen() const { return history.back(); }

    FD2Processor& proc;
    std::vector<Generation> history { Generation {} };
    std::vector<juce::Rectangle<int>> tiles;
    bool scoped = false;
    int treeIndex = -1; // the tree being mutated: -1 = the formula you hear, otherwise a sketch
    uint32_t seed = 1;
    std::string baseFormula; // the document the variations were made from
    MutateFocus focus = MutateFocus::Shape;
    bool fresh = false;
    Where where = Where::Mixed;
    std::optional<SweepProfile> distribution; // the profile every tile uses (unset = Mixed)
    float lastFrame = -1.0f;
    int hoverTile = -1;
    float hoverFrame = -1.0f; // the frame under the mouse in a tile's change strip (-1 = none)

    juce::TextButton yoursButton { "Your sound" }, freshButton { "Something new" };
    juce::TextButton shapeButton { "Wave shape" }, motionButton { "Across the wavetable" }, anyButton { "Anything" };
    std::vector<std::unique_ptr<WhereButton>> whereButtons;
    juce::TextButton breedButton { "Mutate this one" }, keepButton { "Keep" }, sketchButton { "Keep as sketch" },
                     morphButton { "Morph to it" }, blendButton { "Blend with knob" };
    juce::TextButton againButton { "Try again" }, cancelButton { "Cancel" };
    juce::OwnedArray<juce::TextButton> crumbs;
    juce::Slider frameSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> frameAttachment;
    juce::Rectangle<int> titleArea, targetArea, startLabelArea, varyLabelArea, whereLabelArea, whereHintArea, frameLabelArea;
};

} // namespace fd2
