#pragma once

#include "core/Sample.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

namespace fd2
{

/** One way to import audio: the mode (and fixed size), and where the result goes. */
struct ImportChoice
{
    ImportSettings settings;
    bool asSketch = false;
    bool askFixedSize = false; // Fixed with a size the user types (samples or a note name)
};

/** The choices offered in menus, with their labels ("Pitch average", "Fixed 2048", "Fixed...", "FFT 256"...). */
std::vector<std::pair<juce::String, ImportChoice>> importMenuChoices();

/** Samples per cycle from typed text: a number (16..16384) or a note name ("C2"). 0 if it is neither. */
int fixedSizeFromText (const juce::String& text, double sampleRate);

/**
    Shown while audio files are dragged over the editor: one row per import mode, as in Serum. Dropping
    on a row's main area imports into the formula; on its "Sketch" strip, into a new sketch. Several files
    offer only "single cycles" (one frame per file). It doesn't take the mouse: the editor forwards the drag.
*/
class ImportOverlay : public juce::Component
{
public:
    ImportOverlay();

    void begin (const juce::StringArray& files);
    void hover (juce::Point<int> position);
    std::optional<ImportChoice> choiceAt (juce::Point<int> position) const;
    void end();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Zone
    {
        juce::Rectangle<int> bounds;
        ImportChoice choice;
        juce::String label;
    };

    struct Row
    {
        juce::String name, detail;
        std::vector<std::pair<juce::String, ImportChoice>> choices;
        juce::Rectangle<int> header;
    };

    std::vector<Row> rows;
    std::vector<Zone> zones;
    juce::Rectangle<int> panelArea;
    juce::String title;
    int hovered = -1;

    int zoneAt (juce::Point<int> position) const;
};

} // namespace fd2
