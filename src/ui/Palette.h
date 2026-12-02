#pragma once

#include "core/Edits.h"
#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace fd2
{

/** Drag-and-drop descriptions for palette items, understood by the tree. */
juce::String encodeItem (const InsertItem& item);
std::optional<InsertItem> decodeItem (const juce::var& description);

/** Drag-and-drop descriptions for a node dragged out of the tree: its id, or 0 if it isn't one. */
juce::String encodeNodeDrag (uint64_t nodeId);
uint64_t parseNodeDrag (const juce::var& description);

/** Every block, function, variable and parameter the user can insert, for the palette and quick insert. */
struct PaletteEntry
{
    juce::String label;
    juce::String group;
    juce::String tooltip;
    juce::Colour colour;
    InsertItem item;
    bool sound = false;   // musical tier
    int userBlock = -1;   // index into the document's user blocks
    bool newParameter = false;
};

std::vector<PaletteEntry> buildPaletteEntries (const Document& doc);

/** The palette's groups, in display order. Every PaletteEntry::group is one of these names. */
struct PaletteGroup
{
    enum class Icon { Sine, Shaper, Combine, Motion, Phase, Spectral, Layers, Filter, Ramp, Keys, Hash, Plus, Curve, Diamond, Knob, Star };

    juce::String name;
    juce::String description;
    juce::Colour colour;
    Icon icon;
    int tier; // 0 sound, 1 math, 2 yours
};

const std::vector<PaletteGroup>& paletteGroups();
const PaletteGroup* findPaletteGroup (const juce::String& name);
void drawPaletteIcon (juce::Graphics& g, PaletteGroup::Icon icon, juce::Rectangle<float> area, juce::Colour colour);

/** The block palette: a tile for every group (always all on screen), the open group's blocks below them, and search. */
class Palette : public juce::Component,
                private FD2Processor::Listener,
                private juce::TextEditor::Listener
{
public:
    explicit Palette (FD2Processor&);
    ~Palette() override;

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Opens the named group (closing any other and clearing the search); an unknown or empty name closes them all. */
    void showGroup (const juce::String& name);

    /** Shows (or clears if empty) the hover preview for a visible entry matching `label`. */
    bool previewEntry (const juce::String& label, bool immediate = true);

    std::function<void (const PaletteEntry&, juce::Rectangle<int>, bool immediate)> onHoverEntry;
    std::function<void()> onHoverEnd;

private:
    class List;
    class Tiles;

    void documentChanged() override;
    void textEditorTextChanged (juce::TextEditor&) override;
    void textEditorReturnKeyPressed (juce::TextEditor&) override;
    void textEditorEscapeKeyPressed (juce::TextEditor&) override;

    void refresh();
    void tileClicked (int index);
    void tileHovered (int index);
    bool searching() const;

    FD2Processor& proc;
    juce::TextEditor search;
    juce::Viewport viewport;
    std::unique_ptr<List> list;
    std::unique_ptr<Tiles> tiles;

    std::vector<PaletteEntry> allEntries;
    int openGroup = -1, hoveredTile = -1;
    int resultCount = 0;
    juce::Rectangle<int> drawerHeader;
};

} // namespace fd2
