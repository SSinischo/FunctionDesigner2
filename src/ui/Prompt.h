#pragma once

#include "ui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fd2
{

/**
    A small call-out with one or more labelled text fields and an OK button.
    Enter confirms, Escape (or clicking away) cancels.
*/
class TextPrompt : public juce::Component
{
public:
    using Callback = std::function<void (const juce::StringArray&)>;

    TextPrompt (const juce::String& titleText, const juce::StringArray& labels, const juce::StringArray& initial, Callback cb)
        : title (titleText), callback (std::move (cb))
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* l = labelComponents.add (new juce::Label ({}, labels[i]));
            l->setFont (theme::font (12.0f));
            l->setColour (juce::Label::textColourId, theme::textDim);
            addAndMakeVisible (l);

            auto* e = editors.add (new juce::TextEditor());
            e->setText (initial[i], false);
            e->setFont (theme::mono (14.0f));
            e->onReturnKey = [this] { confirm(); };
            e->onEscapeKey = [this] { dismiss(); };
            addAndMakeVisible (e);
        }

        ok.onClick = [this] { confirm(); };
        addAndMakeVisible (ok);

        setSize (theme::scaled (260), theme::scaled (40) + labels.size() * theme::scaled (52) + theme::scaled (34));
    }

    void parentHierarchyChanged() override
    {
        if (! editors.isEmpty() && isShowing())
        {
            editors[0]->grabKeyboardFocus();
            editors[0]->selectAll();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::text);
        g.setFont (theme::font (14.0f, true));
        g.drawText (title, getLocalBounds().reduced (8).removeFromTop (theme::scaled (22)), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        area.removeFromTop (theme::scaled (28));

        for (int i = 0; i < editors.size(); ++i)
        {
            labelComponents[i]->setBounds (area.removeFromTop (theme::scaled (20)));
            editors[i]->setBounds (area.removeFromTop (theme::scaled (26)));
            area.removeFromTop (6);
        }

        ok.setBounds (area.removeFromBottom (theme::scaled (26)).removeFromRight (theme::scaled (80)));
    }

    /** Shows the prompt pointing at `target` (in `anchor`'s coordinates). */
    static void show (juce::Component& anchor, juce::Rectangle<int> target, const juce::String& title,
                      const juce::StringArray& labels, const juce::StringArray& initial, Callback cb)
    {
        auto* top = anchor.getTopLevelComponent();
        auto content = std::make_unique<TextPrompt> (title, labels, initial, std::move (cb));
        juce::CallOutBox::launchAsynchronously (std::move (content), top->getLocalArea (&anchor, target), top);
    }

private:
    void confirm()
    {
        juce::StringArray values;
        for (auto* e : editors)
            values.add (e->getText());

        auto cb = callback;
        dismiss();
        if (cb)
            cb (values);
    }

    void dismiss()
    {
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    }

    juce::String title;
    Callback callback;
    juce::OwnedArray<juce::Label> labelComponents;
    juce::OwnedArray<juce::TextEditor> editors;
    juce::TextButton ok { "OK" };
};

} // namespace fd2
