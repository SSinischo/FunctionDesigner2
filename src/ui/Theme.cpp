#include "Theme.h"

#include "BinaryData.h"

#include <map>

namespace fd2::theme
{

namespace
{
    struct Cats
    {
        juce::uint32 oscillator, shaper, combiner, motion, phase, spectral, layer, effect, math, logic, op, variable, constant;
    };

    struct FontRef
    {
        const char* data;
        int size;
    };

    struct Def
    {
        const char* id;
        const char* name;
        const char* tagline;

        juce::uint32 background, panel, panelRaised, outline, text, textDim, textFaint;
        juce::uint32 accent, accent2, accentBlue, onAccent, warning, danger, selection;
        juce::uint32 param, myBlocks, playing, number, empty;
        juce::uint32 keyWhite, keyBlack, keyLine;
        Cats cats;

        bool light;
        Corner corner;
        float radiusScale, glow, waveFill;
        bool brackets, scanlines;
        Grid grid;
        Bars bars;
        float titleTracking;
        bool titleMark;

        FontRef sans, sansBold, mono;
        float sansScale, monoScale;

        // Later additions: the themes above them leave these at their defaults.
        Knob knob = Knob::Arc;
        Panels panels = Panels::Flat;
        Trace trace = Trace::Line;
        Tint tint = Tint::Accent;
        juce::uint32 screen = 0;                    // 0: the background
        std::array<juce::uint32, 6> data {};        // all 0: taken from the categories
        bool customColours = false;                 // the main and second colours can be picked
        bool secondControls = false;                // knobs and sliders in the second colour
        bool details = false;                       // lab-panel details
    };

    const std::vector<Def>& defs()
    {
        using namespace BinaryData;
        static const std::vector<Def> list {
            // VECTOR: an instrument HUD. Cyan light on blue-black glass, chamfered plates, corner brackets.
            { "vector", "Vector", "Instrument HUD",
              0xff05080d, 0xff0a0f16, 0xff111a26, 0xff1d2b3b, 0xffdcecf7, 0xff7f97ad, 0xff4b6075,
              0xff3ee8ff, 0xff3b7bff, 0xff8fa8ff, 0xff04121a, 0xffffb020, 0xffff4d5e, 0xff2f7dff,
              0xff3ee8c4, 0xffffd37a, 0xff8f9bff, 0xffc4d4e2, 0xff4b6075,
              0xffc6d3df, 0xff0a0f16, 0xff4b6075,
              { 0xffffc857, 0xffff7a59, 0xffff5fa2, 0xffb6f35c, 0xff3ee8ff, 0xff9d8cff, 0xffe07bff,
                0xff2fe0c0, 0xffb28cff, 0xff6ff0d8, 0xff9fb3c8, 0xff6aa8ff, 0xff8fd8ff },
              false, Corner::Chamfer, 1.0f, 0.55f, 0.0f, true, false, Grid::Lines, Bars::Segmented, 0.14f, true,
              { OxaniumMedium_ttf, OxaniumMedium_ttfSize }, { OxaniumBold_ttf, OxaniumBold_ttfSize },
              { JetBrainsMonoRegular_ttf, JetBrainsMonoRegular_ttfSize }, 1.08f, 0.98f },

            // LUMEN: a drafting table. Ink on paper-white, ultramarine traces, graph-paper plots.
            { "lumen", "Lumen", "Drafting paper (light)",
              0xffe8ebee, 0xfff6f7f9, 0xffffffff, 0xffcdd3da, 0xff12161c, 0xff58616e, 0xff8d96a3,
              0xff1f5bff, 0xff00a3b4, 0xff7a3cff, 0xffffffff, 0xffd97706, 0xffdc2626, 0xff1f5bff,
              0xff2b8a3e, 0xffb7791f, 0xff5f3dc4, 0xff343a40, 0xffadb5bd,
              0xffffffff, 0xff1d2228, 0xff9aa3ad,
              { 0xffc27c00, 0xffd9480f, 0xffc2255c, 0xff5c940d, 0xff0b7285, 0xff6741d9, 0xff9c36b5,
                0xff087f5b, 0xff7048e8, 0xff0c8599, 0xff495057, 0xff1c7ed6, 0xff1971c2 },
              true, Corner::Round, 0.8f, 0.0f, 0.1f, false, false, Grid::Paper, Bars::Solid, 0.14f, false,
              { ManropeMedium_ttf, ManropeMedium_ttfSize }, { ManropeBold_ttf, ManropeBold_ttfSize },
              { FiraCodeRegular_ttf, FiraCodeRegular_ttfSize }, 1.0f, 0.95f },

            // STUDIO: warm hardware. Charcoal and cream, muted brass and sage, recessed wells, LED rings and LED-matrix
            // spectra that run green to red by level.
            { "studio", "Studio", "Warm hardware, LED meters",
              0xff161513, 0xff1e1d1a, 0xff282622, 0xff3a3732, 0xffece6da, 0xffa59d8f, 0xff6e675c,
              0xffdcb87a, 0xff8fb3a0, 0xff8fa9c7, 0xff1a1814, 0xffe39a5b, 0xffd9645a, 0xff6d8fb3,
              0xff9cc3a6, 0xffe0c891, 0xffb3a4d6, 0xffd8d0c2, 0xff6e675c,
              0xffe6dfd2, 0xff1a1916, 0xff6e675c,
              { 0xffdcb87a, 0xffd98e6a, 0xffc98aa0, 0xffa8c07e, 0xff86b8c4, 0xffa59bd0, 0xffc29bc8,
                0xff8fbfae, 0xffb4a6d0, 0xff93c5b9, 0xffb0a898, 0xff8fa9c7, 0xffa7c1d6 },
              false, Corner::Round, 0.7f, 0.0f, 0.0f, false, false, Grid::Plain, Bars::Leds, 0.1f, false,
              { ManropeMedium_ttf, ManropeMedium_ttfSize }, { ManropeBold_ttf, ManropeBold_ttfSize },
              { JetBrainsMonoRegular_ttf, JetBrainsMonoRegular_ttfSize }, 1.0f, 0.98f,
              Knob::Leds, Panels::Wells, Trace::Line, Tint::Level, 0xff0f0e0d,
              { 0xff7fae8a, 0xffa6bf7a, 0xffd4c070, 0xffdcab68, 0xffd9895f, 0xffcf6a5a } },

            // FOLIO: an editorial notebook. Warm paper, ink and one red pencil; ruled plots, hairline spectra,
            // sample stems, serif headings, no boxes: sections are divided by rules.
            { "folio", "Folio", "Editorial notebook (light)",
              0xffefebe3, 0xfff7f4ee, 0xfffffdf9, 0xffd6cfc2, 0xff1d1b18, 0xff5f594f, 0xff958d80,
              0xff1f2a44, 0xffc2462e, 0xff3c5a99, 0xfffffdf9, 0xffb86a12, 0xffb3261e, 0xff3c5a99,
              0xff2f7a55, 0xff9a6a12, 0xff6a4c9c, 0xff2d2a26, 0xffb5ad9f,
              0xfffffdf9, 0xff24221f, 0xffb5ad9f,
              { 0xffa86a00, 0xffc2462e, 0xffa8325e, 0xff4f7a1f, 0xff16707a, 0xff5a4aa8, 0xff8a3a9a,
                0xff1f7a5c, 0xff5d48b0, 0xff127a80, 0xff5f594f, 0xff2f5fa8, 0xff28628f },
              true, Corner::Sharp, 0.0f, 0.0f, 0.0f, false, false, Grid::Ruled, Bars::Hairline, 0.16f, false,
              { IBMPlexSansRegular_ttf, IBMPlexSansRegular_ttfSize }, { SourceSerif4SemiBold_ttf, SourceSerif4SemiBold_ttfSize },
              { IBMPlexMonoRegular_ttf, IBMPlexMonoRegular_ttfSize }, 1.0f, 0.98f,
              Knob::Dot, Panels::Rules, Trace::Samples, Tint::Accent, 0xfffffdf9,
              { 0xff1f2a44, 0xff3c5a99, 0xff16707a, 0xff9a6a12, 0xffc2462e, 0xffa8325e } },

            // SLATE: a neutral pro tool. Mid-grey, almost no colour in the chrome; colour is kept for data:
            // a hue per octave in the spectrum, two colours either side of zero in the wave, pie knobs.
            { "slate", "Slate", "Neutral, colour for data",
              0xff1f2124, 0xff272a2e, 0xff31353a, 0xff3b3f45, 0xffe3e5e8, 0xff9aa0a8, 0xff6b7179,
              0xff8cb4d9, 0xffd9a38c, 0xff9fb7d0, 0xff16181b, 0xffe0b36a, 0xffe07a6e, 0xff5a7ea6,
              0xff8fc4a8, 0xffdcc58c, 0xffb8a6dc, 0xffc5cad1, 0xff6b7179,
              0xffd9dde2, 0xff1c1e21, 0xff6b7179,
              { 0xffd8b56e, 0xffd98f74, 0xffcc8fae, 0xffa6c486, 0xff7fbcc9, 0xffa6a0d8, 0xffc4a0d0,
                0xff86c2b0, 0xffb3a6d9, 0xff8cc8bf, 0xffaab0b8, 0xff8cb4d9, 0xffa8c4dc },
              false, Corner::Round, 1.2f, 0.0f, 0.0f, false, false, Grid::Lines, Bars::Solid, 0.06f, false,
              { InterRegular_ttf, InterRegular_ttfSize }, { InterSemiBold_ttf, InterSemiBold_ttfSize },
              { GeistMonoRegular_ttf, GeistMonoRegular_ttfSize }, 1.0f, 0.98f,
              Knob::Pie, Panels::Flat, Trace::Split, Tint::Octave, 0xff1a1c1f,
              { 0xff7fa7d0, 0xff7fbcc0, 0xff9cc48a, 0xffd6bf7a, 0xffd99a78, 0xffc58fb0 } },

            // CONSOLE: a bench instrument. A light grey chassis with raised plates and dark capped knobs; the plots
            // are dark screens set into it, with amber traces, ghosts of the neighbouring frames and outlined bars.
            { "console", "Console", "Bench instrument, dark screens",
              0xffb9b6ae, 0xffcfccc4, 0xffdcd9d2, 0xffa29e95, 0xff1e1d1b, 0xff4f4c46, 0xff6f6b63,
              0xffe5a845, 0xff6fc7b5, 0xff2f6f9e, 0xff1e1d1b, 0xffd9822b, 0xffc0392b, 0xff2f6f9e,
              0xff2e7d57, 0xff8a6410, 0xff5c4a9a, 0xff2a2926, 0xff8a867e,
              0xfff2f0eb, 0xff26251f, 0xff8a867e,
              { 0xff9a6a00, 0xffb0461f, 0xffa33a64, 0xff4a7a1c, 0xff16707a, 0xff5848a0, 0xff86388f,
                0xff1d7457, 0xff5a46a8, 0xff11777c, 0xff4f4c46, 0xff2a5c9e, 0xff27608a },
              true, Corner::Round, 0.6f, 0.3f, 0.0f, false, false, Grid::Graticule, Bars::Outline, 0.12f, false,
              { IBMPlexSansRegular_ttf, IBMPlexSansRegular_ttfSize }, { IBMPlexSansSemiBold_ttf, IBMPlexSansSemiBold_ttfSize },
              { IBMPlexMonoRegular_ttf, IBMPlexMonoRegular_ttfSize }, 1.0f, 0.98f,
              Knob::Cap, Panels::Raised, Trace::Line, Tint::Level, 0xff15171a,
              { 0xff5fbf8a, 0xff8fcc6a, 0xffc8cc5a, 0xffe5b045, 0xffe58a3c, 0xffe0603a } },

            // NOCTURNE: sunrise over black. Black cards with a faint shine of the main colour, a sunrise amber for the
            // sound and a dawn rose for the controls; the spectrum is soft pins that warm from mauve to gold with level,
            // the wave a soft filled area, dotted plots, fine lab-panel details. Its two colours can be picked.
            { "nocturne", "Nocturne", "Sunrise, soft cards, pins",
              0xff050505, 0xff0c0c0d, 0xff161617, 0xff2a2a2c, 0xffebebec, 0xffa2a2a6, 0xff6c6c71,
              0xffffb85e, 0xffec7f8f, 0xffb0b2ec, 0xff140f0a, 0xffffd36e, 0xffff5252, 0xffffb85e,
              0xffec7f8f, 0xffe6cb94, 0xffb5a8dc, 0xffd2d2d4, 0xff6c6c71,
              0xffe2e2e2, 0xff121213, 0xff6c6c71,
              { 0xffdcbc84, 0xffd99a86, 0xffd49ab4, 0xffaec792, 0xff8cc3cc, 0xffaba6dc, 0xffc8a6d6,
                0xff8fc6b8, 0xffb8acdc, 0xff92cbc4, 0xffa9aebb, 0xff9aaee0, 0xffaac6e0 },
              false, Corner::Round, 1.6f, 0.2f, 0.0f, false, false, Grid::Dots, Bars::Pins, 0.12f, false,
              { SpaceGroteskRegular_ttf, SpaceGroteskRegular_ttfSize }, { SpaceGroteskSemiBold_ttf, SpaceGroteskSemiBold_ttfSize },
              { FiraCodeRegular_ttf, FiraCodeRegular_ttfSize }, 1.1f, 1.04f,
              Knob::Arc, Panels::Cards, Trace::Fill, Tint::Level, 0xff070707,
              { 0xff7d5a69, 0xffb56b7a, 0xffec7f8f, 0xfff49870, 0xffffb85e, 0xffffd690 }, true, true, true },
        };
        return list;
    }

