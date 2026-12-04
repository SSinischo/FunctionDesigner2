#pragma once

#include "core/Library.h"
#include "core/Node.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace fd2::theme
{

//==============================================================================
// The palette. These are set by apply() before an editor is built, so components read them freely
// (and may cache them in their constructors). Change the theme, then build a new editor to see it.

inline juce::Colour background, panel, panelRaised, outline;
inline juce::Colour text, textDim, textFaint;
inline juce::Colour accent;      // waveform / "what you hear"
inline juce::Colour accent2;     // the second stop of the accent gradient (glows, sweeps, logo)
inline juce::Colour accentBlue;  // secondary highlight: sketches, frame routes, focus
inline juce::Colour onAccent;    // text on a solid accent fill
inline juce::Colour warning, danger, selection;
inline juce::Colour paramColour, myBlocksColour, playingColour, numberColour, emptyColour;
inline juce::Colour keyWhite, keyBlack, keyLine;
inline juce::Colour screen;      // the inside of plots (the wave view, harmonics): usually the background
/** Colours for data, low to high: spectrum tints by octave or by level, the split trace, LED rings. */
inline std::array<juce::Colour, 6> dataColours;

//==============================================================================
// The style: shapes, type and decoration.

enum class Corner { Round, Chamfer, Sharp };
enum class Grid { Lines, Dots, Graticule, Paper, Plain, Ruled };
/** How a harmonic is drawn in the spectrum views. */
enum class Bars { Solid, Segmented, Stem, Gradient, Outline, Leds, Envelope, Hairline, Pins };
/** How spectrum bars are coloured: one colour, a hue per octave, or a ramp by level. */
enum class Tint { Accent, Octave, Level };
/** The rotary knob: value arc, hardware cap, minimal dot, LED ring, filled pie. */
enum class Knob { Arc, Cap, Dot, Leds, Pie };
/** How panels sit on the window: flat fills, floating cards, recessed wells, hairline rules, raised plates. */
enum class Panels { Flat, Cards, Wells, Rules, Raised };
/** The wave view's trace: a line, a filled area, two colours either side of zero, neighbouring frames as ghosts,
    or sample stems. */
enum class Trace { Line, Fill, Split, Ghosts, Samples };

struct Style
{
    juce::String id, name, tagline;
    bool light = false;

    Corner corner = Corner::Round;
    float radiusScale = 1.0f;   // Round: multiplies the radius the caller asked for. Chamfer: the cut size.

    float glow = 0.0f;          // 0..1: halo around waves, arcs and lit things
    float waveFill = 0.0f;      // 0..1: tint between the main wave and the zero line
    bool brackets = false;      // HUD corner brackets around the plots
    bool scanlines = false;     // faint CRT lines over the plots
    Grid grid = Grid::Lines;
    Bars bars = Bars::Solid;
    Tint tint = Tint::Accent;
    Knob knob = Knob::Arc;
    Panels panels = Panels::Flat;
    Trace trace = Trace::Line;
    float titleTracking = 0.08f; // letter spacing of section titles
    bool titleMark = false;      // a small accent mark before section titles
    bool secondControls = false; // knobs and sliders are lit in the second colour (the main one stays for the sound)
    bool details = false;        // lab-panel details: knob scales, ruler ticks on the wave view, a shine on the cards

    float sansScale = 1.0f, monoScale = 1.0f;
    // Owned by a font cache that lives until the process ends (typefaces must outlive static destruction order).
    juce::Typeface* sans = nullptr;
    juce::Typeface* sansBold = nullptr;
    juce::Typeface* mono = nullptr;
};

inline Style style;

/** The themes on offer (for the theme menu and the screenshots). */
int numThemes();
juce::String themeId (int index);
juce::String themeName (int index);
int themeIndex (const juce::String& id); // the default theme's index when unknown
juce::String defaultThemeId();

/** Makes `index` the current theme: palette, style and fonts. Build editors after this. */
void apply (int index);
void apply (const juce::String& id);

/** Whether the current theme lets the user pick its main and second colours. */
bool hasCustomColours();
juce::Colour defaultMainColour();
juce::Colour defaultSecondColour();
/** Sets the current theme's main (accent) and second colours, and the data colours made from them.
    Transparent: the theme's own. Does nothing in themes without custom colours. Repaint editors after this
    (and call LookAndFeel::refreshColours). */
void setCustomColours (juce::Colour main, juce::Colour second);

juce::Colour forCategory (Category c);
juce::Colour forNode (const Node& n);

/** Scales text, buttons and chrome without changing plot views or knobs. */
inline constexpr float kMinUiScale = 0.75f;
inline constexpr float kMaxUiScale = 2.0f;
inline constexpr float kDefaultUiScale = 1.10f;

float uiScale();
void setUiScale (float scale);
inline int scaled (int px) { return juce::roundToInt ((float) px * uiScale()); }
inline float scaled (float px) { return px * uiScale(); }

void ensureFonts();
juce::Font font (float height, bool bold = false);
juce::Font mono (float height);
float monoCharWidth (const juce::Font& f);

//==============================================================================
// Shapes that follow the theme's corner style. Drop-in replacements for Graphics::fillRoundedRectangle
// and drawRoundedRectangle: `radius` is what a rounded theme would use.

juce::Path boxPath (juce::Rectangle<float> r, float radius);
void fillBox (juce::Graphics& g, juce::Rectangle<float> r, float radius);
void fillBox (juce::Graphics& g, float x, float y, float w, float h, float radius);
void strokeBox (juce::Graphics& g, juce::Rectangle<float> r, float radius, float thickness);

/** Strokes a path with the theme's glow behind it (when the theme glows). */
void strokeGlow (juce::Graphics& g, const juce::Path& p, juce::Colour colour, float thickness, float glowScale = 1.0f);

/** Draws one cycle of a wave into `area`, scaled so that +-scale fills the height. */
void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const float* data, int count, float scale,
               juce::Colour colour, float thickness);

