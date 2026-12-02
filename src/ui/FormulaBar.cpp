#include "FormulaBar.h"

#include "ui/Theme.h"

namespace fd2
{

namespace
{
    int labelWidth() { return theme::scaled (86); }
    int buttonWidth() { return theme::scaled (60); }
} // namespace

int FormulaBar::foldedHeight() { return theme::scaled (kFoldedHeight); }
int FormulaBar::lineHeight() { return theme::scaled (20); }

FormulaBar::FormulaBar (FD2Processor& p) : proc (p), codeFont (theme::mono (15.0f)), foldedFont (theme::mono (12.5f))
{
    updateFonts();
    editor.setMultiLine (false);
    editor.setReturnKeyStartsNewLine (false);
    editor.setColour (juce::TextEditor::backgroundColourId, theme::background);
    editor.addListener (this);
    addChildComponent (editor);
    autocomplete = std::make_unique<FormulaAutocomplete> (editor, proc);

    addAndMakeVisible (editButton);
    editButton.setWantsKeyboardFocus (false);
    editButton.setTooltip ("Edit as text (Enter: apply, Esc: cancel)");
    editButton.onClick = [this]
    {
        if (editing)
            commit();
        else
            startEditing ((int) printed.text.size());
    };

    setTooltip ("Click: select. Double-click: edit. _ empty slot, ~ bypassed.");

    proc.addListener (this);
    documentChanged();
}

void FormulaBar::updateFonts()
{
    codeFont = theme::mono (15.0f);
    foldedFont = theme::mono (12.5f);
    charWidth = theme::monoCharWidth (codeFont);
    foldedCharWidth = theme::monoCharWidth (foldedFont);
    editor.setFont (codeFont);
    editor.applyFontToAllText (codeFont);
}

void FormulaBar::lookAndFeelChanged()
{
    updateFonts();
    repaint();
}

FormulaBar::~FormulaBar()
{
    proc.removeListener (this);
}

int FormulaBar::charsPerLine() const
{
    return juce::jmax (10, (int) ((float) textArea().getWidth() / (isFolded() ? foldedCharWidth : charWidth)));
}

juce::Rectangle<int> FormulaBar::textArea() const
{
    if (isFolded())
        return getLocalBounds().reduced (10, 0).withTrimmedLeft (labelWidth()).withTrimmedRight (6);
    return getLocalBounds().reduced (10, 8).withTrimmedLeft (labelWidth()).withTrimmedRight (buttonWidth() + 10);
}

juce::Rectangle<int> FormulaBar::foldArea() const
{
    // The arrow and the label: click to fold or unfold.
    auto r = getLocalBounds().withWidth (10 + labelWidth() - 8);
    return isFolded() ? r : r.withHeight (8 + lineHeight() + 2);
}

void FormulaBar::setFolded (bool shouldFold)
{
    if (proc.uiFormulaFolded.load() == shouldFold)
        return;

    proc.uiFormulaFolded = shouldFold;
    editButton.setVisible (! isFolded());
    relayoutParent();
    repaint();
}

void FormulaBar::relayoutParent()
{
    if (auto* parent = getParentComponent())
        parent->resized();
}

int FormulaBar::preferredHeight (int width) const
{
    if (isFolded())
        return foldedHeight();

    const int usable = juce::jmax (100, width - 20 - labelWidth() - buttonWidth() - 10);
    const int perLine = juce::jmax (10, (int) ((float) usable / charWidth));
    const int lines = juce::jlimit (1, 4, ((int) printed.text.size() + perLine - 1) / perLine);
    return 16 + lines * lineHeight() + (error.isNotEmpty() ? theme::scaled (16) : 0);
}

void FormulaBar::documentChanged()
{
    const auto& doc = proc.document();

    // Show whichever tree holds the selection: the formula you hear, or a sketch.
    const NodePtr* tree = doc.treeRootFor (doc.state.selectedId);
    if (tree == nullptr)
        tree = &doc.state.root;
    treeIndex = doc.treeIndexOf ((*tree)->id);
    treeRootId = (*tree)->id;
    printed = printFormula (**tree);

    charColours.assign (printed.text.size(), theme::text);
    std::vector<int> spanLength (printed.text.size(), 1 << 30);

    for (auto& s : printed.spans)
    {
        const int len = s.end - s.start;
        auto* node = findNode (*tree, s.id);
        if (node == nullptr)
            continue;

        const auto colour = node->bypassed ? theme::textFaint : theme::forNode (*node);

        for (int i = s.start; i < s.end && i < (int) charColours.size(); ++i)
        {
            if (len <= spanLength[(size_t) i])
            {
                // Punctuation and operators inside a call keep a neutral colour.
                const char c = printed.text[(size_t) i];
                const bool punctuation = c == '(' || c == ')' || c == ',' || c == ' ';
                charColours[(size_t) i] = punctuation ? theme::textDim : colour;
                spanLength[(size_t) i] = len;
            }
        }
    }

    editButton.setVisible (! isFolded());
    if (const int h = preferredHeight (getWidth() > 0 ? getWidth() : 1360); h != getHeight() && isVisible())
        relayoutParent();

    repaint();
}

void FormulaBar::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    g.setColour (theme::outline);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    const bool folded = isFolded();
    const int lh = lineHeight();
    auto labelRow = folded ? getLocalBounds().reduced (6, 0).removeFromLeft (labelWidth() + 4)
                           : getLocalBounds().reduced (6, 8).removeFromLeft (labelWidth() + 4).removeFromTop (lh);
    const bool overFold = isMouseOver() && foldArea().contains (getMouseXYRelative());
    theme::drawDisclosure (g, labelRow.removeFromLeft (theme::scaled (12)).toFloat(), ! folded, overFold ? theme::text : theme::textFaint);
    labelRow.removeFromLeft (2);
    theme::drawSectionTitle (g, labelRow, treeIndex >= 0 ? "Sketch " + juce::String (treeIndex + 1) : juce::String ("Formula"),
                             treeIndex >= 0 ? theme::accentBlue : theme::textDim, false);

