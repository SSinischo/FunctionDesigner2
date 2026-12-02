#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace fd2
{

/** The text of one show-once tip. */
struct TipText
{
    const char* id;
    const char* title;
    const char* body;
};

const TipText* findTip (const juce::String& id);

/**
    Remembers which tips the user has seen, and whether tips are on, in a small settings file
    shared by every instance (%APPDATA%\FunctionDesigner2\FunctionDesigner2.tips).
*/
class TipStore
{
public:
    TipStore();

    bool enabled() const;
    void setEnabled (bool on);
    bool seen (const juce::String& id) const;
    void markSeen (const juce::String& id);
    void resetAll();

    /** Tests point this at a temporary file so they never touch the user's settings. */
    static juce::File& overrideFile();

private:
    std::unique_ptr<juce::PropertiesFile> props;
};

/** A card that shows one tip, with "Got it", an optional action, and "Turn tips off". */
class TipCard : public juce::Component
{
public:
    void lookAndFeelChanged() override;
    TipCard();

    void show (const TipText& tip, const juce::String& actionLabel);
    const juce::String& currentId() const noexcept { return tipId; }
    int preferredHeight (int width) const;

    std::function<void()> onDismiss, onAction, onTurnOff;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::TextLayout layoutFor (float width) const;

    juce::String tipId, title, body;
    juce::TextButton gotIt { "Got it" }, action, turnOff { "Turn tips off" };
};

} // namespace fd2