/** A small section header such as "PARAMETERS". `mark`: the theme's title mark (off beside a fold arrow). */
void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                       juce::Colour colour = {}, bool mark = true);
int sectionTitleWidth (const juce::String& title, bool mark = true);

/** A fold arrow: pointing down when open, right when folded. */
void drawDisclosure (juce::Graphics& g, juce::Rectangle<float> box, bool open, juce::Colour colour);

/** The background of a plot (wave view, harmonics): fill, grid texture and decoration, per theme. */
void drawPlotBackground (juce::Graphics& g, juce::Rectangle<float> r, float radius);
/** Decoration drawn over a plot: HUD brackets, scanlines. */
void drawPlotOverlay (juce::Graphics& g, juce::Rectangle<float> r);

/** One harmonic bar in the theme's bar style. `t` is 0..1 across the spectrum (for gradients). */
void drawBar (juce::Graphics& g, juce::Rectangle<float> bar, juce::Colour colour, float t, float floorY);

/** One harmonic in a spectrum: its height (0..1 of the plot), its loudness (0..1, for level tints) and opacity. */
struct SpectrumBar
{
    float height = 0.0f, level = 0.0f, alpha = 1.0f;
};

/** A whole spectrum: bars.size() equal slots across `area`, in the theme's bar style and tint.
    `tinted`: false keeps every bar in `colour` (for drawn, edited spectra). */
void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> area, const std::vector<SpectrumBar>& bars,
                   juce::Colour colour, bool tinted = true);

/** The colour of harmonic `index` (0-based) of `count` at loudness `level`, in the theme's tint. */
juce::Colour spectrumColour (int index, int count, float level, juce::Colour accentColour);

/** One cycle of the main wave in the theme's trace style. `cycle` spans exactly one cycle (phase 0..1).
    `frames`/`numFrames`/`frame`: every frame of the table, for the ghost trace (may be null). */
struct TraceData
{
    const float* wave = nullptr;
    int count = 0;
    float scale = 1.0f;
    const float* frames = nullptr;
    int numFrames = 0, frame = 0;
};
void drawTrace (juce::Graphics& g, juce::Rectangle<float> cycle, const TraceData& data, juce::Colour colour);

/** A panel's background (the formula bar, the palette, the synth strip...), in the theme's panel style.
    `edges`: which sides border other panels (juce::Rectangle sides as flags: 1 top, 2 left, 4 bottom, 8 right). */
void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, int edges = 0);
/** A group box inside a panel (a synth section). */
void drawGroup (juce::Graphics& g, juce::Rectangle<float> r, float radius);

/** The logo mark (a phase circle with one cycle of a wave through it), filling `area`'s square. */
void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour c1, juce::Colour c2);
/** Mark + "FunctionDesigner²" wordmark, left-aligned in `area`. Returns the width used. */
float drawLogo (juce::Graphics& g, juce::Rectangle<float> area);
float logoWidth (float height);

/** The rule under the top bar: a hairline with the theme's accent decoration. */
void drawHeaderRule (juce::Graphics& g, juce::Rectangle<float> line);

//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    /** Takes the theme's current colours (after setCustomColours). */
    void refreshColours();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                           float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h, bool ticked,
                      bool isEnabled, bool isMouseOverButton, bool isButtonDown) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool isMouseOverButton, bool isButtonDown) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;
};

} // namespace fd2::theme