    Cats currentCats {};
    int currentIndex = -1;
    bool fontsPending = false;
    float currentUiScale = kDefaultUiScale;

    juce::Typeface* loadTypeface (FontRef f)
    {
        // Deliberately never freed: typefaces must not be destroyed after JUCE shuts down.
        static auto* cache = new std::map<const void*, juce::Typeface::Ptr>();
        if (f.data == nullptr || f.size <= 0)
            return nullptr;
        auto& slot = (*cache)[f.data];
        if (slot == nullptr)
            slot = juce::Typeface::createSystemTypefaceFor (f.data, (size_t) f.size);
        return slot.get();
    }

    bool isGradient() { return style.bars == Bars::Gradient; }
} // namespace

//==============================================================================
int numThemes() { return (int) defs().size(); }

juce::String themeId (int index)
{
    return defs()[(size_t) juce::jlimit (0, numThemes() - 1, index)].id;
}

juce::String themeName (int index)
{
    return defs()[(size_t) juce::jlimit (0, numThemes() - 1, index)].name;
}

juce::String defaultThemeId() { return "nocturne"; }

int themeIndex (const juce::String& id)
{
    for (int i = 0; i < numThemes(); ++i)
        if (id.equalsIgnoreCase (defs()[(size_t) i].id))
            return i;
    return id.equalsIgnoreCase (defaultThemeId()) ? 0 : themeIndex (defaultThemeId());
}

void apply (const juce::String& id)
{
    apply (themeIndex (id));
}

void apply (int index)
{
    index = juce::jlimit (0, numThemes() - 1, index);
    const auto& d = defs()[(size_t) index];
    currentIndex = index;

    background = juce::Colour (d.background);
    panel = juce::Colour (d.panel);
    panelRaised = juce::Colour (d.panelRaised);
    outline = juce::Colour (d.outline);
    text = juce::Colour (d.text);
    textDim = juce::Colour (d.textDim);
    textFaint = juce::Colour (d.textFaint);
    accent = juce::Colour (d.accent);
    accent2 = juce::Colour (d.accent2);
    accentBlue = juce::Colour (d.accentBlue);
    onAccent = juce::Colour (d.onAccent);
    warning = juce::Colour (d.warning);
    danger = juce::Colour (d.danger);
    selection = juce::Colour (d.selection);
    paramColour = juce::Colour (d.param);
    myBlocksColour = juce::Colour (d.myBlocks);
    playingColour = juce::Colour (d.playing);
    numberColour = juce::Colour (d.number);
    emptyColour = juce::Colour (d.empty);
    keyWhite = juce::Colour (d.keyWhite);
    keyBlack = juce::Colour (d.keyBlack);
    keyLine = juce::Colour (d.keyLine);
    currentCats = d.cats;
    screen = d.screen != 0 ? juce::Colour (d.screen) : background;
    {
        const auto& k = d.cats;
        const std::array<juce::uint32, 6> fromCats { k.variable, k.phase, k.motion, k.oscillator, k.shaper, k.combiner };
        const bool given = d.data[0] != 0;
        for (size_t i = 0; i < dataColours.size(); ++i)
            dataColours[i] = juce::Colour (given ? d.data[i] : fromCats[i]);
    }

    style.id = d.id;
    style.name = d.name;
    style.tagline = d.tagline;
    style.light = d.light;
    style.corner = d.corner;
    style.radiusScale = d.radiusScale;
    style.glow = d.glow;
    style.waveFill = d.waveFill;
    style.brackets = d.brackets;
    style.scanlines = d.scanlines;
    style.grid = d.grid;
    style.bars = d.bars;
    style.tint = d.tint;
    style.knob = d.knob;
    style.panels = d.panels;
    style.trace = d.trace;
    style.titleTracking = d.titleTracking;
    style.titleMark = d.titleMark;
    style.secondControls = d.secondControls;
    style.details = d.details;
    style.sansScale = d.sansScale;
    style.monoScale = d.monoScale;
    style.sans = style.sansBold = style.mono = nullptr;
    fontsPending = true; // loaded on first use: typefaces can't be made before JUCE is running
}

bool hasCustomColours()
{
    return currentIndex >= 0 && defs()[(size_t) currentIndex].customColours;
}

juce::Colour defaultMainColour()
{
    return currentIndex >= 0 ? juce::Colour (defs()[(size_t) currentIndex].accent) : accent;
}

juce::Colour defaultSecondColour()
{
    return currentIndex >= 0 ? juce::Colour (defs()[(size_t) currentIndex].accent2) : accent2;
}

void setCustomColours (juce::Colour main, juce::Colour second)
{
    if (! hasCustomColours())
        return;

    const auto& d = defs()[(size_t) currentIndex];
    main = main.isTransparent() ? juce::Colour (d.accent) : main.withAlpha (1.0f);
    second = second.isTransparent() ? juce::Colour (d.accent2) : second.withAlpha (1.0f);
    accent = main;
    accent2 = second;
    paramColour = second;
    selection = main; // the selection stroke follows the main colour

    // The data ramp runs from the second colour (quiet) to the main one (loud). The theme's own ramp is kept
    // while both colours are its own.
    if (main == juce::Colour (d.accent) && second == juce::Colour (d.accent2))
    {
        for (size_t i = 0; i < dataColours.size(); ++i)
            dataColours[i] = juce::Colour (d.data[i]);
        paramColour = juce::Colour (d.param);
        selection = juce::Colour (d.selection);
    }
    else
    {
        dataColours = { second.withMultipliedBrightness (0.7f), second.withMultipliedBrightness (0.85f), second,
                        second.interpolatedWith (main, 0.5f), main, main.brighter (0.2f) };
    }
}

void ensureFonts()
{
    if (! fontsPending || currentIndex < 0)
        return;
    fontsPending = false;
    const auto& d = defs()[(size_t) currentIndex];
    style.sans = loadTypeface (d.sans);
    style.sansBold = loadTypeface (d.sansBold);
    style.mono = loadTypeface (d.mono);
    juce::Typeface::clearTypefaceCache();
}

namespace
{
    // The default theme starts out applied, so code that runs before an editor (tests, tools) sees a full palette.
    const bool initialised = [] { apply (defaultThemeId()); return true; }();
} // namespace

//==============================================================================
juce::Colour forCategory (Category c)
{
    const auto& k = currentCats;
    switch (c)
    {
        case Category::Oscillator: return juce::Colour (k.oscillator);
        case Category::Shaper:     return juce::Colour (k.shaper);
        case Category::Combiner:   return juce::Colour (k.combiner);
        case Category::Motion:     return juce::Colour (k.motion);
        case Category::Phase:      return juce::Colour (k.phase);
        case Category::Spectral:   return juce::Colour (k.spectral);
        case Category::Layer:      return juce::Colour (k.layer);
        case Category::Effect:     return juce::Colour (k.effect);
        case Category::Math:       return juce::Colour (k.math);
        case Category::Logic:      return juce::Colour (k.logic);
        case Category::Operator:   return juce::Colour (k.op);
        case Category::Variable:   return juce::Colour (k.variable);
        case Category::Constant:   return juce::Colour (k.constant);
    }
    return text;
}

juce::Colour forNode (const Node& n)
{
    const auto& lib = Library::instance();

    switch (n.kind)
    {
        case NodeKind::Number:   return numberColour;
        case NodeKind::Param:    return paramColour;
        case NodeKind::Empty:    return emptyColour;
        case NodeKind::Variable:
            if (auto* v = lib.variable (n.name))
                return forCategory (v->category);
            return forCategory (Category::Variable);
        case NodeKind::Operator:
            if (auto* o = lib.operatorFor (n))
                return forCategory (o->category);
            return forCategory (Category::Operator);
        case NodeKind::Call:
            if (auto* f = lib.function (n.name))
                return forCategory (f->category);
            return forCategory (Category::Math);
    }
    return text;
}

//==============================================================================
float uiScale() { return currentUiScale; }

void setUiScale (float scale)
{
    currentUiScale = juce::jlimit (kMinUiScale, kMaxUiScale, scale);
}

namespace
{
    juce::Font fontUnscaled (float height, bool bold)
    {
        ensureFonts();
        juce::Typeface::Ptr tf = bold ? style.sansBold : style.sans;
        if (tf == nullptr)
        {
            auto options = juce::FontOptions (height);
            return juce::Font (bold ? options.withStyle ("Bold") : options);
        }
        // Sized by the em square, so every typeface matches the system UI font the layout was made with
        // (whose JUCE height is about 4/3 of its em).
        return juce::Font (juce::FontOptions().withTypeface (tf).withPointHeight (height * 0.75f * style.sansScale));
    }
} // namespace

juce::Font font (float height, bool bold)
{
    return fontUnscaled (height * currentUiScale, bold);
}

juce::Font mono (float height)
{
    ensureFonts();
    const float h = height * currentUiScale;
    if (style.mono == nullptr)
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain));
    // As for font(): sized by the em, to match the system monospace font (whose em is its JUCE height).
    return juce::Font (juce::FontOptions().withTypeface (juce::Typeface::Ptr (style.mono)).withPointHeight (h * 0.9f * style.monoScale));
}

