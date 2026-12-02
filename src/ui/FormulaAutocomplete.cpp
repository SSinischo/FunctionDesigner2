#include "FormulaAutocomplete.h"

#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace fd2
{

namespace
{
    juce::Colour colourFor (const CompletionItem& item)
    {
        return item.kind == CompletionItem::Kind::Parameter ? theme::paramColour : theme::forCategory (item.category);
    }

    juce::String groupFor (const CompletionItem& item)
    {
        switch (item.kind)
        {
            case CompletionItem::Kind::Function:  return categoryName (item.category);
            case CompletionItem::Kind::Constant:  return "Constant";
            case CompletionItem::Kind::Parameter: return "Parameter";
            default:                              return "Variable";
        }
    }
} // namespace

//==============================================================================
/** The floating box: the matching names on top, then a description of the highlighted one and/or the call's inputs. */
class FormulaAutocomplete::Popup : public juce::Component
{
public:
    Popup()
    {
        setInterceptsMouseClicks (true, false);
        setMouseClickGrabsKeyboardFocus (false); // clicking it must not take focus from the text box
        setWantsKeyboardFocus (false);
    }

    std::vector<CompletionItem> items;
    CallAtCaret call;
    int selected = 0;
    std::function<void (int)> onChoose;

    static int rowHeight() { return theme::scaled (22); }
    static int pad() { return theme::scaled (8); }
    int listHeight() const { return items.empty() ? 0 : 8 + (int) items.size() * rowHeight(); }

    /** Lays the text out for this width and returns the height the box needs. */
    int fit (int width)
    {
        layout = makeDetail (width - 2 * pad());
        return listHeight() + 2 * pad() + (int) std::ceil (layout.getHeight());
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::panelRaised);
        theme::fillBox (g, bounds, 5.0f);
        g.setColour (theme::outline);
        theme::strokeBox (g, bounds.reduced (0.5f), 5.0f, 1.0f);

        const int rh = rowHeight();
        for (size_t i = 0; i < items.size(); ++i)
        {
            auto row = juce::Rectangle<int> (4, 4 + (int) i * rh, getWidth() - 8, rh);
            if ((int) i == selected)
            {
                g.setColour (theme::selection.withAlpha (0.35f));
                theme::fillBox (g, row.toFloat(), 3.0f);
            }

            g.setColour (colourFor (items[i]));
            g.setFont (theme::mono (13.0f));
            g.drawText (toJuce (items[i].name), row.withTrimmedLeft (6), juce::Justification::centredLeft);
            g.setColour (theme::textFaint);
            g.setFont (theme::font (11.0f));
            g.drawText (groupFor (items[i]), row.withTrimmedRight (6), juce::Justification::centredRight);
        }

        const int top = listHeight();
        if (top > 0)
        {
            g.setColour (theme::outline);
            g.drawHorizontalLine (top, 6.0f, (float) getWidth() - 6.0f);
        }

        layout.draw (g, juce::Rectangle<float> ((float) pad(), (float) (top + pad()), (float) (getWidth() - 2 * pad()), layout.getHeight()));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = (e.y - 4) / rowHeight();
        if (e.y >= 4 && i >= 0 && i < (int) items.size() && onChoose)
            onChoose (i);
    }

private:
    juce::TextLayout layout;

    juce::TextLayout makeDetail (int width) const
    {
        const auto code = theme::mono (13.0f);
        const auto small = theme::font (12.0f);

        juce::AttributedString s;
        s.setJustification (juce::Justification::topLeft);
        s.setLineSpacing (2.0f);

        // name(input, input) with the input being typed marked.
        auto signature = [&] (const FunctionDef& f, int active)
        {
            s.append (toJuce (f.name), code, theme::forCategory (f.category));
            s.append ("(", code, theme::textDim);
            for (size_t i = 0; i < f.args.size(); ++i)
            {
                if (i > 0)
                    s.append (", ", code, theme::textDim);
                s.append (toJuce (f.args[i].name), code, (int) i == active ? theme::accentBlue : theme::text);
            }
            s.append (")\n", code, theme::textDim);
        };

        if (! items.empty())
        {
            const auto& it = items[(size_t) juce::jlimit (0, (int) items.size() - 1, selected)];
            auto* f = it.kind == CompletionItem::Kind::Function ? Library::instance().function (it.name) : nullptr;

            if (f != nullptr)
                signature (*f, -1);
            else
                s.append (toJuce (it.name) + "\n", code, colourFor (it));

            s.append (toJuce (it.description), small, theme::textDim);
        }

        if (call.function != nullptr)
        {
            if (! items.empty())
                s.append ("\n\n", small, theme::textDim);

            signature (*call.function, call.argIndex);

            if (items.empty())
                s.append (toJuce (call.function->description) + "\n", small, theme::textDim);

            if (call.argIndex >= 0 && call.argIndex < (int) call.function->args.size())
            {
                auto& a = call.function->args[(size_t) call.argIndex];
                s.append (toJuce (a.name), theme::mono (12.0f), theme::accentBlue);
                s.append (": " + toJuce (a.description) + "  (default " + toJuce (a.defaultExpr) + ")", small, theme::textDim);
            }
        }

        juce::TextLayout l;
        l.createLayout (s, (float) juce::jmax (100, width));
        return l;
    }
};

//==============================================================================
FormulaAutocomplete::FormulaAutocomplete (juce::TextEditor& e, FD2Processor& p) : editor (e), proc (p), popup (std::make_unique<Popup>())
{
    popup->onChoose = [this] (int i) { accept (i); };
    editor.addListener (this);
    editor.addKeyListener (this);
    editor.addMouseListener (this, false);
}

