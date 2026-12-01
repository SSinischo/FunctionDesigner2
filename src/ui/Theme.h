#pragma once

#include "core/Library.h"
#include "core/Node.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2::theme
{

inline const juce::Colour background { 0xff0d0e11 };
inline const juce::Colour panel { 0xff15171c };
inline const juce::Colour panelRaised { 0xff1c1f26 };
inline const juce::Colour outline { 0xff2a2e37 };
inline const juce::Colour text { 0xffe6e8ee };
inline const juce::Colour textDim { 0xff8b919e };
inline const juce::Colour textFaint { 0xff5c6270 };
inline const juce::Colour accent { 0xff36d399 };     // waveform / "what you hear"
inline const juce::Colour accentBlue { 0xff60a5fa };
inline const juce::Colour warning { 0xfff59e0b };
inline const juce::Colour danger { 0xffef4444 };
inline const juce::Colour selection { 0xff3b82f6 };

juce::Colour forCategory (Category c);
juce::Colour forNode (const Node& n);

juce::Font font (float height, bool bold = false);
juce::Font mono (float height);
float monoCharWidth (const juce::Font& f);

/** Draws one cycle of a wave into `area`, scaled so that +-scale fills the height. */
void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const float* data, int count, float scale,
               juce::Colour colour, float thickness);

/** A small rounded section header such as "PARAMETERS". */
void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title);

/** A fold arrow: pointing down when open, right when folded. */
void drawDisclosure (juce::Graphics& g, juce::Rectangle<float> box, bool open, juce::Colour colour);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;
};

} // namespace fd2::theme