float monoCharWidth (const juce::Font& f)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, "MMMMMMMMMMMMMMMMMMMM", 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth() / 20.0f;
}

//==============================================================================
juce::Path boxPath (juce::Rectangle<float> r, float radius)
{
    juce::Path p;
    const float half = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const bool pill = radius >= half * 0.9f && half > 0.0f;

    switch (style.corner)
    {
        case Corner::Round:
            p.addRoundedRectangle (r, juce::jmin (half, pill ? radius : radius * style.radiusScale));
            break;

        case Corner::Sharp:
            p.addRectangle (r);
            break;

        case Corner::Chamfer:
        {
            if (radius < 2.5f || half < 3.0f)
            {
                p.addRectangle (r);
                break;
            }
            // Plates are cut at the top-left and bottom-right; small chips (pills) at every corner.
            const float c = juce::jmin (half * (pill ? 0.7f : 0.8f), pill ? half * 0.7f : juce::jlimit (2.5f, 9.0f, radius * 1.15f * style.radiusScale));
            const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
            p.startNewSubPath (x0 + c, y0);
            p.lineTo (pill ? x1 - c : x1, y0);
            if (pill) p.lineTo (x1, y0 + c);
            p.lineTo (x1, y1 - c);
            p.lineTo (x1 - c, y1);
            p.lineTo (pill ? x0 + c : x0, y1);
            if (pill) p.lineTo (x0, y1 - c);
            p.lineTo (x0, y0 + c);
            p.closeSubPath();
            break;
        }
    }
    return p;
}

void fillBox (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    if (style.corner == Corner::Round)
    {
        const float half = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        const bool pill = radius >= half * 0.9f;
        g.fillRoundedRectangle (r, juce::jmin (half, pill ? radius : radius * style.radiusScale));
    }
    else
        g.fillPath (boxPath (r, radius));
}

void fillBox (juce::Graphics& g, float x, float y, float w, float h, float radius)
{
    fillBox (g, { x, y, w, h }, radius);
}

void strokeBox (juce::Graphics& g, juce::Rectangle<float> r, float radius, float thickness)
{
    g.strokePath (boxPath (r, radius), juce::PathStrokeType (thickness));
}

void strokeGlow (juce::Graphics& g, const juce::Path& p, juce::Colour colour, float thickness, float glowScale)
{
    const float glow = style.glow * glowScale;
    if (glow > 0.01f)
    {
        g.setColour (colour.withMultipliedAlpha (0.07f * glow));
        g.strokePath (p, juce::PathStrokeType (thickness + 9.0f * glow, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour.withMultipliedAlpha (0.14f * glow));
        g.strokePath (p, juce::PathStrokeType (thickness + 4.5f * glow, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour.withMultipliedAlpha (0.3f * glow));
        g.strokePath (p, juce::PathStrokeType (thickness + 1.8f * glow, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const float* data, int count, float scale,
               juce::Colour colour, float thickness)
{
    if (data == nullptr || count < 2 || scale <= 0.0f)
        return;

    juce::Path p;
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;

    for (int i = 0; i <= count; ++i)
    {
        const float v = data[i % count];
        const float x = area.getX() + area.getWidth() * (float) i / (float) count;
        const float y = midY - juce::jlimit (-1.2f, 1.2f, v / scale) * halfH;

        if (i == 0)
            p.startNewSubPath (x, y);
        else
            p.lineTo (x, y);
    }

    strokeGlow (g, p, colour, thickness, area.getHeight() < 60.0f ? 0.4f : 1.0f);
}

//==============================================================================
namespace
{
    juce::Font titleFont()
    {
        return font (11.0f, true).withExtraKerningFactor (style.titleTracking);
    }

    void drawTitleMark (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
    {
        const float s = currentUiScale;
        g.setColour (colour);
        switch (style.corner)
        {
            case Corner::Chamfer:
            {
                juce::Path p;
                p.addTriangle (c.x - 2.0f * s, c.y - 3.5f * s, c.x - 2.0f * s, c.y + 3.5f * s, c.x + 2.5f * s, c.y);
                g.fillPath (p);
                break;
            }
            case Corner::Sharp:  g.fillRect (juce::Rectangle<float> (5.0f * s, 5.0f * s).withCentre (c)); break;
            case Corner::Round:  g.fillEllipse (juce::Rectangle<float> (5.0f * s, 5.0f * s).withCentre (c)); break;
        }
    }
} // namespace

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, juce::Colour colour, bool mark)
{
    if (style.titleMark && mark)
    {
        drawTitleMark (g, { (float) area.getX() + 2.5f * currentUiScale, (float) area.getCentreY() }, accent);
        area.removeFromLeft (scaled (10));
    }
    g.setColour (colour.isTransparent() ? textDim : colour);
    g.setFont (titleFont());
    g.drawText (title.toUpperCase(), area, juce::Justification::centredLeft, true);
}

int sectionTitleWidth (const juce::String& title, bool mark)
{
    return juce::GlyphArrangement::getStringWidthInt (titleFont(), title.toUpperCase()) + (style.titleMark && mark ? scaled (10) : 0);
}

void drawDisclosure (juce::Graphics& g, juce::Rectangle<float> box, bool open, juce::Colour colour)
{
    juce::Path p;
    const auto c = box.getCentre();
    if (open)
    {
        p.startNewSubPath (c.x - 3.5f, c.y - 1.5f);
        p.lineTo (c.x, c.y + 2.0f);
        p.lineTo (c.x + 3.5f, c.y - 1.5f);
    }
    else
    {
        p.startNewSubPath (c.x - 1.5f, c.y - 3.5f);
        p.lineTo (c.x + 2.0f, c.y);
        p.lineTo (c.x - 1.5f, c.y + 3.5f);
    }
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

//==============================================================================
void drawPlotBackground (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    g.setColour (screen);
    fillBox (g, r, radius);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (boxPath (r, radius));

    // A screen set into a lighter (or darker) chassis gets an inner shadow along its top and left edges.
    if (screen != background && screen.getPerceivedBrightness() < panel.getPerceivedBrightness())
    {
        const auto shade = juce::Colours::black.withAlpha (style.light ? 0.45f : 0.3f);
        g.setGradientFill (juce::ColourGradient (shade, 0.0f, r.getY(), shade.withAlpha (0.0f), 0.0f, r.getY() + 7.0f, false));
        g.fillRect (r.withHeight (7.0f));
        g.setGradientFill (juce::ColourGradient (shade.withMultipliedAlpha (0.6f), r.getX(), 0.0f, shade.withAlpha (0.0f), r.getX() + 5.0f, 0.0f, false));
        g.fillRect (r.withWidth (5.0f));
    }

    switch (style.grid)
    {
        case Grid::Plain:
            break;

        case Grid::Ruled:
        {
            // A ruled notebook page: faint blue lines and a red margin.
            g.setColour (accentBlue.withAlpha (0.13f));
            for (float y = r.getY() + 12.0f; y < r.getBottom(); y += 12.0f)
                g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
            if (r.getWidth() > 120.0f && r.getHeight() > 30.0f)
            {
                g.setColour (accent2.withAlpha (0.35f));
                g.fillRect (r.getX() + 22.0f, r.getY(), 1.0f, r.getHeight());
            }
            break;
        }

        case Grid::Lines:
            if (isGradient())
            {
                // A soft light pooled in the middle of the glass.
                juce::ColourGradient pool (accent.withAlpha (0.07f), r.getCentreX(), r.getCentreY(),
                                           accent.withAlpha (0.0f), r.getX(), r.getY(), true);
                g.setGradientFill (pool);
                g.fillRect (r);
                juce::ColourGradient edge (accent2.withAlpha (0.05f), r.getX(), r.getBottom(),
                                           accent2.withAlpha (0.0f), r.getX(), r.getCentreY(), false);
                g.setGradientFill (edge);
                g.fillRect (r);
            }
            else
            {
                // A fine blueprint grid.
                g.setColour (outline.withAlpha (0.22f));
                for (float x = r.getX() + 24.0f; x < r.getRight(); x += 24.0f)
                    g.fillRect (x, r.getY(), 1.0f, r.getHeight());
                for (float y = r.getY() + 24.0f; y < r.getBottom(); y += 24.0f)
                    g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
            }
            break;

        case Grid::Dots:
            g.setColour (outline.brighter (0.15f).withAlpha (0.7f));
            for (float y = r.getY() + 8.0f; y < r.getBottom(); y += 16.0f)
                for (float x = r.getX() + 8.0f; x < r.getRight(); x += 16.0f)
                    g.fillRect (x, y, 1.0f, 1.0f);
            break;

        case Grid::Graticule:
        {
            juce::ColourGradient bloom (accent.withAlpha (0.06f), r.getCentreX(), r.getCentreY(),
                                        accent.withAlpha (0.0f), r.getX(), r.getCentreY(), true);
            g.setGradientFill (bloom);
            g.fillRect (r);
            g.setColour (outline.withAlpha (0.55f));
            const float step = juce::jmax (20.0f, r.getWidth() / 20.0f);
            for (float y = r.getY() + step * 0.5f; y < r.getBottom(); y += step * 0.5f)
                for (float x = r.getX() + step * 0.5f; x < r.getRight(); x += step * 0.5f)
                    g.fillRect (x, y, 1.0f, 1.0f);
            break;
        }

        case Grid::Paper:
            g.setColour (accent.withAlpha (0.05f));
            for (float x = r.getX() + 8.0f; x < r.getRight(); x += 8.0f)
                g.fillRect (x, r.getY(), 1.0f, r.getHeight());
            for (float y = r.getY() + 8.0f; y < r.getBottom(); y += 8.0f)
                g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
            g.setColour (accent.withAlpha (0.08f));
            for (float x = r.getX() + 40.0f; x < r.getRight(); x += 40.0f)
                g.fillRect (x, r.getY(), 1.0f, r.getHeight());
            for (float y = r.getY() + 40.0f; y < r.getBottom(); y += 40.0f)
                g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
            break;
    }
}

void drawPlotOverlay (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (style.details && r.getWidth() > 120.0f && r.getHeight() > 40.0f)
    {
        // Ruler ticks along the sides and the bottom, on the dot grid's rows and columns; every fourth is longer.
        g.setColour (textFaint.withAlpha (0.45f));
        int i = 0;
        for (float y = r.getY() + 8.0f; y < r.getBottom() - 4.0f; y += 16.0f, ++i)
        {
            const float len = i % 4 == 3 ? 5.0f : 3.0f;
            g.fillRect (r.getX(), y, len, 1.0f);
            g.fillRect (r.getRight() - len, y, len, 1.0f);
        }
        i = 0;
        for (float x = r.getX() + 8.0f; x < r.getRight() - 4.0f; x += 16.0f, ++i)
        {
            const float len = i % 4 == 3 ? 5.0f : 3.0f;
            g.fillRect (x, r.getBottom() - len, 1.0f, len);
        }
    }

    if (style.scanlines)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.toNearestInt());
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        for (float y = r.getY(); y < r.getBottom(); y += 3.0f)
            g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
    }

    if (style.brackets)
    {
        const float len = juce::jmin (12.0f, r.getHeight() * 0.25f), inset = 2.5f;
        const auto b = r.reduced (inset);
        juce::Path p;
        auto corner = [&p, len] (juce::Point<float> c, float dx, float dy)
        {
            p.startNewSubPath (c.x + dx * len, c.y);
            p.lineTo (c);
            p.lineTo (c.x, c.y + dy * len);
        };
        corner (b.getTopLeft(), 1.0f, 1.0f);
        corner (b.getTopRight(), -1.0f, 1.0f);
        corner (b.getBottomLeft(), 1.0f, -1.0f);
        corner (b.getBottomRight(), -1.0f, -1.0f);
        g.setColour (accent.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));

        // Ruler ticks along the bottom edge.
        if (r.getWidth() > 200.0f && r.getHeight() > 40.0f)
        {
            g.setColour (accent.withAlpha (0.25f));
            const int n = 32;
            for (int i = 1; i < n; ++i)
            {
                const float x = b.getX() + b.getWidth() * (float) i / (float) n;
                const float h = i % 8 == 0 ? 6.0f : (i % 4 == 0 ? 4.0f : 2.0f);
                g.fillRect (x, b.getBottom() - h, 1.0f, h);
            }
        }
    }
}

void drawBar (juce::Graphics& g, juce::Rectangle<float> bar, juce::Colour colour, float t, float floorY)
{
    juce::ignoreUnused (t);
    switch (style.bars)
    {
        case Bars::Solid:
            if (style.glow > 0.01f)
            {
                g.setColour (colour.withMultipliedAlpha (0.18f * style.glow));
                g.fillRect (bar.expanded (1.5f, 1.5f));
            }
            g.setColour (colour);
            g.fillRect (bar);
            break;

        case Bars::Segmented:
        {
            g.setColour (colour);
            const float seg = 3.0f, gap = 1.0f;
            for (float y = floorY; y > bar.getY() + 0.5f; y -= seg + gap)
            {
                const float top = juce::jmax (bar.getY(), y - seg);
                g.fillRect (bar.getX(), top, bar.getWidth(), y - top);
            }
            g.setColour (colour.brighter (0.5f));
            g.fillRect (bar.getX(), bar.getY(), bar.getWidth(), juce::jmin (1.5f, bar.getHeight()));
            break;
        }

        case Bars::Stem:
        {
            const float cx = bar.getCentreX();
            g.setColour (colour.withMultipliedAlpha (0.8f));
            g.fillRect (cx - 0.6f, bar.getY(), 1.2f, floorY - bar.getY());
            const float d = juce::jlimit (3.0f, 6.0f, bar.getWidth() * 0.6f);
            g.setColour (colour);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ cx, bar.getY() }));
            break;
        }

        case Bars::Gradient:
        {
            juce::ColourGradient grad (colour, 0.0f, bar.getY(), colour.withMultipliedAlpha (0.18f), 0.0f, floorY, false);
            g.setGradientFill (grad);
            g.fillRect (bar);
            g.setColour (colour.brighter (0.3f));
            g.fillRect (bar.getX(), bar.getY(), bar.getWidth(), juce::jmin (1.5f, bar.getHeight()));
            break;
        }
    }
}

