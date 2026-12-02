#pragma once

#include "core/Completion.h"
#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

/**
    IDE-style autocomplete for a formula text box. While you type it lists the functions, variables and
    parameters the word could become; inside a function's parentheses it shows the inputs the function expects,
    with the current one marked, and a short description.
    Up/Down choose, Tab or Enter accept, Esc closes. Accepting a function adds its parentheses.
*/
class FormulaAutocomplete : private juce::TextEditor::Listener,
                            private juce::KeyListener,
                            private juce::MouseListener
{
public:
    FormulaAutocomplete (juce::TextEditor&, FD2Processor&);
    ~FormulaAutocomplete() override;

    bool isShowing() const;
    void hide();

    /** Off: when the whole text is a single word, offer no completions for it (the caller lists those itself). */
    void setCompletesLoneWord (bool shouldComplete) { completesLoneWord = shouldComplete; }

private:
    class Popup;

    void textEditorTextChanged (juce::TextEditor&) override;
    void textEditorFocusLost (juce::TextEditor&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    void mouseUp (const juce::MouseEvent&) override;

    void updateSoon();
    void update();
    void place();
    void accept (int index);

    juce::TextEditor& editor;
    FD2Processor& proc;
    std::unique_ptr<Popup> popup;
    CompletionList list;
    bool dismissed = false; // Esc was pressed: stay closed until the text changes again
    bool completesLoneWord = true;

    JUCE_DECLARE_WEAK_REFERENCEABLE (FormulaAutocomplete)
};

} // namespace fd2
