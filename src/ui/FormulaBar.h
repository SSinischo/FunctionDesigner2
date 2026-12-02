#pragma once

#include "core/Printer.h"
#include "plugin/PluginProcessor.h"
#include "ui/FormulaAutocomplete.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

/**
    Shows the whole formula as syntax-coloured text, with the selected node's part highlighted.
    Click a character to select that node in the tree; double-click (or press Edit) to edit the text.
    The arrow by its label folds it to one compact line; right-click to hide it (Menu > Show brings it back).
*/
class FormulaBar : public juce::Component,
                   public juce::SettableTooltipClient,
                   private FD2Processor::Listener,
                   private juce::TextEditor::Listener
{
public:
    explicit FormulaBar (FD2Processor&);
    ~FormulaBar() override;

    int preferredHeight (int width) const;
    static constexpr int kFoldedHeight = 24;
    static int foldedHeight();
    /** Folded to one compact line (never while editing). */
    bool isFolded() const noexcept { return proc.uiFormulaFolded.load() && ! editing; }
    void setFolded (bool shouldFold);

    void lookAndFeelChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void documentChanged() override;
    void textEditorReturnKeyPressed (juce::TextEditor&) override;
    void textEditorEscapeKeyPressed (juce::TextEditor&) override;
    void textEditorFocusLost (juce::TextEditor&) override;

    void updateFonts();
    void startEditing (int caretIndex);
    void commit();
    void finishEditing();
    int charIndexAt (juce::Point<int> p) const;
    int charsPerLine() const;
    juce::Rectangle<int> textArea() const;
    juce::Rectangle<int> foldArea() const;
    void relayoutParent();
    void showMenu();

    FD2Processor& proc;
    PrintResult printed;
    int treeIndex = -1;        // -1 = the formula you hear, otherwise the sketch being shown
    uint64_t treeRootId = 0;
    std::vector<juce::Colour> charColours;
    juce::Font codeFont, foldedFont;
    float charWidth = 8.0f, foldedCharWidth = 7.0f;
    static int lineHeight();

    juce::TextEditor editor;
    std::unique_ptr<FormulaAutocomplete> autocomplete; // after the editor: it must go first
    juce::TextButton editButton { "Edit" };
    bool editing = false;
    juce::String error;
};

} // namespace fd2