//==============================================================================
namespace
{
    /** A colour from the data ramp, 0..1 low to high. */
    juce::Colour ramp (float x)
    {
        x = juce::jlimit (0.0f, 1.0f, x) * (float) (dataColours.size() - 1);
        const int k = juce::jmin ((int) dataColours.size() - 2, (int) x);
        return dataColours[(size_t) k].interpolatedWith (dataColours[(size_t) k + 1], x - (float) k);
    }

    /** The octave band of harmonic `index` (0-based): 1 | 2-3 | 4-7 | 8-15 | 16-31 | 32+. */
    int octaveBand (int index)
    {
        int band = 0;
        for (int h = index + 1; h > 1 && band < (int) dataColours.size() - 1; h >>= 1)
            ++band;
        return band;
    }
} // namespace

juce::Colour spectrumColour (int index, int count, float level, juce::Colour accentColour)
{
    switch (style.tint)
    {
        case Tint::Octave: return dataColours[(size_t) octaveBand (index)];
        case Tint::Level:  return ramp (level);
        case Tint::Accent: break;
    }
    if (isGradient())
        return accent.interpolatedWith (accent2, count > 1 ? (float) index / (float) (count - 1) : 0.0f);
    return accentColour;
}

void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> area, const std::vector<SpectrumBar>& bars,
                   juce::Colour colour, bool tinted)
{
    const int n = (int) bars.size();
    if (n == 0 || area.isEmpty())
        return;

    const float barW = area.getWidth() / (float) n;
    const float floorY = area.getBottom();
    const float gap = style.bars == Bars::Pins ? 0.0f : 1.0f; // space between neighbouring bars
    auto colourOf = [&] (int h)
    {
        const auto& b = bars[(size_t) h];
        return (tinted ? spectrumColour (h, n, b.level, colour) : colour).withMultipliedAlpha (b.alpha);
    };

    if (style.bars == Bars::Envelope)
    {
        // The outline through the tops of the bars, filled down to the floor, with faint stems and a dot per harmonic.
        juce::Path line;
        for (int h = 0; h < n; ++h)
        {
            const float x = area.getX() + ((float) h + 0.5f) * barW;
            const float y = floorY - juce::jlimit (0.0f, 1.0f, bars[(size_t) h].height) * area.getHeight();
            if (h == 0)
                line.startNewSubPath (area.getX(), y);
            line.lineTo (x, y);
        }
        line.lineTo (area.getRight(), floorY - juce::jlimit (0.0f, 1.0f, bars.back().height) * area.getHeight());

        juce::Path fill (line);
        fill.lineTo (area.getRight(), floorY);
        fill.lineTo (area.getX(), floorY);
        fill.closeSubPath();

        // Level tints run up the plot (cool at the floor, warm at the top); the others run across it.
        juce::ColourGradient grad;
        if (tinted && style.tint == Tint::Level)
        {
            grad = juce::ColourGradient (ramp (0.0f), 0.0f, floorY, ramp (1.0f), 0.0f, area.getY(), false);
            for (int i = 1; i < (int) dataColours.size() - 1; ++i)
                grad.addColour ((double) i / (double) (dataColours.size() - 1), dataColours[(size_t) i]);
        }
        else if (tinted && style.tint == Tint::Octave)
        {
            grad = juce::ColourGradient (dataColours[0], area.getX(), 0.0f, dataColours.back(), area.getRight(), 0.0f, false);
            for (int band = 1; band < (int) dataColours.size() - 1; ++band)
                grad.addColour (juce::jlimit (0.0, 1.0, ((double) (1 << band) - 1.0) / (double) n), dataColours[(size_t) band]);
        }
        else
        {
            grad = juce::ColourGradient (colour, 0.0f, area.getY(), colour, 0.0f, floorY, false);
        }

        auto faded = grad;
        faded.multiplyOpacity (0.22f);
        g.setGradientFill (faded);
        g.fillPath (fill);

        for (int h = 0; h < n; ++h)
        {
            const float height = juce::jlimit (0.0f, 1.0f, bars[(size_t) h].height) * area.getHeight();
            if (height < 1.0f)
                continue;
            const float x = area.getX() + ((float) h + 0.5f) * barW;
            g.setColour (colourOf (h).withMultipliedAlpha (0.35f));
            g.fillRect (x - 0.5f, floorY - height, 1.0f, height);
        }

        g.setGradientFill (grad);
        g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int h = 0; h < n; ++h)
        {
            const float height = juce::jlimit (0.0f, 1.0f, bars[(size_t) h].height) * area.getHeight();
            if (height < 1.0f)
                continue;
            const float d = juce::jlimit (2.5f, 4.5f, barW * 0.35f);
            g.setColour (colourOf (h));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ area.getX() + ((float) h + 0.5f) * barW, floorY - height }));
        }
        return;
    }

    if (style.bars == Bars::Leds)
    {
        // An LED matrix: every column has its unlit LEDs; lit ones run green to red up the column (with a level tint).
        const float d = juce::jlimit (2.0f, 6.0f, barW - 3.0f);
        const float step = d + juce::jmax (1.5f, d * 0.35f);
        const int rows = juce::jmax (1, (int) (area.getHeight() / step));
        for (int h = 0; h < n; ++h)
        {
            const float cx = area.getX() + ((float) h + 0.5f) * barW;
            const float lit = juce::jlimit (0.0f, 1.0f, bars[(size_t) h].height) * (float) rows;
            const auto c = colourOf (h);
            for (int row = 0; row < rows; ++row)
            {
                const auto led = juce::Rectangle<float> (d, d).withCentre ({ cx, floorY - step * ((float) row + 0.5f) });
                if ((float) row + 0.5f <= lit)
                {
                    const auto lc = tinted && style.tint == Tint::Level ? ramp ((float) row / (float) juce::jmax (1, rows - 1)).withMultipliedAlpha (bars[(size_t) h].alpha)
                                                                        : c;
                    g.setColour (lc);
                }
                else
                {
                    g.setColour (outline.withAlpha (style.light ? 0.5f : 0.35f));
                }
                g.fillRoundedRectangle (led, d * 0.3f);
            }
        }
        return;
    }

    for (int h = 0; h < n; ++h)
    {
        const float height = juce::jlimit (0.0f, 1.0f, bars[(size_t) h].height) * area.getHeight();
        if (height <= 0.5f)
            continue;

        const auto bar = juce::Rectangle<float> (area.getX() + (float) h * barW + gap * 0.5f, floorY - height, juce::jmax (1.0f, barW - gap), height);
        const auto c = colourOf (h);
        const float t = n > 1 ? (float) h / (float) (n - 1) : 0.0f;

        switch (style.bars)
        {
            case Bars::Outline:
                g.setColour (c.withMultipliedAlpha (0.14f));
                g.fillRect (bar);
                g.setColour (c);
                g.drawRect (bar, 1.0f);
                g.fillRect (bar.getX(), bar.getY(), bar.getWidth(), juce::jmin (2.0f, bar.getHeight()));
                break;

            case Bars::Pins:
            {
                // A soft column fading to the floor, a fine stem and a dot on top.
                const float cx = bar.getCentreX();
                const float w = juce::jmax (1.5f, barW);
                g.setGradientFill (juce::ColourGradient (c.withMultipliedAlpha (0.3f), 0.0f, bar.getY(), c.withMultipliedAlpha (0.02f), 0.0f, floorY, false));
                g.fillRect (juce::Rectangle<float> (cx - w * 0.5f, bar.getY(), w, height));
                g.setColour (c.withMultipliedAlpha (0.55f));
                g.fillRect (cx - 0.5f, bar.getY(), 1.0f, height);
                const float d = juce::jlimit (2.5f, 5.0f, barW * 0.4f);
                g.setColour (c);
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ cx, bar.getY() }));
                break;
            }

            case Bars::Hairline:
            {
                const float cx = bar.getCentreX();
                g.setColour (c);
                g.fillRect (cx - 0.5f, bar.getY(), 1.0f, height);
                g.fillRect (cx - juce::jmin (3.0f, barW * 0.35f), bar.getY(), juce::jmin (6.0f, barW * 0.7f), 1.5f);
                break;
            }

            case Bars::Solid:
            case Bars::Segmented:
            case Bars::Stem:
            case Bars::Gradient:
            case Bars::Leds:
            case Bars::Envelope:
                drawBar (g, bar, c, t, floorY);
                break;
        }
    }
}