    if (folded)
    {
        // One compact line, cut off with an ellipsis.
        const auto area = textArea();
        const int fit = juce::jmax (1, (int) ((float) area.getWidth() / foldedCharWidth));
        const bool cut = (int) printed.text.size() > fit;
        g.setFont (foldedFont);
        for (int i = 0; i < juce::jmin (fit, (int) printed.text.size()); ++i)
        {
            const float x = (float) area.getX() + (float) i * foldedCharWidth;
            const bool last = cut && i == fit - 1;
            g.setColour (last ? theme::textDim : charColours[(size_t) i]);
            g.drawText (last ? juce::String::charToString (0x2026)
                             : juce::String::charToString ((juce::juce_wchar) (unsigned char) printed.text[(size_t) i]),
                        (int) x, area.getY(), (int) foldedCharWidth + 2, area.getHeight(), juce::Justification::centredLeft, false);
        }
        return;
    }

    if (editing)
    {
        if (error.isNotEmpty())
        {
            g.setColour (theme::danger);
            g.setFont (theme::font (12.0f));
            g.drawText (error, textArea().withTop (editor.getBottom() + 2).withHeight (theme::scaled (16)), juce::Justification::centredLeft, true);
        }
        return;
    }

    const auto area = textArea();
    const int perLine = charsPerLine();
    const auto selectedId = proc.document().state.selectedId;

    // Highlight the selected node's span (possibly across several lines).
    if (auto* span = printed.spanFor (selectedId); span != nullptr && span->end > span->start
        && ! (span->start == 0 && span->end == (int) printed.text.size()))
    {
        g.setColour (theme::selection.withAlpha (0.28f));
        for (int i = span->start; i < span->end;)
        {
            const int line = i / perLine;
            const int lineEnd = juce::jmin (span->end, (line + 1) * perLine);
            const float x = (float) area.getX() + (float) (i - line * perLine) * charWidth;
            const float w = (float) (lineEnd - i) * charWidth;
            theme::fillBox (g, x - 1.0f, (float) (area.getY() + line * lh), w + 2.0f, (float) lh, 3.0f);
            i = lineEnd;
        }
    }

    g.setFont (codeFont);
    const int maxLines = 4;
    for (size_t i = 0; i < printed.text.size(); ++i)
    {
        const int line = (int) i / perLine;
        if (line >= maxLines)
            break;

        const float x = (float) area.getX() + (float) ((int) i - line * perLine) * charWidth;
        const int y = area.getY() + line * lh;
        g.setColour (charColours[i]);

        if (line == maxLines - 1 && (int) i == (line + 1) * perLine - 1 && (int) printed.text.size() > maxLines * perLine)
            g.drawText (juce::String::charToString (0x2026), (int) x, y, (int) charWidth + 2, lh, juce::Justification::centredLeft, false);
        else
            g.drawText (juce::String::charToString ((juce::juce_wchar) (unsigned char) printed.text[i]), (int) x, y,
                        (int) charWidth + 2, lh, juce::Justification::centredLeft, false);
    }
}

