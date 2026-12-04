#pragma once

#include "core/Edits.h"
#include "plugin/PluginProcessor.h"
#include "ui/FormulaAutocomplete.h"
#include "ui/LayersView.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

/**
    The formula as an outline tree.

    - One row per function/operator; numbers, variables, parameters and empty slots that are the
      only inputs of a node are shown inline as chips on their parent's row.
    - Function inputs are labelled with their names; empty inputs show the default they fall back to.
    - Drop rules: a function wraps the node it lands on; a value replaces it (Alt flips this).
      Dropping one node on another swaps them (Ctrl copies instead); onto an empty slot it moves.
    - Drag a number up or down to change it: 1 every few pixels, or 0.01 a pixel with Shift.
      A sideways drag moves it like any other node.
    - Click a palette block to apply it to the selection with the same rules.
    - Click "New sketch" (or below it) to paste into a new sketch. Only the tree de-selects: the node
      selected before stays the document's selection, so it is still what plays and shows elsewhere.
*/
class TreeEditor : public juce::Component,
                   public juce::DragAndDropTarget,
                   public juce::TooltipClient,
                   private FD2Processor::Listener
{
public:
    explicit TreeEditor (FD2Processor&);
    ~TreeEditor() override;

    void setShowThumbnails (bool on);
    bool getShowThumbnails() const noexcept { return showThumbnails; }
    /** Width to lay out to, and the minimum height (so the empty area below the rows still accepts drops). */
    void setAvailableSize (int width, int minimumHeight);

    std::function<void (juce::juce_wchar)> onTypeToInsert;
    std::function<void()> onMutate;
    /** Show the Layers view (e.g. after double-clicking a curve). */
    std::function<void()> onShowLayers;
    /** Show the Layers view and its "+ Layer" menu, for a layer around this node. */
    std::function<void (uint64_t)> onAddLayerTo;

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    juce::String getTooltip() override;

    void showContextMenu (uint64_t id);
    void startInlineEdit (uint64_t id);

private:
    struct Chip
    {
        uint64_t id = 0;
        juce::String slotLabel, text;
        juce::Colour colour;
        bool empty = false;
        bool curve = false; // drawn as a small picture of the curve instead of text
        juce::Rectangle<int> bounds;
    };

    struct Row
    {
        enum class Type { Node, Header, NewSketch };
        Type type = Type::Node;
        int tree = -1;           // -1 = the output formula, otherwise the sketch index
        uint64_t id = 0;
        int depth = 0;
        juce::String slotLabel, title, subtitle;
        juce::Colour colour;
        bool expandable = false, collapsed = false, bypassed = false, empty = false, block = false;
        std::vector<Chip> chips;
        juce::Rectangle<int> bounds, toggleBounds, titleBounds;
    };

    void documentChanged() override;
    void renderUpdated() override;

    void rebuild();
    void addHeader (int tree, uint64_t rootId);
    const Row* rowAt (juce::Point<int> p) const;
    void showNodeDropMenu (uint64_t source, uint64_t target);
    void addRows (const Node& node, int depth, const juce::String& slotLabel);
    uint64_t idAt (juce::Point<int> p, bool* onToggle = nullptr) const;
    juce::Rectangle<int> boundsFor (uint64_t id) const;
    void scrollToSelection();
    void moveSelection (int delta);
    void setNewSketchSelected (bool on);
    void showNewSketchMenu();
    void updateDragHover (const SourceDetails&);
    juce::String describeDrop (const SourceDetails&, uint64_t target) const;

    void copySelection();
    void pasteOverSelection();
    void commitInlineEdit();
    void cancelInlineEdit();

    FD2Processor& proc;
    std::vector<Row> rows;
    std::vector<uint64_t> order;
    bool showThumbnails = false;
    int availableWidth = 600;
    int minimumHeight = 200;
    uint64_t lastSelection = 0;
    bool newSketchSelected = false; // in place of the selected node: Ctrl+V pastes into a new sketch

    uint64_t mouseDownId = 0;
    bool dragStarted = false;

    // Dragging a number up or down changes it (Shift: by 0.01 a pixel).
    /** The number (or empty slot with a numeric default) whose value is under `p` (its chip, or its row's title), else 0. */
    uint64_t numberValueAt (juce::Point<int> p) const;
    void updateNumberDrag (const juce::MouseEvent&);
    uint64_t numberDownId = 0;   // pressed on a number: a vertical drag changes it
    bool numberDragging = false, numberDragFine = false;
    double numberDragAnchor = 0.0;
    int numberDragAnchorY = 0;
    static constexpr int kPixelsPerStep = 6;
    uint64_t hoverId = 0;

    uint64_t dropTargetId = 0;
    juce::String dropHint;
    juce::Point<int> dropPos;

    std::unique_ptr<juce::TextEditor> inlineEditor;
    std::unique_ptr<FormulaAutocomplete> inlineAutocomplete; // for the inline editor; goes first
    uint64_t editingId = 0;

    static constexpr int kRowHeight = 30;
    static int rowHeight();
    static constexpr uint64_t kNewSketchId = ~(uint64_t) 0 - 1; // the "start a sketch" drop zone
};

/**
    The middle panel: the formula tree or the Layers view (tabs), with quick insert (with suggestions),
    a thumbnails toggle and a Mutate button.
*/
class TreePanel : public juce::Component,
                  private juce::TextEditor::Listener,
                  private juce::KeyListener
{
public:
    explicit TreePanel (FD2Processor&);
    ~TreePanel() override;

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onMutate;

    /** 0 = the formula tree, 1 = the Layers view (kept with the project). */
    void showTab (int tab);
    int currentTab() const noexcept { return tab; }
    LayersView& layersView() noexcept { return layers; }

private:
    class Suggestions;

    void textEditorTextChanged (juce::TextEditor&) override;
    void textEditorReturnKeyPressed (juce::TextEditor&) override;
    void textEditorEscapeKeyPressed (juce::TextEditor&) override;
    void textEditorFocusLost (juce::TextEditor&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    using juce::Component::keyPressed;

    void insertFromQuickBox();
    void updateSuggestions();

    FD2Processor& proc;
    juce::TextEditor quickInsert;
    std::unique_ptr<FormulaAutocomplete> quickAutocomplete; // after quickInsert: it must go first
    juce::TextButton thumbsButton { "Waves" };
    juce::TextButton mutateButton { "Mutate selection" };
    juce::TextButton treeTab { "Tree" }, layersTab { "Layers" };
    juce::Viewport viewport, layersViewport;
    TreeEditor tree;
    LayersView layers;
    int tab = 0;
    std::unique_ptr<Suggestions> suggestions;
};

} // namespace fd2