void drawTrace (juce::Graphics& g, juce::Rectangle<float> cycle, const TraceData& d, juce::Colour colour)
{
    if (d.wave == nullptr || d.count < 2 || d.scale <= 0.0f)
        return;

    const float midY = cycle.getCentreY(), halfH = cycle.getHeight() * 0.5f;
    auto yFor = [&] (float v) { return midY - juce::jlimit (-1.2f, 1.2f, v / d.scale) * halfH; };
    auto pathFor = [&] (const float* w)
    {
        juce::Path p;
        for (int i = 0; i <= d.count; ++i)
        {
            const float x = cycle.getX() + cycle.getWidth() * (float) i / (float) d.count;
            const float y = yFor (w[i % d.count]);
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        return p;
    };
    const auto main = pathFor (d.wave);
    auto area = main;
    area.lineTo (cycle.getRight(), midY);
    area.lineTo (cycle.getX(), midY);
    area.closeSubPath();

    switch (style.trace)
    {
        case Trace::Line:
            break;

        case Trace::Fill:
        {
            juce::ColourGradient grad (colour.withAlpha (0.42f), 0.0f, cycle.getY(), colour.withAlpha (0.42f), 0.0f, cycle.getBottom(), false);
            grad.addColour (0.5, colour.withAlpha (0.04f));
            g.setGradientFill (grad);
            g.fillPath (area);
            break;
        }

        case Trace::Split:
        {
            // Above zero in the accent, below in the second colour, each faintly filled.
            for (int half = 0; half < 2; ++half)
            {
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion ((half == 0 ? cycle.withBottom (midY) : cycle.withTop (midY)).expanded (4.0f, 0.0f).toNearestInt());
                const auto c = half == 0 ? colour : accent2;
                g.setColour (c.withAlpha (0.2f));
                g.fillPath (area);
                g.setColour (c);
                g.strokePath (main, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            return;
        }

        case Trace::Ghosts:
        {
            // The frames either side of this one, fading with distance: behind in the second colour, ahead in the first.
            if (d.frames != nullptr && d.numFrames > 1)
            {
                const int step = juce::jmax (1, d.numFrames / 24);
                for (int k = 6; k >= 1; --k)
                    for (int dir : { -1, 1 })
                    {
                        const int f = d.frame + dir * k * step;
                        if (f < 0 || f >= d.numFrames)
                            continue;
                        const auto c = dir < 0 ? accent2 : colour;
                        g.setColour (c.withAlpha (0.32f * (1.0f - (float) k / 7.0f)));
                        g.strokePath (pathFor (d.frames + (size_t) f * (size_t) d.count), juce::PathStrokeType (1.0f));
                    }
            }
            break;
        }

        case Trace::Samples:
        {
            // Sample stems: a lollipop every 1/48 of the cycle, under a thin line.
            const int samples = 48;
            for (int s = 0; s < samples; ++s)
            {
                const float x = cycle.getX() + cycle.getWidth() * ((float) s + 0.5f) / (float) samples;
                const float y = yFor (d.wave[(int) (((float) s + 0.5f) / (float) samples * (float) d.count) % d.count]);
                g.setColour (accent2.withAlpha (0.55f));
                g.fillRect (x - 0.5f, juce::jmin (y, midY), 1.0f, std::abs (y - midY));
                g.setColour (accent2);
                g.fillEllipse (juce::Rectangle<float> (4.5f, 4.5f).withCentre ({ x, y }));
            }
            g.setColour (colour);
            g.strokePath (main, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
        }
    }

    strokeGlow (g, main, colour, 2.0f, 1.0f);
}

namespace
{
    /** A machined edge: a faint line of the main colour along the top of a card, fading out towards its corners. */
    void drawLitEdge (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        const float inset = juce::jmin (r.getWidth() * 0.25f, radius * style.radiusScale);
        const auto line = juce::Rectangle<float> (r.getX() + inset, r.getY() + 1.0f, r.getWidth() - inset * 2.0f, 1.0f);
        if (line.getWidth() < 8.0f)
            return;
        const auto lit = accent.withAlpha (0.16f);
        juce::ColourGradient grad (lit.withAlpha (0.0f), line.getX(), 0.0f, lit.withAlpha (0.0f), line.getRight(), 0.0f, false);
        grad.addColour (0.2, lit);
        grad.addColour (0.8, lit);
        g.setGradientFill (grad);
        g.fillRect (line);
    }

    /** A faint shine of the main colour washing down from the top of a card, as if lit from above. */
    void drawShine (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (boxPath (r, radius));
        const float h = juce::jmin (r.getHeight() * 0.7f, 90.0f);
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.06f), 0.0f, r.getY(), accent.withAlpha (0.0f), 0.0f, r.getY() + h, false));
        g.fillRect (r.withHeight (h));
    }
} // namespace

void drawPanel (juce::Graphics& g, juce::Rectangle<int> bounds, int edges)
{
    juce::ignoreUnused (edges);
    const auto r = bounds.toFloat();

    switch (style.panels)
    {
        case Panels::Flat:
            g.setColour (panel);
            g.fillRect (bounds);
            break;

        case Panels::Cards:
        {
            g.setColour (background);
            g.fillRect (bounds);
            const auto card = r.reduced (2.5f);
            g.setColour (juce::Colours::black.withAlpha (style.light ? 0.06f : 0.3f));
            fillBox (g, card.translated (0.0f, 1.5f), 9.0f);
            g.setColour (panel);
            fillBox (g, card, 9.0f);
            if (style.details)
                drawShine (g, card, 9.0f);
            g.setColour (outline.withAlpha (0.55f));
            strokeBox (g, card.reduced (0.5f), 9.0f, 1.0f);
            if (style.details)
                drawLitEdge (g, card, 9.0f);
            break;
        }

        case Panels::Wells:
        {
            // Recessed: a shadow falls in from the top and left, a faint light catches the bottom edge.
            g.setColour (panel);
            g.fillRect (bounds);
            const auto shade = juce::Colours::black.withAlpha (style.light ? 0.1f : 0.45f);
            g.setGradientFill (juce::ColourGradient (shade, 0.0f, r.getY(), shade.withAlpha (0.0f), 0.0f, r.getY() + 9.0f, false));
            g.fillRect (r.withHeight (9.0f));
            g.setGradientFill (juce::ColourGradient (shade.withMultipliedAlpha (0.6f), r.getX(), 0.0f, shade.withAlpha (0.0f), r.getX() + 6.0f, 0.0f, false));
            g.fillRect (r.withWidth (6.0f));
            g.setColour (juce::Colours::white.withAlpha (style.light ? 0.5f : 0.04f));
            g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
            break;
        }

        case Panels::Rules:
            g.setColour (background);
            g.fillRect (bounds);
            g.setColour (outline);
            g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
            break;

        case Panels::Raised:
        {
            // A plate: lit from above, a dark edge below.
            g.setGradientFill (juce::ColourGradient (panelRaised, 0.0f, r.getY(), panel, 0.0f, r.getBottom(), false));
            g.fillRect (bounds);
            g.setColour (juce::Colours::white.withAlpha (style.light ? 0.6f : 0.07f));
            g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
            g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
            g.setColour (juce::Colours::black.withAlpha (style.light ? 0.22f : 0.5f));
            g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
            g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
            break;
        }
    }
}

void drawGroup (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    switch (style.panels)
    {
        case Panels::Flat:
            g.setColour (panelRaised);
            fillBox (g, r, radius);
            break;

        case Panels::Cards:
            g.setColour (panelRaised);
            fillBox (g, r, radius);
            g.setColour (outline.withAlpha (0.5f));
            strokeBox (g, r.reduced (0.5f), radius, 1.0f);
            if (style.details)
                drawLitEdge (g, r, radius);
            break;

        case Panels::Wells:
        {
            g.setColour (style.light ? panel.darker (0.04f) : background);
            fillBox (g, r, radius);
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (boxPath (r, radius));
            const auto shade = juce::Colours::black.withAlpha (style.light ? 0.12f : 0.5f);
            g.setGradientFill (juce::ColourGradient (shade, 0.0f, r.getY(), shade.withAlpha (0.0f), 0.0f, r.getY() + 6.0f, false));
            g.fillRect (r.withHeight (6.0f));
            g.setColour (juce::Colours::white.withAlpha (style.light ? 0.6f : 0.05f));
            g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
            break;
        }

        case Panels::Rules:
            g.setColour (outline);
            g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
            break;

        case Panels::Raised:
        {
            g.setGradientFill (juce::ColourGradient (panelRaised.brighter (style.light ? 0.04f : 0.06f), 0.0f, r.getY(), panelRaised.darker (0.05f), 0.0f, r.getBottom(), false));
            fillBox (g, r, radius);
            g.setColour (juce::Colours::white.withAlpha (style.light ? 0.7f : 0.08f));
            g.fillRect (r.getX() + radius * 0.5f, r.getY(), r.getWidth() - radius, 1.0f);
            g.setColour (juce::Colours::black.withAlpha (style.light ? 0.25f : 0.55f));
            strokeBox (g, r.reduced (0.5f), radius, 1.0f);
            break;
        }
    }
}

//==============================================================================
void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour c1, juce::Colour c2)
{
    const float s = juce::jmin (area.getWidth(), area.getHeight());
    const auto box = area.withSizeKeepingCentre (s, s);
    const auto c = box.getCentre();
    const float R = s * 0.40f;
    const float line = juce::jmax (1.2f, s * 0.055f);

    juce::ColourGradient grad (c1, box.getX(), box.getBottom(), c2, box.getRight(), box.getY(), false);

    // The unit circle, with ticks at 0, 90, 180 and 270 degrees.
    juce::Path ring;
    ring.addEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    juce::Path ticks;
    for (int q = 0; q < 4; ++q)
    {
        const float a = juce::MathConstants<float>::halfPi * (float) q;
        const auto p0 = c.getPointOnCircumference (R + line * 0.9f, a);
        const auto p1 = c.getPointOnCircumference (R + line * 2.6f, a);
        ticks.startNewSubPath (p0);
        ticks.lineTo (p1);
    }

    // One cycle of a sine across the diameter.
    juce::Path wave;
    const float amp = R * 0.56f;
    for (int i = 0; i <= 48; ++i)
    {
        const float t = (float) i / 48.0f;
        const juce::Point<float> p (c.x - R + 2.0f * R * t, c.y - amp * std::sin (juce::MathConstants<float>::twoPi * t));
        if (i == 0)
            wave.startNewSubPath (p);
        else
            wave.lineTo (p);
    }

    // The phase point: where the radius at 90 degrees meets the wave's crest.
    const juce::Point<float> dot (c.x - R * 0.5f, c.y - amp);

    g.setGradientFill (grad);
    g.strokePath (ring, juce::PathStrokeType (line * 0.75f));
    if (s >= 20.0f)
        g.strokePath (ticks, juce::PathStrokeType (line * 0.75f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));

    g.setGradientFill (grad);
    g.strokePath (wave, juce::PathStrokeType (line * 1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // A dashed projection from the phase point down to the axis.
    if (s >= 20.0f)
    {
        juce::Path proj, axis;
        axis.startNewSubPath (dot);
        axis.lineTo (dot.x, c.y);
        const float dashes[] = { line * 0.9f, line * 0.9f };
        juce::PathStrokeType (line * 0.6f).createDashedStroke (proj, axis, dashes, 2);
        g.setColour (c2.withAlpha (0.8f));
        g.fillPath (proj);
    }

    const float d = line * 2.0f;
    g.setColour (c2);
    g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (dot));
}

namespace
{
    struct Wordmark
    {
        juce::Font bold, light, sup;
        float wFunction, wDesigner, wSup;
    };

    Wordmark measureWordmark (float height)
    {
        Wordmark w { fontUnscaled (height * 0.62f, true).withExtraKerningFactor (0.02f),
                     fontUnscaled (height * 0.62f, false).withExtraKerningFactor (0.02f),
                     fontUnscaled (height * 0.4f, true), 0, 0, 0 };
        w.wFunction = juce::GlyphArrangement::getStringWidth (w.bold, "Function");
        w.wDesigner = juce::GlyphArrangement::getStringWidth (w.light, "Designer");
        w.wSup = juce::GlyphArrangement::getStringWidth (w.sup, "2");
        return w;
    }
} // namespace

float drawLogo (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float h = area.getHeight();
    const float markSize = h * 0.78f;
    drawLogoMark (g, area.withWidth (markSize).withSizeKeepingCentre (markSize, markSize), accent, accent2);

    const auto w = measureWordmark (h);
    float x = area.getX() + markSize + h * 0.3f;
    const auto row = area.withX (x).withWidth (area.getRight() - x);

    g.setColour (text);
    g.setFont (w.bold);
    g.drawText ("Function", row, juce::Justification::centredLeft, false);
    x += w.wFunction;

    g.setColour (textDim);
    g.setFont (w.light);
    g.drawText ("Designer", row.withX (x), juce::Justification::centredLeft, false);
    x += w.wDesigner + 1.5f;

    g.setColour (accent);
    g.setFont (w.sup);
    g.drawText ("2", juce::Rectangle<float> (x, area.getY() + h * 0.12f, w.wSup + 4.0f, h * 0.45f), juce::Justification::centredLeft, false);
    x += w.wSup;

    return x - area.getX();
}

float logoWidth (float height)
{
    const auto w = measureWordmark (height);
    return height * 0.78f + height * 0.3f + w.wFunction + w.wDesigner + 1.5f + w.wSup;
}

void drawHeaderRule (juce::Graphics& g, juce::Rectangle<float> line)
{
    g.setColour (outline);
    g.fillRect (line.withHeight (1.0f));

    if (isGradient())
    {
        juce::ColourGradient grad (accent.withAlpha (0.0f), line.getX(), 0.0f, accent.withAlpha (0.0f), line.getRight(), 0.0f, false);
        grad.addColour (0.15, accent.withAlpha (0.8f));
        grad.addColour (0.5, accent2.withAlpha (0.6f));
        grad.addColour (0.85, accent.withAlpha (0.0f));
        g.setGradientFill (grad);
        g.fillRect (line.withHeight (1.0f));
    }
    else if (style.brackets)
    {
        // A lit segment under the logo and fine ticks along the rule.
        g.setColour (accent);
        g.fillRect (line.getX(), line.getY() - 1.0f, 180.0f, 2.0f);
        g.setColour (accent.withAlpha (0.35f));
        for (float x = line.getX() + 190.0f; x < line.getRight(); x += 8.0f)
            g.fillRect (x, line.getY() - 2.0f, 1.0f, ((int) (x - line.getX()) / 8) % 8 == 0 ? 3.0f : 2.0f);
    }
    else if (style.grid == Grid::Dots)
    {
        // A short lit segment under the logo: the main colour, or the second colour warming into the main one.
        if (style.secondControls)
            g.setGradientFill (juce::ColourGradient (accent2, line.getX(), 0.0f, accent, line.getX() + 40.0f, 0.0f, false));
        else
            g.setColour (accent);
        g.fillRect (line.getX(), line.getY() - 1.0f, 40.0f, 2.0f);
    }
    else if (style.glow > 0.01f)
    {
        juce::ColourGradient grad (accent.withAlpha (0.5f), line.getX(), 0.0f, accent.withAlpha (0.0f), line.getRight() * 0.6f, 0.0f, false);
        g.setGradientFill (grad);
        g.fillRect (line.withHeight (1.0f));
    }
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    refreshColours();
}

void LookAndFeel::refreshColours()
{
    auto scheme = style.light ? juce::LookAndFeel_V4::getLightColourScheme() : juce::LookAndFeel_V4::getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, background);
    scheme.setUIColour (ColourScheme::widgetBackground, panelRaised);
    scheme.setUIColour (ColourScheme::menuBackground, panelRaised);
    scheme.setUIColour (ColourScheme::outline, outline);
    scheme.setUIColour (ColourScheme::defaultText, text);
    scheme.setUIColour (ColourScheme::defaultFill, accent);
    scheme.setUIColour (ColourScheme::highlightedText, style.light ? text : text);
    scheme.setUIColour (ColourScheme::highlightedFill, selection.withAlpha (0.35f));
    scheme.setUIColour (ColourScheme::menuText, text);
    setColourScheme (scheme);

    const bool solidToggles = style.light || style.corner == Corner::Sharp;

    setColour (juce::TextButton::buttonColourId, panelRaised);
    setColour (juce::TextButton::buttonOnColourId, solidToggles ? accent : accent.withAlpha (style.glow > 0.0f ? 0.18f : 0.28f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, solidToggles ? onAccent : text);
    setColour (juce::ComboBox::backgroundColourId, panelRaised);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::outlineColourId, outline);
    setColour (juce::TextEditor::focusedOutlineColourId, accentBlue);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, selection.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, textDim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, style.secondControls ? accent2 : accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, outline);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, outline);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::ToggleButton::tickDisabledColourId, textFaint);
    setColour (juce::PopupMenu::backgroundColourId, panelRaised);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, selection.withAlpha (style.light ? 0.16f : 0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::TooltipWindow::backgroundColourId, style.light ? juce::Colour (0xff1d2228) : panelRaised.brighter (0.08f));
    setColour (juce::TooltipWindow::textColourId, style.light ? juce::Colour (0xfff2f4f7) : text);
    setColour (juce::TooltipWindow::outlineColourId, style.light ? juce::Colour (0xff1d2228) : outline.brighter (0.2f));
    setColour (juce::ScrollBar::thumbColourId, style.light ? outline.darker (0.15f) : outline.brighter (0.25f));
    setColour (juce::ListBox::backgroundColourId, panel);
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    ensureFonts();
    const auto name = f.getTypefaceName();
    if (name == juce::Font::getDefaultSansSerifFontName() && style.sans != nullptr)
        return juce::Typeface::Ptr (f.isBold() && style.sansBold != nullptr ? style.sansBold : style.sans);
    if (name == juce::Font::getDefaultMonospacedFontName() && style.mono != nullptr)
        return juce::Typeface::Ptr (style.mono);
    return juce::LookAndFeel_V4::getTypefaceForFont (f);
}