void FormulaBar::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    editButton.setBounds (area.removeFromRight (buttonWidth()).removeFromTop (theme::scaled (24)));
    editor.setBounds (textArea().withHeight (theme::scaled (26)));
}

int FormulaBar::charIndexAt (juce::Point<int> p) const
{
    const auto area = textArea();
    if (! area.expanded (0, 2).contains (p))
        return -1;

    if (isFolded())
    {
        const int index = (int) ((float) (p.x - area.getX()) / foldedCharWidth);
        return index >= 0 && index < (int) printed.text.size() ? index : -1;
    }

    const int line = (p.y - area.getY()) / lineHeight();
    const int col = (int) ((float) (p.x - area.getX()) / charWidth);
    const int index = line * charsPerLine() + col;
    return index >= 0 && index < (int) printed.text.size() ? index : -1;
}

void FormulaBar::showMenu()
{
    juce::PopupMenu m;
    m.addItem (1, isFolded() ? "Unfold" : "Fold to one line");
    m.addItem (2, "Hide");
    m.addSeparator();
    m.addItem (3, "Edit as text");

    juce::Component::SafePointer<FormulaBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe] (int r)
    {
        if (safe == nullptr)
            return;

        if (r == 1)
        {
            safe->setFolded (! safe->isFolded());
        }
        else if (r == 2)
        {
            safe->proc.uiFormulaHidden = true;
            safe->proc.setStatus ("Formula bar hidden (Menu > Show)");
            safe->relayoutParent();
        }
        else if (r == 3)
        {
            safe->startEditing ((int) safe->printed.text.size());
        }
    });
}

void FormulaBar::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (foldArea().contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint (foldArea());
}

void FormulaBar::mouseExit (const juce::MouseEvent&)
{
    repaint (foldArea());
}

void FormulaBar::mouseDown (const juce::MouseEvent& e)
{
    if (editing)
        return;

    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    if (foldArea().contains (e.getPosition()))
    {
        setFolded (! isFolded());
        return;
    }

    const int index = charIndexAt (e.getPosition());
    if (index >= 0)
        if (auto id = printed.nodeAt (index); id != 0)
            proc.select (id);
}

void FormulaBar::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (foldArea().contains (e.getPosition()))
        return;

    const int index = charIndexAt (e.getPosition());
    startEditing (index >= 0 ? index : (int) printed.text.size());
}

void FormulaBar::startEditing (int caretIndex)
{
    const bool wasFolded = isFolded();
    editing = true;
    error.clear();
    editButton.setVisible (true);
    if (wasFolded)
        relayoutParent(); // editing uses the full bar

    editor.setText (toJuce (printed.text), juce::dontSendNotification);
    editor.setVisible (true);
    editor.grabKeyboardFocus();
    editor.setCaretPosition (caretIndex);
    editButton.setButtonText ("Apply");
    repaint();
}

void FormulaBar::commit()
{
    if (! editing)
        return;

    const auto text = editor.getText();

    if (text == toJuce (printed.text))
    {
        finishEditing();
        return;
    }

    error = proc.setTreeText (treeRootId, text);

    if (error.isNotEmpty())
    {
        editor.setColour (juce::TextEditor::outlineColourId, theme::danger);
        editor.setColour (juce::TextEditor::focusedOutlineColourId, theme::danger);
        relayoutParent();
        repaint();
        return;
    }

    finishEditing();
}

void FormulaBar::finishEditing()
{
    editing = false;
    autocomplete->hide();
    error.clear();
    editor.setColour (juce::TextEditor::outlineColourId, theme::outline);
    editor.setColour (juce::TextEditor::focusedOutlineColourId, theme::accentBlue);
    editor.setVisible (false);
    editButton.setButtonText ("Edit");
    editButton.setVisible (! isFolded());
    relayoutParent();
    repaint();
}

void FormulaBar::textEditorReturnKeyPressed (juce::TextEditor&) { commit(); }
void FormulaBar::textEditorEscapeKeyPressed (juce::TextEditor&) { finishEditing(); }

void FormulaBar::textEditorFocusLost (juce::TextEditor&)
{
    if (! editing)
        return;

    // Clicking away keeps a valid edit and drops an invalid one (with a note in the status bar).
    const auto text = editor.getText();
    if (text != toJuce (printed.text))
    {
        const auto err = proc.setTreeText (treeRootId, text);
        if (err.isNotEmpty())
            proc.setStatus ("Formula edit discarded: " + err);
    }

    finishEditing();
}

} // namespace fd2
