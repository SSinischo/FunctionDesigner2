// Renders the editor in every UI theme, for comparing them side by side.
//
//   fd2_theme_shots.exe [output folder]     (default: theme-shots, relative to the current folder)
//
// For each theme it builds a fresh editor offscreen (the theme is applied as an editor opens), drives it
// into a few typical states and writes PNGs. It also renders the logo, and a contact sheet of all themes.
// It never touches the user's own settings: tips, the init patch and the UI layout use temporary files.

#include "plugin/PluginProcessor.h"
#include "ui/MutateOverlay.h"
#include "ui/PluginEditor.h"
#include "ui/Theme.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <cstdio>
#include <functional>

using namespace fd2;

namespace
{
    juce::File outDir;
    int problemCount = 0;

    void problem (const juce::String& what)
    {
        ++problemCount;
        std::printf ("  PROBLEM: %s\n", what.toRawUTF8());
    }

    void pump (int ms)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }

    void waitForRender (FD2Processor& p, int timeoutMs = 4000)
    {
        const auto before = p.latestRender();
        const auto start = juce::Time::getMillisecondCounter();
        while ((int) (juce::Time::getMillisecondCounter() - start) < timeoutMs)
        {
            pump (15);
            auto r = p.latestRender();
            if (r != nullptr && r != before)
            {
                pump (80);
                return;
            }
        }
    }

    template <typename T>
    T* findChild (juce::Component& c)
    {
        if (auto* t = dynamic_cast<T*> (&c))
            return t;
        for (auto* child : c.getChildren())
            if (auto* found = findChild<T> (*child))
                return found;
        return nullptr;
    }

    juce::Button* findButton (juce::Component& c, const juce::String& text)
    {
        if (auto* b = dynamic_cast<juce::Button*> (&c))
            if (b->getButtonText() == text)
                return b;
        for (auto* child : c.getChildren())
            if (auto* found = findButton (*child, text))
                return found;
        return nullptr;
    }

    void click (juce::Component& root, const juce::String& text)
    {
        if (auto* b = findButton (root, text))
        {
            b->triggerClick();
            pump (120);
        }
        else
        {
            problem ("button '" + text + "' not found");
        }
    }

    juce::MouseEvent mouseAt (juce::Component& c, juce::Point<int> pos)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos.toFloat(), {},
                                 juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now,
                                 pos.toFloat(), now, 0, false);
    }

    juce::Image grab (juce::Component& c)
    {
        pump (300);
        return c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    }

    void save (const juce::Image& img, const juce::String& name)
    {
        auto file = outDir.getChildFile (name + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat png;
        if (! out.openedOk() || ! png.writeImageToStream (img, out))
            problem ("couldn't write " + file.getFullPathName());
        else
            std::printf ("  %s.png  (%d x %d)\n", name.toRawUTF8(), img.getWidth(), img.getHeight());
    }

    const Template& templateNamed (const std::string& name)
    {
        for (auto& t : templates())
            if (t.name == name)
                return t;
        problem ("no template " + juce::String (name));
        return templates().front();
    }

    void setFormula (FD2Processor& p, const char* text)
    {
        const auto err = p.setFormulaText (text);
        if (err.isNotEmpty())
            problem (juce::String ("formula '") + text + "': " + err);
        for (int i = 0; i < kNumParamSlots; ++i)
            if (const auto& s = p.document().state.slots[(size_t) i]; s.inUse() && ! p.document().paramUsedInTree (s.name))
                p.removeParameter (i);
    }

    /** Opens the main menu and draws it onto a picture of the editor, where it would appear. */
    juce::Image withMainMenu (juce::Component& ed, TopBar& topBar)
    {
        auto base = grab (ed);
        auto* menuButton = findButton (topBar, "Menu");
        if (menuButton == nullptr)
        {
            problem ("no Menu button");
            return base;
        }
        menuButton->triggerClick();

        juce::Image menu;
        auto& d = juce::Desktop::getInstance();
        const auto deadline = juce::Time::getMillisecondCounter() + 600;
        while (! menu.isValid() && juce::Time::getMillisecondCounter() < deadline)
        {
            for (int i = d.getNumComponents(); --i >= 0;)
                if (auto* c = d.getComponent (i); c != nullptr && c->isVisible() && c->getName() == "menu")
                {
                    menu = juce::Image (juce::Image::ARGB, c->getWidth(), c->getHeight(), true);
                    {
                        juce::Graphics g (menu); // scoped: the drawing reaches the image when g goes
                        g.fillAll (c->getLookAndFeel().findColour (juce::PopupMenu::backgroundColourId).withAlpha (1.0f));
                        c->paintEntireComponent (g, true);
                    }
                    break;
                }
            pump (5);
        }
        juce::PopupMenu::dismissAllActiveMenus();
        pump (150);
        if (! menu.isValid())
        {
            problem ("no menu appeared");
            return base;
        }

        const auto at = ed.getLocalArea (menuButton, menuButton->getLocalBounds()).getBottomLeft().translated (0, 2);
        {
            juce::Graphics g (base);
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.fillRect (menu.getBounds().withPosition (at).toFloat().translated (5.0f, 6.0f));
            g.setOpacity (1.0f);
            g.drawImageAt (menu, at.x, at.y);
        }
        return base.getClippedImage (juce::Rectangle<int> (0, 0, juce::jmin (base.getWidth(), at.x + menu.getWidth() + 420),
                                                           juce::jmin (base.getHeight(), at.y + menu.getHeight() + 30))).createCopy();
    }

    void dismissTips (juce::Component& editor)
    {
        pump (100);
        auto* card = findChild<TipCard> (editor);
        for (int i = 0; i < 12 && card != nullptr && card->isVisible(); ++i)
        {
            if (auto* b = findButton (*card, "Got it"))
                b->triggerClick();
            pump (60);
        }
    }

    juce::Image renderLogoTile (int size)
    {
        juce::Image img (juce::Image::ARGB, size, size, true);
        juce::Graphics g (img);
        const auto r = img.getBounds().toFloat();
        const float corner = (float) size * 0.22f;
        juce::ColourGradient bg (theme::panelRaised.brighter (theme::style.light ? 0.0f : 0.05f), 0.0f, 0.0f,
                                 theme::background, 0.0f, (float) size, false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, corner);
        g.setColour (theme::outline);
        g.drawRoundedRectangle (r.reduced (1.0f), corner, 2.0f);
        theme::drawLogoMark (g, r.reduced ((float) size * 0.16f), theme::accent, theme::accent2);
        return img;
    }

    juce::Image renderWordmark()
    {
        juce::Image img (juce::Image::ARGB, 760, 160, true);
        juce::Graphics g (img);
        g.fillAll (theme::panel);
        const float w = theme::logoWidth (64.0f);
        theme::drawLogo (g, juce::Rectangle<float> ((760.0f - w) * 0.5f, 34.0f, w + 10.0f, 64.0f));
        g.setColour (theme::textFaint);
        g.setFont (theme::mono (14.0f));
        g.drawText ("f(phase, frame)  " + juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92")) + "  wavetable", juce::Rectangle<int> (0, 108, 760, 24),
                    juce::Justification::centred);
        return img;
    }
    //==========================================================================
    // The component lab: every variant of each style setting, side by side on the same data, in one palette,
    // so they can be compared (and mixed) on their own. Drawn with the same theme functions the editor uses.

    constexpr int kLabHarmonics = 64, kLabFrames = 32, kLabSamples = 512;

    std::vector<theme::SpectrumBar> labSpectrum()
    {
        // A bright, comb-filtered saw: falling with a ripple, the way the app scales it (60 dB range).
        std::vector<theme::SpectrumBar> bars ((size_t) kLabHarmonics);
        for (int h = 0; h < kLabHarmonics; ++h)
        {
            const float ripple = 0.35f + 0.65f * std::pow (std::cos ((float) h * 0.42f), 2.0f);
            const float mag = ripple / (float) (h + 1) + 0.0015f;
            const float loud = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (mag, -60.0f) + 60.0f) / 60.0f);
            bars[(size_t) h] = { loud, loud, h % 2 == 0 ? 0.9f : 0.75f };
        }
        return bars;
    }

    const std::vector<float>& labFrames()
    {
        // A sine folding harder frame by frame.
        static const std::vector<float> data = []
        {
            std::vector<float> d ((size_t) (kLabFrames * kLabSamples));
            for (int f = 0; f < kLabFrames; ++f)
                for (int i = 0; i < kLabSamples; ++i)
                {
                    const float x = (float) i / (float) kLabSamples;
                    const float drive = 1.0f + 2.2f * (float) f / (float) (kLabFrames - 1);
                    d[(size_t) (f * kLabSamples + i)] = std::sin (juce::MathConstants<float>::halfPi * drive * std::sin (juce::MathConstants<float>::twoPi * x));
                }
            return d;
        }();
        return data;
    }

    struct LabCell
    {
        juce::String code, name;
        std::function<void (juce::Graphics&, juce::Rectangle<int>)> draw;
    };

    struct LabRow
    {
        juce::String title, note;
        int cellHeight;
        std::vector<LabCell> cells;
    };

    /** Runs `draw` with the theme's style changed by `tweak`, then puts the style back. */
    template <typename Tweak>
    void withStyle (Tweak tweak, const std::function<void()>& draw)
    {
        const auto saved = theme::style;
        tweak (theme::style);
        draw();
        theme::style = saved;
    }

    void labPlot (juce::Graphics& g, juce::Rectangle<int> r)
    {
        theme::drawPlotBackground (g, r.toFloat(), 5.0f);
    }

    void labSpectrumCell (juce::Graphics& g, juce::Rectangle<int> r)
    {
        labPlot (g, r);
        theme::drawSpectrum (g, r.toFloat().reduced (8.0f, 8.0f), labSpectrum(), theme::accent);
        theme::drawPlotOverlay (g, r.toFloat());
    }

    void labWaveCell (juce::Graphics& g, juce::Rectangle<int> r)
    {
        labPlot (g, r);
        const auto a = r.toFloat().reduced (10.0f, 12.0f);
        g.setColour (theme::outline.withAlpha (0.6f));
        g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
        theme::TraceData td;
        td.frames = labFrames().data();
        td.numFrames = kLabFrames;
        td.frame = kLabFrames / 2;
        td.wave = td.frames + (size_t) (td.frame * kLabSamples);
        td.count = kLabSamples;
        td.scale = 1.0f;
        theme::drawTrace (g, a, td, theme::accent);
        theme::drawPlotOverlay (g, r.toFloat());
    }

    void labKnobsCell (juce::Graphics& g, juce::Rectangle<int> r, theme::LookAndFeel& lf)
    {
        juce::Slider uni (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        juce::Slider bi (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        uni.setLookAndFeel (&lf);
        bi.setLookAndFeel (&lf);
        uni.setRange (0.0, 1.0);
        bi.setRange (-1.0, 1.0);
        const auto rp = uni.getRotaryParameters();

        const float values[] = { 0.18f, 0.55f, 0.9f, 0.3f };
        const char* labels[] = { "18%", "55%", "90%", "-40% bi" };
        const int n = 4, size = juce::jmin (r.getHeight() - 22, r.getWidth() / n - 8);
        for (int i = 0; i < n; ++i)
        {
            auto cell = r.withWidth (r.getWidth() / n).withX (r.getX() + i * r.getWidth() / n);
            auto& s = i == 3 ? bi : uni;
            const auto knob = cell.removeFromTop (size + 4).withSizeKeepingCentre (size, size);
            lf.drawRotarySlider (g, knob.getX(), knob.getY(), knob.getWidth(), knob.getHeight(), values[i],
                                 rp.startAngleRadians, rp.endAngleRadians, s);
            g.setColour (theme::textDim);
            g.setFont (theme::mono (11.0f));
            g.drawText (labels[i], cell.removeFromTop (16), juce::Justification::centred);
        }
        uni.setLookAndFeel (nullptr);
        bi.setLookAndFeel (nullptr);
    }

    void labPanelCell (juce::Graphics& g, juce::Rectangle<int> r, theme::LookAndFeel& lf)
    {
        g.setColour (theme::background);
        g.fillRect (r);
        // Two panels side by side, like the palette and the tree, then a synth strip with two groups.
        auto top = r.removeFromTop (r.getHeight() / 2);
        auto left = top.removeFromLeft (top.getWidth() / 3);
        for (auto p : { left, top })
        {
            theme::drawPanel (g, p);
            theme::drawSectionTitle (g, p.reduced (10, 6).removeFromTop (16), p == left ? "Blocks" : "Tree");
            g.setColour (theme::textDim);
            g.setFont (theme::font (11.0f));
            g.drawText (p == left ? "Oscillators" : "fold (saw(), drive)", p.reduced (10, 6).withTrimmedTop (22).removeFromTop (14),
                        juce::Justification::centredLeft);
        }
        theme::drawPanel (g, r);
        auto strip = r.reduced (6, 6);
        juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        s.setLookAndFeel (&lf);
        s.setRange (0.0, 1.0);
        const auto rp = s.getRotaryParameters();
        for (int i = 0; i < 2; ++i)
        {
            auto grp = strip.removeFromLeft (strip.getWidth() / (2 - i) - (i == 0 ? 3 : 0));
            strip.removeFromLeft (6);
            theme::drawGroup (g, grp.toFloat(), 6.0f);
            theme::drawSectionTitle (g, grp.reduced (8, 4).removeFromTop (14), i == 0 ? "Amp envelope" : "Output");
            auto knobs = grp.reduced (8, 4).withTrimmedTop (16);
            for (int k = 0; k < 2; ++k)
            {
                const int size = juce::jmin (knobs.getHeight(), 34);
                auto kr = knobs.removeFromLeft (size + 10).withSizeKeepingCentre (size, size);
                lf.drawRotarySlider (g, kr.getX(), kr.getY(), size, size, 0.3f + 0.35f * (float) k + 0.1f * (float) i,
                                     rp.startAngleRadians, rp.endAngleRadians, s);
            }
        }
        s.setLookAndFeel (nullptr);
    }

    juce::Image renderLab (const juce::String& themeId, const juce::String& heading)
    {
        theme::apply (themeId);
        theme::ensureFonts();
        theme::LookAndFeel lf;
        using namespace theme;

        auto spectrumCell = [] (Bars b, Tint t)
        {
            return [b, t] (juce::Graphics& g, juce::Rectangle<int> r)
            { withStyle ([b, t] (Style& s) { s.bars = b; s.tint = t; }, [&] { labSpectrumCell (g, r); }); };
        };
        auto waveCell = [] (Trace tr, Grid grid)
        {
            return [tr, grid] (juce::Graphics& g, juce::Rectangle<int> r)
            { withStyle ([tr, grid] (Style& s) { s.trace = tr; s.grid = grid; s.brackets = false; s.scanlines = false; }, [&] { labWaveCell (g, r); }); };
        };
        auto knobCell = [&lf] (Knob k, Tint t)
        {
            return [k, t, &lf] (juce::Graphics& g, juce::Rectangle<int> r)
            { withStyle ([k, t] (Style& s) { s.knob = k; s.tint = t; }, [&] { labKnobsCell (g, r, lf); }); };
        };
        auto panelCell = [&lf] (Panels p)
        {
            return [p, &lf] (juce::Graphics& g, juce::Rectangle<int> r)
            { withStyle ([p] (Style& s) { s.panels = p; }, [&] { labPanelCell (g, r, lf); }); };
        };
        const auto grid0 = style.grid;

        std::vector<LabRow> rows {
            { "Spectrum: bar style", "one colour, same data", 130,
              { { "B1", "Solid", spectrumCell (Bars::Solid, Tint::Accent) },
                { "B2", "Segmented", spectrumCell (Bars::Segmented, Tint::Accent) },
                { "B3", "Stem (lollipop)", spectrumCell (Bars::Stem, Tint::Accent) },
                { "B4", "Gradient", spectrumCell (Bars::Gradient, Tint::Accent) },
                { "B5", "Outline", spectrumCell (Bars::Outline, Tint::Accent) },
                { "B6", "LED matrix", spectrumCell (Bars::Leds, Tint::Accent) },
                { "B7", "Envelope", spectrumCell (Bars::Envelope, Tint::Accent) },
                { "B8", "Hairline", spectrumCell (Bars::Hairline, Tint::Accent) },
                { "B9", "Pins", spectrumCell (Bars::Pins, Tint::Accent) } } },
            { "Spectrum: colour", "how bars are tinted; any bar style can take any tint", 130,
              { { "C1", "One colour", spectrumCell (Bars::Solid, Tint::Accent) },
                { "C2", "Hue per octave", spectrumCell (Bars::Solid, Tint::Octave) },
                { "C3", "Ramp by level", spectrumCell (Bars::Solid, Tint::Level) },
                { "C4", "LEDs, by level", spectrumCell (Bars::Leds, Tint::Level) },
                { "C5", "Envelope, by level", spectrumCell (Bars::Envelope, Tint::Level) },
                { "C6", "Envelope, by octave", spectrumCell (Bars::Envelope, Tint::Octave) },
                { "C7", "Outline, by octave", spectrumCell (Bars::Outline, Tint::Octave) },
                { "C8", "Stem, by level", spectrumCell (Bars::Stem, Tint::Level) } } },
            { "Wave trace", "one cycle of a folding sine (frame 16 of 32)", 150,
              { { "W1", "Line", waveCell (Trace::Line, grid0) },
                { "W2", "Filled", waveCell (Trace::Fill, grid0) },
                { "W3", "Split at zero", waveCell (Trace::Split, grid0) },
                { "W4", "Ghost frames", waveCell (Trace::Ghosts, grid0) },
                { "W5", "Sample stems", waveCell (Trace::Samples, grid0) } } },
            { "Plot background", "behind every plot", 150,
              { { "G1", "Blueprint lines", waveCell (Trace::Line, Grid::Lines) },
                { "G2", "Dot grid", waveCell (Trace::Line, Grid::Dots) },
                { "G3", "Scope graticule", waveCell (Trace::Line, Grid::Graticule) },
                { "G4", "Graph paper", waveCell (Trace::Line, Grid::Paper) },
                { "G5", "Plain", waveCell (Trace::Line, Grid::Plain) },
                { "G6", "Ruled notebook", waveCell (Trace::Line, Grid::Ruled) } } },
            { "Knob", "three values and a bipolar one", 112,
              { { "K1", "Value arc", knobCell (Knob::Arc, style.tint) },
                { "K2", "Hardware cap", knobCell (Knob::Cap, style.tint) },
                { "K3", "Minimal dot", knobCell (Knob::Dot, style.tint) },
                { "K4", "LED ring", knobCell (Knob::Leds, Tint::Level) },
                { "K5", "Pie", knobCell (Knob::Pie, style.tint) } } },
            { "Panels", "how panels and groups sit on the window", 170,
              { { "P1", "Flat", panelCell (Panels::Flat) },
                { "P2", "Floating cards", panelCell (Panels::Cards) },
                { "P3", "Recessed wells", panelCell (Panels::Wells) },
                { "P4", "Hairline rules", panelCell (Panels::Rules) },
                { "P5", "Raised plates", panelCell (Panels::Raised) } } },
        };

        const int pad = 20, cellW = 300, gap = 14, labelH = 22, titleH = 30;
        int width = 0, height = pad + 44;
        for (auto& row : rows)
        {
            const int cols = juce::jmin (4, (int) row.cells.size());
            width = juce::jmax (width, pad * 2 + cols * cellW + (cols - 1) * gap);
            const int lines = ((int) row.cells.size() + 3) / 4;
            height += titleH + lines * (row.cellHeight + labelH + gap) + 8;
        }

        juce::Image img (juce::Image::RGB, width, height, true);
        juce::Graphics g (img);
        g.fillAll (theme::background);
        g.setColour (theme::text);
        g.setFont (theme::font (20.0f, true));
        g.drawText (heading, pad, pad, width - pad * 2, 28, juce::Justification::centredLeft);

        int y = pad + 44;
        for (auto& row : rows)
        {
            g.setColour (theme::text);
            g.setFont (theme::font (15.0f, true));
            g.drawText (row.title, pad, y, 400, titleH - 8, juce::Justification::centredLeft);
            g.setColour (theme::textFaint);
            g.setFont (theme::font (12.0f));
            g.drawText (row.note, pad + 260, y, width - pad * 2 - 260, titleH - 8, juce::Justification::centredLeft);
            y += titleH;

            for (size_t i = 0; i < row.cells.size(); ++i)
            {
                const int col = (int) i % 4, line = (int) i / 4;
                const int x = pad + col * (cellW + gap), cy = y + line * (row.cellHeight + labelH + gap);
                auto& cell = row.cells[i];
                g.setColour (theme::text);
                g.setFont (theme::font (13.0f, true));
                g.drawText (cell.code, x, cy, 30, labelH - 4, juce::Justification::centredLeft);
                g.setColour (theme::textDim);
                g.setFont (theme::font (13.0f));
                g.drawText (cell.name, x + 30, cy, cellW - 30, labelH - 4, juce::Justification::centredLeft);
                juce::Graphics::ScopedSaveState save (g);
                const juce::Rectangle<int> area (x, cy + labelH, cellW, row.cellHeight);
                g.reduceClipRegion (area);
                cell.draw (g, area);
            }
            y += ((int) row.cells.size() + 3) / 4 * (row.cellHeight + labelH + gap) + 8;
        }
        return img;
    }
} // namespace

//==============================================================================
int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    juce::ScopedJuceInitialiser_GUI juceInit;

    outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? juce::String (argv[1]) : juce::String ("theme-shots"));
    outDir.createDirectory();
    std::printf ("Writing theme screenshots to %s\n", outDir.getFullPathName().toRawUTF8());

    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    TipStore::overrideFile() = temp.getChildFile ("fd2_theme_shots.tips");
    TipStore::overrideFile().deleteFile();
    TipStore().setEnabled (false);
    FD2Processor::initPatchFileOverride() = temp.getChildFile ("fd2_theme_shots_init.fd2patch");
    FD2Processor::initPatchFileOverride().deleteFile();
    FD2Processor::uiSettingsFileOverride() = temp.getChildFile ("fd2_theme_shots_ui.settings");
    FD2Processor::uiSettingsFileOverride().deleteFile();

    FD2Processor p;
    p.setPlayConfigDetails (0, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    waitForRender (p);

    std::vector<juce::Image> overviews;
    std::vector<juce::String> names;

    for (int t = 0; t < theme::numThemes(); ++t)
    {
        const auto id = theme::themeId (t);
        const auto prefix = juce::String (t + 1) + "_" + id + "_";
        std::printf ("%s\n", theme::themeName (t).toRawUTF8());

        p.uiTheme = id;
        p.uiPreviewHeight = -1;
        p.uiCentreTab = 0;
        std::unique_ptr<juce::AudioProcessorEditor> holder (p.createEditorAndMakeActive());
        auto* ed = dynamic_cast<FD2Editor*> (holder.get());
        if (ed == nullptr)
        {
            problem ("no editor");
            return 1;
        }
        ed->setSize (1360, 1060);
        pump (700);
        dismissTips (*ed);

        auto* topBar = findChild<TopBar> (*ed);
        auto* palette = findChild<Palette> (*ed);
        auto* treePanel = findChild<TreePanel> (*ed);
        auto* synth = findChild<SynthPanel> (*ed);
        auto* preview = &ed->previewPanel();
        if (topBar == nullptr || palette == nullptr || treePanel == nullptr || synth == nullptr)
        {
            problem ("editor parts not found");
            return 1;
        }

        // 1. The overview: the same small sound as the user guide's overview picture.
        palette->showGroup ({});
        synth->showTab (0);
        treePanel->showTab (0);
        setFormula (p, "fold(saw(), sweep(0.1, drive))");
        p.setFrameSliderPosition (0.4f);
        p.select (p.document().state.root->id);
        waitForRender (p);
        p.setStatus ("Wrapped saw() in fold.");
        auto overview = grab (*ed);
        save (overview, prefix + "1_overview");
        overviews.push_back (overview);

        // 1b. The harmonic under the mouse: its number and value under the bar.
        if (auto* harmonicsView = findChild<HarmonicsView> (*ed))
        {
            const auto b = harmonicsView->getLocalBounds();
            const int barsX = juce::jmin (120, b.getWidth() / 5) + 18, barsW = b.getWidth() - barsX - 10;
            const juce::Point<int> at (barsX + (int) (barsW * 11.5f / 64.0f), b.getCentreY());
            harmonicsView->mouseMove (mouseAt (*harmonicsView, at));
            auto shot = grab (*ed);
            const auto area = ed->getLocalArea (harmonicsView, b).expanded (0, 4);
            save (shot.getClippedImage (area).createCopy(), prefix + "1b_hover");
            harmonicsView->mouseExit (mouseAt (*harmonicsView, at));
        }
        else
        {
            problem ("no harmonics view");
        }
        names.push_back (theme::themeName (t) + "  /  " + theme::style.tagline);

        // 2. Layers, a palette group open, the FX tab.
        p.uiPreviewHeight = 300;
        ed->resized();
        p.loadTemplate (templateNamed ("Harmonic layers"));
        treePanel->showTab (1);
        palette->showGroup ("Shapers");
        synth->showTab (2);
        p.setFrameSliderPosition (0.5f);
        p.select (p.currentLayerStack().layerIds[1]);
        waitForRender (p);
        dismissTips (*ed);
        save (grab (*ed), prefix + "2_layers");

        // 3. The 3D view, with a block preview card open.
        p.uiPreviewHeight = 470;
        ed->resized();
        treePanel->showTab (0);
        synth->showTab (1);
        p.loadTemplate (templateNamed ("FM growl"));
        p.select (p.document().state.root->id);
        waitForRender (p);
        click (*preview, "3D");
        waitForRender (p);
        dismissTips (*ed);
        palette->showGroup ("Oscillators");
        if (! palette->previewEntry ("saw"))
            problem ("palette preview");
        pump (250);
        save (grab (*ed), prefix + "3_3d_preview");
        palette->previewEntry ({}, true);
        click (*preview, "Wave");

        // 4. Mutate.
        p.uiPreviewHeight = -1;
        ed->resized();
        p.loadTemplate (templateNamed ("Folded sine"));
        p.select (p.document().state.root->id);
        p.setFrameSliderPosition (0.0f);
        waitForRender (p);
        dismissTips (*ed);
        click (*topBar, "Mutate");
        waitForRender (p);
        pump (300);
        save (grab (*ed), prefix + "4_mutate");
        if (auto* overlay = findChild<MutateOverlay> (*ed))
            click (*overlay, "Cancel");

        // 5. The main menu.
        setFormula (p, "fold(saw(), sweep(0.1, drive))");
        waitForRender (p);
        save (withMainMenu (*ed, *topBar), prefix + "5_menu");

        // The logo in this theme's colours.
        save (renderLogoTile (256), "logo_" + id);
        save (renderWordmark(), "wordmark_" + id);

        p.editorBeingDeleted (holder.get()); // as a plugin wrapper does
        holder.reset();
        pump (100);
    }

    // Contact sheets: every theme's overview, scaled down, two to a row; and one of the themes from `firstNew` on.
    auto contactSheet = [&] (size_t from, const juce::String& name)
    {
        if (overviews.size() <= from)
            return;
        const int cols = 2, w = 680, h = 530, label = 34, pad = 24;
        const int rows = ((int) (overviews.size() - from) + cols - 1) / cols;
        juce::Image sheet (juce::Image::RGB, pad + cols * (w + pad), pad + rows * (h + label + pad), true);
        {
        juce::Graphics g (sheet);
        g.fillAll (juce::Colour (0xff1b1d22));
        for (size_t i = from; i < overviews.size(); ++i)
        {
            const size_t k = i - from;
            const int x = pad + (int) (k % cols) * (w + pad), y = pad + (int) (k / cols) * (h + label + pad);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
            g.drawText (juce::String ((int) i + 1) + ". " + names[i], x, y, w, label - 8, juce::Justification::centredLeft);
            g.drawImage (overviews[i], x, y + label, w, h, 0, 0, overviews[i].getWidth(), overviews[i].getHeight());
        }
        }
        save (sheet, name);
    };
    contactSheet (0, "0_contact_sheet");

    // Nocturne with picked colours (Menu > Theme > Colours...).
    {
        p.uiTheme = "nocturne";
        p.uiMainColour = juce::Colour (0xffe2b878);
        p.uiSecondColour = juce::Colour (0xff7fa7d0);
        p.uiPreviewHeight = -1;
        std::unique_ptr<juce::AudioProcessorEditor> holder (p.createEditorAndMakeActive());
        holder->setSize (1360, 1060);
        pump (700);
        dismissTips (*holder);
        setFormula (p, "fold(saw(), sweep(0.1, drive))");
        p.setFrameSliderPosition (0.4f);
        waitForRender (p);
        save (grab (*holder), "nocturne_custom_colours");
        p.uiMainColour = p.uiSecondColour = juce::Colour();
        p.editorBeingDeleted (holder.get());
        holder.reset();
        pump (100);
    }

    // The component lab, dark and light.
    save (renderLab ("slate", "Component lab (dark, neutral palette): pick one of each row"), "0_lab_dark");
    save (renderLab ("lumen", "Component lab (light): the same variants on paper"), "0_lab_light");

    std::printf ("\n%d problems\n", problemCount);
    return problemCount == 0 ? 0 : 2;
}