FormulaAutocomplete::~FormulaAutocomplete()
{
    editor.removeListener (this);
    editor.removeKeyListener (this);
    editor.removeMouseListener (this);

    if (auto* host = popup->getParentComponent())
        host->removeChildComponent (popup.get());
}

bool FormulaAutocomplete::isShowing() const
{
    return popup->isVisible();
}

void FormulaAutocomplete::hide()
{
    popup->setVisible (false);
    list = {};
}

void FormulaAutocomplete::textEditorTextChanged (juce::TextEditor&)
{
    dismissed = false;
    update();
}

void FormulaAutocomplete::textEditorFocusLost (juce::TextEditor&)
{
    hide();
}

void FormulaAutocomplete::mouseUp (const juce::MouseEvent&)
{
    updateSoon(); // the click moved the caret
}

bool FormulaAutocomplete::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto text = toStd (editor.getText());
    const int caret = editor.getCaretPosition();

    if (key.getTextCharacter() == ')' && editor.getHighlightedRegion().isEmpty() && shouldStepOverClosingParen (text, caret))
    {
        editor.setCaretPosition (caret + 1);
        updateSoon();
        return true;
    }

    if (popup->isVisible())
    {
        const int count = (int) popup->items.size();

        if (key == juce::KeyPress::escapeKey)
        {
            dismissed = true;
            hide();
            return true;
        }

        if (count > 0)
        {
            if (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey)
            {
                popup->selected = juce::jlimit (0, count - 1, popup->selected + (key == juce::KeyPress::downKey ? 1 : -1));
                place();
                return true;
            }

            if (key == juce::KeyPress::tabKey || key == juce::KeyPress::returnKey)
            {
                accept (popup->selected);
                return true;
            }
        }
    }

    updateSoon(); // the key has not moved the caret yet
    return false;
}

void FormulaAutocomplete::updateSoon()
{
    juce::WeakReference<FormulaAutocomplete> weak (this);
    juce::MessageManager::callAsync ([weak]
    {
        if (weak != nullptr)
            weak->update();
    });
}

void FormulaAutocomplete::update()
{
    if (dismissed || ! editor.isShowing() || ! editor.hasKeyboardFocus (true) || ! editor.getHighlightedRegion().isEmpty())
    {
        hide();
        return;
    }

    const auto text = toStd (editor.getText());
    const int caret = editor.getCaretPosition();

    std::vector<std::string> parameters;
    for (auto& s : proc.document().state.slots)
        if (s.inUse())
            parameters.push_back (s.name);

    const auto& library = Library::instance();
    auto newList = completionsAtCaret (text, caret, parameters, library);
    if (! completesLoneWord && isValidIdentifier (toStd (editor.getText().trim())))
        newList.items.clear();
    const auto call = callAtCaret (text, caret, library);

    if (newList.items.empty() && call.function == nullptr)
    {
        hide();
        return;
    }

    auto sameNames = [] (const std::vector<CompletionItem>& a, const std::vector<CompletionItem>& b)
    {
        return a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), [] (auto& x, auto& y) { return x.name == y.name; });
    };

    const bool same = sameNames (list.items, newList.items);
    list = std::move (newList);
    popup->items = list.items;
    popup->call = call;
    popup->selected = same ? juce::jmin (popup->selected, (int) list.items.size() - 1) : 0;
    popup->selected = juce::jmax (0, popup->selected);
    place();
}

void FormulaAutocomplete::place()
{
    juce::Component* host = editor.findParentComponentOfClass<juce::AudioProcessorEditor>();
    if (host == nullptr)
        host = editor.getTopLevelComponent();

    if (popup->getParentComponent() != host)
        host->addChildComponent (*popup);

    // Under the word being typed, or the function name when only the call's inputs are shown.
    const auto text = toStd (editor.getText());
    const int anchor = ! list.items.empty() ? list.word.start : callAtCaret (text, editor.getCaretPosition(), Library::instance()).nameStart;
    const auto anchorBox = editor.getTextBounds ({ anchor, anchor + 1 }).getBounds();

    const int width = juce::jmin (theme::scaled (420), host->getWidth() - 8);
    const int height = popup->fit (width);
    const auto below = host->getLocalPoint (&editor, juce::Point<int> (anchorBox.getX(), editor.getHeight() + 2));
    const int x = juce::jlimit (4, juce::jmax (4, host->getWidth() - width - 4), below.x);
    int y = below.y;
    if (y + height > host->getHeight() - 4)
        y = host->getLocalPoint (&editor, juce::Point<int>()).y - height - 2;

    popup->setBounds (x, juce::jmax (4, y), width, height);
    popup->setVisible (true);
    popup->toFront (false);
    popup->repaint();
}

void FormulaAutocomplete::accept (int index)
{
    update(); // typing may have outrun the last update

    if (index < 0 || index >= (int) list.items.size() || ! list.word.valid)
        return;

    const auto text = toStd (editor.getText());
    const auto result = applyCompletion (text, list.word, list.items[(size_t) index]);
    const int tail = (int) text.size() - list.word.end;
    const auto replacement = result.text.substr ((size_t) list.word.start, result.text.size() - (size_t) tail - (size_t) list.word.start);

    // Typed in, so that undo and the text box's own notifications see it as an edit.
    editor.setHighlightedRegion ({ list.word.start, list.word.end });
    editor.insertTextAtCaret (toJuce (replacement));
    editor.setCaretPosition (result.caret);
    updateSoon(); // the edit's own notification may come before the caret is placed
}

} // namespace fd2