namespace
{
    /** A frame route on a knob: an inner ring from the knob's value to where frame 1 takes it,
        and a dot where the frame position has it now (properties set by SynthPanel). */
    void drawFrameRoute (juce::Graphics& g, juce::Slider& slider, juce::Point<float> centre, float arcRadius, float lineW,
                         float sliderPos, float startAngle, float endAngle)
    {
        const auto& props = slider.getProperties();
        if (! props.contains ("frameMod"))
            return;

        const float amount = (float) (double) props["frameMod"];
        const float now = props.contains ("frameNow") ? (float) (double) props["frameNow"] : -1.0f;
        const float modRadius = arcRadius - lineW * 1.25f;
        const float toPos = juce::jlimit (0.0f, 1.0f, sliderPos + amount);
        const float a0 = startAngle + sliderPos * (endAngle - startAngle);
        const float a1 = startAngle + toPos * (endAngle - startAngle);

        juce::Path mod;
        mod.addCentredArc (centre.x, centre.y, modRadius, modRadius, 0.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), true);
        g.setColour (accentBlue);
        g.strokePath (mod, juce::PathStrokeType (juce::jmax (1.5f, lineW * 0.55f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (now >= 0.0f)
        {
            const float nowPos = juce::jlimit (0.0f, 1.0f, sliderPos + amount * now);
            const auto dot = centre.getPointOnCircumference (arcRadius, startAngle + nowPos * (endAngle - startAngle));
            const float d = juce::jmax (4.0f, lineW * 1.5f);
            g.setColour (accentBlue.brighter (0.4f));
            g.fillEllipse (dot.x - d * 0.5f, dot.y - d * 0.5f, d, d);
        }
    }

    /** The lit part of a knob's track: a gradient along the arc, from the fill colour at the zero end to a
        much lighter one at the value. Drawn in short pieces, as there is no angular gradient. */
    void strokeLitArc (juce::Graphics& g, juce::Point<float> c, float radius, float zeroAngle, float angle,
                       float width, juce::Colour fill, juce::PathStrokeType::EndCapStyle capStyle)
    {
        const auto from = fill.brighter (style.light ? 0.0f : 0.1f);
        const auto to = fill.brighter (style.light ? 0.6f : 0.8f);
        const int pieces = juce::jmax (2, (int) std::ceil (std::abs (angle - zeroAngle) / 0.1f));
        const float step = (angle - zeroAngle) / (float) pieces;
        const float overlap = (step > 0.0f ? 0.5f : -0.5f) / radius; // hides the seams between pieces

        for (int i = 0; i < pieces; ++i)
        {
            const float a0 = zeroAngle + step * (float) i;
            const float a1 = zeroAngle + step * (float) (i + 1) + (i < pieces - 1 ? overlap : 0.0f);
            juce::Path piece;
            piece.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, a1, true);
            g.setColour (from.interpolatedWith (to, (float) i / (float) (pieces - 1)));
            g.strokePath (piece, juce::PathStrokeType (width, juce::PathStrokeType::curved, capStyle));
        }
    }

    /** A knob cap: a shaded disc with a rim and a pointer line. */
    void drawCap (juce::Graphics& g, juce::Point<float> c, float capR, float angle, bool enabled, bool darkCap)
    {
        g.setColour (juce::Colours::black.withAlpha (style.light ? 0.22f : 0.5f));
        g.fillEllipse (juce::Rectangle<float> (capR * 2.0f + 1.0f, capR * 2.0f + 1.0f).withCentre (c.translated (0.0f, 1.5f)));

        const auto top = darkCap ? juce::Colour (0xff45433d) : panelRaised.brighter (style.light ? 0.0f : 0.3f);
        const auto bottom = darkCap ? juce::Colour (0xff1c1b18) : panelRaised.darker (style.light ? 0.08f : 0.15f);
        g.setGradientFill (juce::ColourGradient (top, c.x, c.y - capR, bottom, c.x, c.y + capR, false));
        g.fillEllipse (juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c));
        g.setColour (juce::Colours::black.withAlpha (darkCap ? 0.6f : 0.3f));
        g.drawEllipse (juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (darkCap ? 0.12f : 0.08f));
        g.drawEllipse (juce::Rectangle<float> (capR * 2.0f - 2.5f, capR * 2.0f - 2.5f).withCentre (c), 1.0f);

        const auto p0 = c.getPointOnCircumference (capR * 0.3f, angle);
        const auto p1 = c.getPointOnCircumference (capR * 0.9f, angle);
        g.setColour (! enabled ? textFaint : (darkCap ? juce::Colour (0xfff2f0eb) : text));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, juce::jmax (1.6f, capR * 0.14f));
    }

    /** The knob styles other than the value arc. */
    void drawKnobStyle (juce::Graphics& g, juce::Rectangle<float> box, float sliderPos, float startAngle, float endAngle,
                        float zeroAngle, juce::Slider& slider)
    {
        const bool enabled = slider.isEnabled();
        const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const float radius = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
        const auto c = box.getCentre();
        const bool moved = enabled && std::abs (angle - zeroAngle) > 0.001f;
        const float lo = juce::jmin (zeroAngle, angle), hi = juce::jmax (zeroAngle, angle);
        float arcR = radius, lineW = 2.0f;

        switch (style.knob)
        {
            case Knob::Cap:
            {
                // A hardware knob: a printed scale, a thin value arc and a shaded cap.
                const float R = radius - 4.0f;
                g.setColour (textFaint);
                for (int i = 0; i <= 10; ++i)
                {
                    const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
                    const float len = (i == 0 || i == 5 || i == 10) ? 3.5f : 2.0f;
                    const auto p0 = c.getPointOnCircumference (R + 1.0f, a);
                    const auto p1 = c.getPointOnCircumference (R + 1.0f + len, a);
                    g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
                }
                arcR = R - 1.0f;
                juce::Path track, value;
                track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
                g.setColour (outline);
                g.strokePath (track, juce::PathStrokeType (2.0f));
                if (moved)
                {
                    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, lo, hi, true);
                    strokeGlow (g, value, fill, 2.0f, 0.5f);
                    strokeLitArc (g, c, arcR, zeroAngle, angle, 2.0f, fill, juce::PathStrokeType::rounded);
                }
                drawCap (g, c, R - 5.0f, angle, enabled, style.light);
                break;
            }

            case Knob::Dot:
            {
                // Minimal: a hairline track, a fine value arc, a flat face with a dot.
                const float R = radius - 2.0f;
                arcR = R;
                lineW = 1.5f;
                juce::Path track;
                track.addCentredArc (c.x, c.y, R, R, 0.0f, startAngle, endAngle, true);
                g.setColour (outline);
                g.strokePath (track, juce::PathStrokeType (1.0f));
                if (moved)
                    strokeLitArc (g, c, R, zeroAngle, angle, 1.5f, fill, juce::PathStrokeType::rounded);
                const float faceR = R - 5.0f;
                g.setColour (style.light ? panelRaised : panelRaised.brighter (0.05f));
                g.fillEllipse (juce::Rectangle<float> (faceR * 2.0f, faceR * 2.0f).withCentre (c));
                g.setColour (outline);
                g.drawEllipse (juce::Rectangle<float> (faceR * 2.0f, faceR * 2.0f).withCentre (c), 1.0f);
                const auto dot = c.getPointOnCircumference (faceR - 4.5f, angle);
                g.setColour (enabled ? (style.light ? text : fill) : textFaint);
                g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (dot));
                break;
            }

            case Knob::Leds:
            {
                // An LED ring around a small cap; with a level tint the LEDs run green to red.
                const float R = radius - 2.5f;
                const int leds = 15;
                const float d = juce::jlimit (2.5f, 4.5f, R * 0.17f);
                for (int i = 0; i < leds; ++i)
                {
                    const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (leds - 1);
                    const bool lit = moved && a >= lo - 0.02f && a <= hi + 0.02f;
                    const auto colour = (style.tint == Tint::Level ? ramp ((float) i / (float) (leds - 1)) : fill).brighter (0.2f);
                    const auto p = c.getPointOnCircumference (R - d * 0.5f, a);
                    if (lit)
                    {
                        g.setColour (colour.withAlpha (0.25f));
                        g.fillEllipse (juce::Rectangle<float> (d * 2.2f, d * 2.2f).withCentre (p));
                    }
                    g.setColour (lit ? colour : outline.withAlpha (0.8f));
                    g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (p));
                }
                arcR = R - d * 0.5f;
                lineW = d;
                drawCap (g, c, R - d - 4.0f, angle, enabled, false);
                break;
            }

            case Knob::Pie:
            {
                // A filled wedge from zero to the value on a flat dial.
                const float R = radius - 2.0f;
                arcR = R;
                g.setColour (style.light ? panelRaised : background);
                g.fillEllipse (juce::Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c));
                if (moved)
                {
                    juce::Path wedge;
                    wedge.addPieSegment (juce::Rectangle<float> (R * 2.0f - 4.0f, R * 2.0f - 4.0f).withCentre (c), lo, hi, 0.0f);
                    g.setColour (fill.withAlpha (0.8f));
                    g.fillPath (wedge);
                }
                g.setColour (outline.brighter (style.light ? 0.0f : 0.15f));
                g.drawEllipse (juce::Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c), 1.0f);
                const auto tip = c.getPointOnCircumference (R - 1.0f, angle);
                g.setColour (enabled ? text : textFaint);
                g.drawLine (c.x, c.y, tip.x, tip.y, 1.6f);
                g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (c));
                break;
            }

            case Knob::Arc:
                break;
        }

        drawFrameRoute (g, slider, c, arcR, lineW, sliderPos, startAngle, endAngle);
    }
} // namespace

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                    float startAngle, float endAngle, juce::Slider& slider)
{
    const bool ticks = style.corner != Corner::Round || style.grid == Grid::Graticule || style.details;
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (ticks ? 5.0f : 3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (2.0f, radius * (style.corner == Corner::Sharp ? 0.1f : 0.15f));
    const float arcRadius = radius - lineW * 0.5f;

    const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float zeroAngle = bipolar ? startAngle + (float) ((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum())) * (endAngle - startAngle)
                                    : startAngle;

    if (style.knob != Knob::Arc)
    {
        drawKnobStyle (g, juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f), sliderPos, startAngle, endAngle, zeroAngle, slider);
        return;
    }

    // A knob face for the light theme.
    if (style.light)
    {
        const float face = arcRadius - lineW * 1.3f;
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.fillEllipse (juce::Rectangle<float> (face * 2.0f, face * 2.0f).withCentre (centre.translated (0.0f, 1.0f)));
        g.setColour (panelRaised);
        g.fillEllipse (juce::Rectangle<float> (face * 2.0f, face * 2.0f).withCentre (centre));
        g.setColour (outline);
        g.drawEllipse (juce::Rectangle<float> (face * 2.0f, face * 2.0f).withCentre (centre), 1.0f);
    }

    // Scale ticks outside the arc.
    if (ticks)
    {
        g.setColour (textFaint.withAlpha (style.details ? 0.6f : 0.8f));
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
            const float len = (i == 0 || i == 5 || i == 10) ? 3.5f : 2.0f;
            const auto p0 = centre.getPointOnCircumference (radius + 1.5f, a);
            const auto p1 = centre.getPointOnCircumference (radius + 1.5f + len, a);
            g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.0f);
        }
    }

    const auto capStyle = style.corner == Corner::Round ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt;
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (outline);
    g.strokePath (track, juce::PathStrokeType (style.corner == Corner::Sharp ? 1.0f : lineW, juce::PathStrokeType::curved, capStyle));

    if (slider.isEnabled() && std::abs (angle - zeroAngle) > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (zeroAngle, angle), juce::jmax (zeroAngle, angle), true);

        if (style.glow > 0.01f)
        {
            g.setColour (fill.withAlpha (0.12f * style.glow));
            g.strokePath (value, juce::PathStrokeType (lineW + 5.0f * style.glow, juce::PathStrokeType::curved, capStyle));
            g.setColour (fill.withAlpha (0.25f * style.glow));
            g.strokePath (value, juce::PathStrokeType (lineW + 2.0f * style.glow, juce::PathStrokeType::curved, capStyle));
        }

        strokeLitArc (g, centre, arcRadius, zeroAngle, angle, lineW, fill, capStyle);
    }

    // The pointer.
    const auto tip = centre.getPointOnCircumference (arcRadius * (style.light ? 0.5f : 0.62f), angle);
    const auto from = style.corner == Corner::Chamfer ? centre.getPointOnCircumference (arcRadius * 0.2f, angle) : centre;
    g.setColour (slider.isEnabled() ? text : textFaint);
    g.drawLine (from.x, from.y, tip.x, tip.y, juce::jmax (1.5f, lineW * (style.corner == Corner::Sharp ? 0.8f : 0.6f)));

    if (style.glow > 0.01f && slider.isEnabled())
    {
        const auto end = centre.getPointOnCircumference (arcRadius, angle);
        g.setColour (fill.withAlpha (0.35f * style.glow));
        g.fillEllipse (juce::Rectangle<float> (lineW * 2.4f, lineW * 2.4f).withCentre (end));
        g.setColour (fill.brighter (1.5f));
        g.fillEllipse (juce::Rectangle<float> (lineW * 0.9f, lineW * 0.9f).withCentre (end));
    }

    drawFrameRoute (g, slider, centre, arcRadius, lineW, sliderPos, startAngle, endAngle);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                                    float maxSliderPos, juce::Slider::SliderStyle sliderStyle, juce::Slider& slider)
{
    if (sliderStyle != juce::Slider::LinearHorizontal)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, sliderStyle, slider);
        return;
    }

    const auto r = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float cy = r.getCentreY();
    const float trackH = style.corner == Corner::Sharp ? 1.0f : (style.corner == Corner::Chamfer ? 2.0f : 4.0f);
    const auto fill = slider.findColour (juce::Slider::trackColourId);

    // Ticks: eighths of the range.
    if (style.corner != Corner::Round || style.grid == Grid::Graticule)
    {
        g.setColour (textFaint.withAlpha (0.7f));
        for (int i = 0; i <= 16; ++i)
        {
            const float tx = r.getX() + r.getWidth() * (float) i / 16.0f;
            const float h = i % 8 == 0 ? 6.0f : (i % 2 == 0 ? 4.0f : 2.0f);
            g.fillRect (tx, cy + 4.0f, 1.0f, h);
        }
    }

    g.setColour (outline);
    g.fillRoundedRectangle (r.getX(), cy - trackH * 0.5f, r.getWidth(), trackH, style.corner == Corner::Round ? trackH * 0.5f : 0.0f);

    juce::Path value;
    value.startNewSubPath (r.getX(), cy);
    value.lineTo (sliderPos, cy);
    if (isGradient())
    {
        g.setGradientFill (juce::ColourGradient (accent, r.getX(), cy, accent2, r.getRight(), cy, false));
        g.fillRoundedRectangle (r.getX(), cy - trackH * 0.5f, sliderPos - r.getX(), trackH, trackH * 0.5f);
    }
    else if (style.secondControls)
    {
        // The second colour warming into the main one along the range.
        g.setGradientFill (juce::ColourGradient (accent2, r.getX(), cy, accent, r.getRight(), cy, false));
        g.fillRoundedRectangle (r.getX(), cy - trackH * 0.5f, sliderPos - r.getX(), trackH, trackH * 0.5f);
    }
    else if (style.glow > 0.01f)
    {
        strokeGlow (g, value, fill, trackH, 0.6f);
    }
    else
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r.getX(), cy - trackH * 0.5f, sliderPos - r.getX(), trackH, style.corner == Corner::Round ? trackH * 0.5f : 0.0f);
    }

    // The thumb.
    const juce::Point<float> t (sliderPos, cy);
    switch (style.corner)
    {
        case Corner::Chamfer:
        {
            juce::Path d;
            d.addQuadrilateral (t.x, t.y - 7.0f, t.x + 6.0f, t.y, t.x, t.y + 7.0f, t.x - 6.0f, t.y);
            g.setColour (background);
            g.fillPath (d);
            g.setColour (fill);
            g.strokePath (d, juce::PathStrokeType (1.6f));
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (t));
            break;
        }
        case Corner::Sharp:
            g.setColour (text);
            g.fillRect (juce::Rectangle<float> (3.0f, 16.0f).withCentre (t));
            break;
        case Corner::Round:
        {
            const float d = 13.0f;
            if (style.glow > 0.01f)
            {
                g.setColour (fill.withAlpha (0.2f * style.glow));
                g.fillEllipse (juce::Rectangle<float> (d + 8.0f, d + 8.0f).withCentre (t));
            }
            if (style.light)
            {
                g.setColour (juce::Colours::black.withAlpha (0.15f));
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (t.translated (0.0f, 1.0f)));
            }
            g.setColour (style.light ? juce::Colours::white : text);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (t));
            g.setColour (isGradient() ? accent2 : fill);
            g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (t).reduced (1.0f), 2.0f);
            break;
        }
    }
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& bg,
                                        bool over, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    auto c = on ? button.findColour (juce::TextButton::buttonOnColourId) : bg;

    if (style.light)
        c = down ? c.darker (0.08f) : (over ? c.darker (0.035f) : c);
    else
        c = down ? c.brighter (0.15f) : (over ? c.brighter (0.07f) : c);

    if (on && style.glow > 0.01f)
    {
        g.setColour (accent.withAlpha (0.12f * style.glow));
        strokeBox (g, r.expanded (1.0f), 5.0f, 3.0f);
    }

    if (style.light && ! on)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        fillBox (g, r.translated (0.0f, 1.0f), 5.0f);
    }

    if (on && isGradient() && ! (c.getAlpha() == 255))
    {
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.28f), r.getX(), r.getY(), accent2.withAlpha (0.22f), r.getRight(), r.getBottom(), false));
        fillBox (g, r, 5.0f);
    }
    else
    {
        g.setColour (c);
        fillBox (g, r, 5.0f);
    }

    g.setColour (on ? accent.withAlpha (0.85f) : (over ? outline.brighter (style.light ? -0.1f : 0.25f) : outline));
    strokeBox (g, r, 5.0f, 1.0f);

    // A lit edge on the chamfered plates.
    if (on && style.corner == Corner::Chamfer)
    {
        g.setColour (accent);
        g.fillRect (r.getX() + 6.0f, r.getBottom() - 2.0f, r.getWidth() * 0.35f, 2.0f);
    }
}

