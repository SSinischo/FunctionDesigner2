#include "Tips.h"

#include "ui/Theme.h"

namespace fd2
{

namespace
{
    const TipText tips[] = {
        { "welcome", "FunctionDesigner2",
          "Drag blocks onto the tree: functions wrap, values replace (Alt: always replace).\n"
          "Space (standalone): drone.   Ctrl+Z: undo.   ? menu: tips and shortcuts." },

        { "live-variables", "Live variables",
          "note, velocity, env, lfo and wheel follow the newest note, shared by all voices in Poly. "
          "Use Mono, or modulate the frame slider, for per-note behaviour." },

        { "frame", "Frame-dependent formula",
          "Frames now differ. Sweep with the frame slider or assign ENV/LFO to it." },

        { "spectral", "Spectral mode",
          "The formula sets harmonic levels from 'harmonic' (1, 2, 3 ...). Saw: 1 / harmonic." },

        { "hear-selection", "Hear selection",
          "Only the selected node is audible." },

        { "parameter", "Parameters",
          "Named knob values, automatable as Param 1-16. Right-click a knob for options." },

        { "drawn", "Drawn harmonics",
          "Added a 'drawn' node. Each drawn node stores its own spectrum; select one to edit it." },

        { "open-box", "Block opened",
          "Replaced by its equivalent math. Ctrl+Z restores the block." },

        { "safe-off", "Safe output off",
          "Raw level: may be loud or DC-offset. Hard clip at 0 dBFS remains." },

        { "sketches", "Sketches",
          "Muted secondary formulas. Drag one onto the formula to morph, blend, add, multiply, swap or nest it." },

        { "mutate", "Mutate",
          "1-8: audition.   B: mutate chosen.   Enter: keep.   Backspace: back.\n"
          "WHERE IN THE WAVETABLE is relative to the frame slider." },

        { "shortcuts", "Keyboard shortcuts",
          "Ctrl+Z / Ctrl+Y   undo / redo\n"
          "Space   drone (standalone)\n"
          "Ctrl+M   mutate   (1-8 audition, B breed, Backspace back, Enter keep)\n\n"
          "Tree\n"
          "arrows   navigate\n"
          "type   quick insert (fold, 0.5, _ * 2)\n"
          "Enter   edit as text\n"
          "Delete   clear slot\n"
          "Ctrl+B   bypass       Ctrl+E   open block\n"
          "Ctrl+C / V / X   copy, paste, cut\n"
          "drag node   swap (Ctrl: copy)\n\n"
          "Layers\n"
          "drag   paint       Shift-drag   line\n"
          "drag point   move       double-click   add / remove point\n"
          "Alt-drag   invert snap\n"
          "drag bottom edge   resize lane\n"
          "Delete   remove layer\n"
          "right-click   shapes, smoothing, copy / paste" },

        { "layers", "Layers",
          "Each lane sets where a harmonic, wave or effect applies across the wavetable. "
          "Right-click a lane for shapes and smoothing." },
    };
} // namespace

const TipText* findTip (const juce::String& id)
{
    for (auto& t : tips)
        if (id == t.id)
            return &t;
    return nullptr;
}

//==============================================================================
juce::File& TipStore::overrideFile()
{
    static juce::File file;
    return file;
}

TipStore::TipStore()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "FunctionDesigner2";
    options.filenameSuffix = ".tips";
    options.folderName = "FunctionDesigner2";
    options.osxLibrarySubFolder = "Application Support";

    const auto file = overrideFile() != juce::File() ? overrideFile() : options.getDefaultFile();
    props = std::make_unique<juce::PropertiesFile> (file, options);
}

bool TipStore::enabled() const
{
    return props->getBoolValue ("enabled", true);
}

void TipStore::setEnabled (bool on)
{
    props->setValue ("enabled", on);
    props->saveIfNeeded();
}

bool TipStore::seen (const juce::String& id) const
{
    return props->getBoolValue ("seen." + id, false);
}

void TipStore::markSeen (const juce::String& id)
{
    props->setValue ("seen." + id, true);
    props->saveIfNeeded();
}

void TipStore::resetAll()
{
    for (auto& t : tips)
        props->removeValue ("seen." + juce::String (t.id));
    props->setValue ("enabled", true);
    props->saveIfNeeded();
}

//==============================================================================
TipCard::TipCard()
{
    for (auto* b : { &gotIt, &action, &turnOff })
    {
        addChildComponent (b);
        b->setWantsKeyboardFocus (false);
    }

    gotIt.setVisible (true);
    turnOff.setVisible (true);
    lookAndFeelChanged();
    turnOff.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    turnOff.setColour (juce::TextButton::textColourOffId, theme::textDim);

    gotIt.onClick = [this] { if (onDismiss) onDismiss(); };
    action.onClick = [this] { if (onAction) onAction(); };
    turnOff.onClick = [this] { if (onTurnOff) onTurnOff(); };
}

void TipCard::show (const TipText& tip, const juce::String& actionLabel)
{
    tipId = tip.id;
    title = tip.title;
    body = tip.body;
    action.setButtonText (actionLabel);
    action.setVisible (actionLabel.isNotEmpty());
    resized();
    repaint();
}

juce::TextLayout TipCard::layoutFor (float width) const
{
    juce::AttributedString s;
    s.setJustification (juce::Justification::topLeft);
    s.append (title + "\n", theme::font (15.0f, true), theme::text);
    s.append ("\n", theme::font (5.0f), theme::text);
    s.append (body, theme::font (13.0f), theme::text.withAlpha (0.9f));

    juce::TextLayout tl;
    tl.createLayout (s, width);
    return tl;
}

int TipCard::preferredHeight (int width) const
{
    return (int) std::ceil (layoutFor ((float) width - 32.0f).getHeight()) + 32 + theme::scaled (40);
}

void TipCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (theme::panelRaised.brighter (0.06f));
    theme::fillBox (g, r, 8.0f);
    g.setColour (theme::accent.withAlpha (0.7f));
    theme::strokeBox (g, r, 8.0f, 1.5f);
    theme::fillBox (g, r.withWidth (4.0f).reduced (0.0f, 10.0f), 2.0f);

    layoutFor ((float) getWidth() - 32.0f).draw (g, getLocalBounds().toFloat().reduced (16.0f, 14.0f).withTrimmedBottom (theme::scaled (36.0f)));
}

void TipCard::resized()
{
    const int btnH = theme::scaled (28);
    auto buttons = getLocalBounds().reduced (14, 12).removeFromBottom (btnH);
    gotIt.setBounds (buttons.removeFromRight (theme::scaled (80)));
    buttons.removeFromRight (8);
    if (action.isVisible())
        action.setBounds (buttons.removeFromRight (juce::jmin (theme::scaled (150), action.getBestWidthForHeight (btnH) + 12)));
    turnOff.setBounds (buttons.removeFromLeft (theme::scaled (110)));
}

void TipCard::lookAndFeelChanged()
{
    gotIt.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.3f));
}

} // namespace fd2