void LookAndFeel::drawTickBox (juce::Graphics& g, juce::Component& component, float x, float y, float w, float h, bool ticked,
                               bool isEnabled, bool over, bool down)
{
    juce::ignoreUnused (down);
    const auto box = juce::Rectangle<float> (x, y, w, h).reduced (1.0f);
    g.setColour (ticked ? accent.withAlpha (style.light ? 1.0f : 0.2f) : (style.light ? panelRaised : background));
    fillBox (g, box, 3.0f);
    g.setColour (ticked ? accent : (over ? textDim : outline.brighter (style.light ? 0.0f : 0.2f)));
    strokeBox (g, box, 3.0f, 1.0f);

    if (ticked)
    {
        juce::Path tick;
        const auto t = box.reduced (box.getWidth() * 0.22f);
        tick.startNewSubPath (t.getX(), t.getCentreY());
        tick.lineTo (t.getX() + t.getWidth() * 0.38f, t.getBottom());
        tick.lineTo (t.getRight(), t.getY());
        g.setColour (style.light ? onAccent : (isEnabled ? accent : textFaint));
        g.strokePath (tick, juce::PathStrokeType (1.8f));
    }
    juce::ignoreUnused (component);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool over, bool down)
{
    const auto textColour = button.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f);

    // Tall (and so narrow, see SynthPanel): the tick over its label, which may take two lines.
    if (button.getHeight() >= scaled (40))
    {
        const float tick = 15.0f * uiScale();
        const int textHeight = scaled (28), gap = 4;
        const int top = juce::jmax (0, (button.getHeight() - juce::roundToInt (tick) - gap - textHeight) / 2);
        drawTickBox (g, button, ((float) button.getWidth() - tick) * 0.5f, (float) top, tick, tick,
                     button.getToggleState(), button.isEnabled(), over, down);
        g.setColour (textColour);
        g.setFont (font (11.0f));
        g.drawFittedText (button.getButtonText(), 0, top + juce::roundToInt (tick) + gap, button.getWidth(), textHeight,
                          juce::Justification::centredTop, 2, 0.7f);
        return;
    }

    const float fontSize = juce::jmin (15.0f, (float) button.getHeight() * 0.75f / uiScale());
    const float tickWidth = fontSize * uiScale() * 1.1f;
    drawTickBox (g, button, 4.0f, ((float) button.getHeight() - tickWidth) * 0.5f, tickWidth, tickWidth,
                 button.getToggleState(), button.isEnabled(), over, down);
    g.setColour (textColour);
    g.setFont (font (fontSize * 0.88f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().withTrimmedLeft (juce::roundToInt (tickWidth) + 8).withTrimmedRight (2),
                      juce::Justification::centredLeft, 1, 0.9f);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    // Numeric readouts in the theme's monospace face.
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (mono (12.0f));
    l->setBorderSize ({ 0, 1, 0, 1 });
    l->setMinimumHorizontalScale (0.6f);
    return l;
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    fillBox (g, r, 5.0f);
    g.setColour (box.hasKeyboardFocus (true) ? accentBlue : (box.isMouseOver (true) ? outline.brighter (style.light ? -0.1f : 0.25f) : box.findColour (juce::ComboBox::outlineColourId)));
    strokeBox (g, r, 5.0f, 1.0f);

    const float arrowAreaW = scaled (22.0f);
    const auto a = juce::Rectangle<float> ((float) width - arrowAreaW, 0.0f, scaled (14.0f), (float) height)
                       .withSizeKeepingCentre (scaled (8.0f), scaled (5.0f));
    juce::Path chevron;
    chevron.startNewSubPath (a.getX(), a.getY());
    chevron.lineTo (a.getCentreX(), a.getBottom());
    chevron.lineTo (a.getRight(), a.getY());
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (chevron, juce::PathStrokeType (1.5f));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    const int arrowW = scaled (24);
    label.setBounds (1, 1, juce::jmax (1, box.getWidth() - arrowW), juce::jmax (1, box.getHeight() - 2));
    label.setFont (getComboBoxFont (box));
}

void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    g.setColour (editor.findColour (juce::TextEditor::backgroundColourId));
    fillBox (g, juce::Rectangle<float> ((float) width, (float) height), 4.0f);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (! editor.isEnabled())
        return;
    const auto r = juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f);
    if (editor.hasKeyboardFocus (true) && ! editor.isReadOnly())
    {
        g.setColour (editor.findColour (juce::TextEditor::focusedOutlineColourId));
        strokeBox (g, r, 4.0f, 1.5f);
    }
    else
    {
        g.setColour (editor.findColour (juce::TextEditor::outlineColourId));
        strokeBox (g, r, 4.0f, 1.0f);
    }
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (outline.brighter (style.light ? 0.0f : 0.15f));
    g.drawRect (0, 0, width, height, 1);
    if (style.corner == Corner::Chamfer || style.brackets)
    {
        g.setColour (accent);
        g.fillRect (0, 0, juce::jmin (width, 28), 2);
    }
}

void LookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int width, int height, bool vertical,
                                 int thumbStart, int thumbSize, bool over, bool down)
{
    juce::Rectangle<int> thumb;
    if (vertical)
        thumb = { x, thumbStart, width, thumbSize };
    else
        thumb = { thumbStart, y, thumbSize, height };

    const auto t = thumb.toFloat().reduced (vertical ? 3.0f : 1.0f, vertical ? 1.0f : 3.0f);
    const auto c = bar.findColour (juce::ScrollBar::thumbColourId);
    g.setColour (over || down ? (style.light ? c.darker (0.2f) : c.brighter (0.3f)) : c);
    fillBox (g, t, juce::jmin (t.getWidth(), t.getHeight()) * 0.5f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return font (juce::jmin (14.0f, (float) buttonHeight * 0.5f / uiScale()));
}

juce::Font LookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}

juce::Font LookAndFeel::getPopupMenuFont()
{
    return font (14.0f);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return font (13.0f);
}

namespace
{
    juce::TextLayout layoutTooltip (const juce::String& tipText, float maxWidth, juce::Colour colour)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::topLeft);
        s.append (tipText, font (13.0f), colour);
        juce::TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, maxWidth);
        return tl;
    }
} // namespace

juce::Rectangle<int> LookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                    juce::Rectangle<int> parentArea)
{
    const auto tl = layoutTooltip (tipText, scaled (360.0f), text);
    const int w = (int) std::ceil (tl.getWidth()) + scaled (18);
    const int h = (int) std::ceil (tl.getHeight()) + scaled (12);

    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6,
                                 w, h)
        .constrainedWithin (parentArea);
}

void LookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& tipText, int width, int height)
{
    juce::Rectangle<int> bounds (width, height);
    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    fillBox (g, bounds.toFloat(), 5.0f);
    g.setColour (findColour (juce::TooltipWindow::outlineColourId));
    strokeBox (g, bounds.toFloat().reduced (0.5f), 5.0f, 1.0f);

    const float padX = scaled (9.0f), padY = scaled (6.0f);
    const auto tl = layoutTooltip (tipText, (float) width - padX * 2.0f, findColour (juce::TooltipWindow::textColourId));
    tl.draw (g, bounds.toFloat().reduced (padX, padY));
}

} // namespace fd2::theme
