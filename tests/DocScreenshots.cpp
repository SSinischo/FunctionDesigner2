// Generates the screenshots used by docs/user-guide/USER_GUIDE.md.
//
// It builds the real editor offscreen (as the smoke test does), drives it into each state the guide
// describes, and writes PNGs. Popup menus are real JUCE menus: each one is opened, captured and drawn
// onto the editor's picture where it would appear.
//
//   fd2_doc_shots.exe [output folder]     (default: docs/user-guide/images, relative to the current folder)
//
// It never touches the user's own settings: tips, the init patch and the UI layout use temporary files.

#include "core/Parser.h"
#include "core/Printer.h"
#include "plugin/PluginProcessor.h"
#include "ui/MutateOverlay.h"
#include "ui/PluginEditor.h"
#include "ui/Prompt.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cstdio>

using namespace fd2;

namespace
{
    juce::File outDir;
    int shotCount = 0, problemCount = 0;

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

    template <typename T>
    void findChildren (juce::Component& c, std::vector<T*>& out)
    {
        if (auto* t = dynamic_cast<T*> (&c))
            out.push_back (t);
        for (auto* child : c.getChildren())
            findChildren<T> (*child, out);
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

    juce::MouseEvent mouse (juce::Component& c, juce::Point<int> pos, juce::Point<int> down, juce::ModifierKeys mods, int clicks = 1)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos.toFloat(), mods,
                                 juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now,
                                 down.toFloat(), now, clicks, pos != down);
    }

    const juce::ModifierKeys leftButton (juce::ModifierKeys::leftButtonModifier);
    const juce::ModifierKeys rightButton (juce::ModifierKeys::rightButtonModifier);

    // Opens a context menu. No waiting here: captureMenu polls for the menu and grabs it before
    // a background run's menu can close itself (see captureMenu).
    void rightClick (juce::Component& c, juce::Point<int> p)
    {
        c.mouseDown (mouse (c, p, p, rightButton));
    }

    juce::Image grab (juce::Component& c)
    {
        pump (300);
        return c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    }

    juce::Rectangle<int> boundsIn (juce::Component& root, juce::Component& child)
    {
        return root.getLocalArea (&child, child.getLocalBounds());
    }

    // Where the last menu was drawn by withOverlay(): the next crop grows to include all of it.
    juce::Rectangle<int> lastMenuArea;

    juce::Image crop (const juce::Image& img, juce::Rectangle<int> r)
    {
        if (! lastMenuArea.isEmpty())
            r = r.getUnion (lastMenuArea);
        lastMenuArea = {};
        r = r.getIntersection (img.getBounds());
        if (r.isEmpty())
            return img;
        return img.getClippedImage (r).createCopy();
    }

    void save (const juce::Image& img, const juce::String& name)
    {
        lastMenuArea = {};
        auto file = outDir.getChildFile (name + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat png;
        if (! out.openedOk() || ! png.writeImageToStream (img, out))
        {
            problem ("couldn't write " + file.getFullPathName());
            return;
        }
        ++shotCount;
        std::printf ("  %s.png  (%d x %d)\n", name.toRawUTF8(), img.getWidth(), img.getHeight());
    }

    //==============================================================================
    // Popup menus are separate desktop windows: open one, capture it, draw it onto a picture.

    int desktopCount()
    {
        return juce::Desktop::getInstance().getNumComponents();
    }

    juce::Image captureMenu (int countBefore, int waitMs = 250)
    {
        auto& d = juce::Desktop::getInstance();
        juce::Image result;
        juce::ignoreUnused (countBefore); // a menu being closed may still be counted, so look at every window

        // Capture the menu as soon as it appears. A menu with no target component closes itself on its
        // next timer tick when this program isn't the foreground app (e.g. when it runs from a terminal
        // while you use another window), so waiting the full time first can miss it.
        const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) waitMs;
        for (;;)
        {
            // JUCE names its menu windows "menu"; the drop shadows around them are separate desktop windows.
            for (int i = d.getNumComponents(); --i >= 0;)
            {
                if (auto* c = d.getComponent (i); c != nullptr && c->isVisible() && c->getName() == "menu")
                {
                    // Paint it over its own background colour (a desktop window's snapshot leaves it transparent).
                    result = juce::Image (juce::Image::ARGB, c->getWidth(), c->getHeight(), true);
                    juce::Graphics g (result);
                    g.fillAll (c->getLookAndFeel().findColour (juce::PopupMenu::backgroundColourId).withAlpha (1.0f));
                    c->paintEntireComponent (g, true);
                    break;
                }
            }
            if (result.isValid() || juce::Time::getMillisecondCounter() >= deadline)
                break;
            pump (5);
        }

        juce::PopupMenu::dismissAllActiveMenus();
        pump (200);
        if (! result.isValid())
            problem ("no menu appeared");
        return result;
    }

    juce::Image withOverlay (const juce::Image& base, const juce::Image& overlay, juce::Point<int> at)
    {
        auto out = base.createCopy();
        if (! overlay.isValid())
            return out;

        auto r = overlay.getBounds().withPosition (at);
        if (r.getRight() > out.getWidth() - 4)
            r.setX (juce::jmax (4, out.getWidth() - r.getWidth() - 4));
        if (r.getBottom() > out.getHeight() - 4)
            r.setY (juce::jmax (4, out.getHeight() - r.getHeight() - 4));

        juce::Graphics g (out);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.toFloat().translated (5.0f, 6.0f), 6.0f);
        g.setOpacity (1.0f); // images are drawn at the current colour's opacity
        g.drawImageAt (overlay, r.getX(), r.getY());
        g.setColour (juce::Colour (0xff3b82f6).withAlpha (0.7f));
        g.drawRect (r.expanded (1), 1);
        lastMenuArea = r.expanded (14);
        return out;
    }

    //==============================================================================
    // Numbered call-outs for the overview pictures.

    struct Callout
    {
        juce::Rectangle<int> area;
        juce::String label;
        juce::Point<int> badge; // where the number goes: an empty spot inside the area
    };

    juce::Image annotate (const juce::Image& base, const std::vector<Callout>& callouts)
    {
        auto out = base.createCopy();
        juce::Graphics g (out);
        const juce::Colour colour (0xffffd60a);

        for (auto& c : callouts)
        {
            const auto r = c.area.toFloat().reduced (2.0f);
            g.setColour (colour);
            g.drawRoundedRectangle (r, 5.0f, 2.5f);

            const auto badge = juce::Rectangle<float> (26.0f, 26.0f).withCentre (c.badge.toFloat());
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillEllipse (badge.translated (1.5f, 2.0f));
            g.setColour (colour);
            g.fillEllipse (badge);
            g.setColour (juce::Colours::black);
            g.setFont (theme::font (15.0f, true));
            g.drawText (c.label, badge, juce::Justification::centred, false);
        }
        return out;
    }

    //==============================================================================
    void dismissTips (juce::Component& editor)
    {
        pump (200);
        auto* card = findChild<TipCard> (editor);
        for (int i = 0; i < 12 && card != nullptr && card->isVisible(); ++i)
        {
            if (auto* b = findButton (*card, "Got it"))
                b->triggerClick();
            pump (80);
        }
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

        // Knobs left over from an earlier picture would show up in the Parameters panel.
        for (int i = 0; i < kNumParamSlots; ++i)
            if (const auto& s = p.document().state.slots[(size_t) i]; s.inUse() && ! p.document().paramUsedInTree (s.name))
                p.removeParameter (i);
    }

    /** Plays a few blocks of audio so voices, envelopes and the live frame marker move. */
    void playBlocks (FD2Processor& p, int blocks, juce::MidiBuffer first = {})
    {
        juce::AudioBuffer<float> buffer (2, 512);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi = first;
            p.processBlock (buffer, midi);
            if (b % 4 == 3)
                pump (10);
        }
    }

    void noteOn (FD2Processor& p, int note, float velocity = 0.8f)
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, note, velocity), 0);
        playBlocks (p, 8, m);
    }

    void allNotesOff (FD2Processor& p)
    {
        juce::MidiBuffer m;
        for (int n = 0; n < 128; ++n)
            m.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        playBlocks (p, 400, m); // let releases finish
    }

    /** Where row `index` of the formula tree is (no sketches above it), at nesting `depth`. */
    juce::Point<int> treeRow (int index, int depth = 0, int xOffset = 40)
    {
        return { 6 + 8 + depth * 20 + xOffset, 6 + index * 30 + 13 };
    }

    void setParam (FD2Processor& p, const char* id, float value)
    {
        if (auto* param = p.parameters().getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    }
} // namespace

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? juce::String (argv[1]) : juce::String ("docs/user-guide/images"));
    outDir.createDirectory();
    std::printf ("Writing screenshots to %s\n", outDir.getFullPathName().toRawUTF8());

    // Never touch the user's own files.
    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    TipStore::overrideFile() = temp.getChildFile ("fd2_doc_shots.tips");
    TipStore::overrideFile().deleteFile();
    FD2Processor::initPatchFileOverride() = temp.getChildFile ("fd2_doc_shots_init.fd2patch");
    FD2Processor::initPatchFileOverride().deleteFile();
    FD2Processor::uiSettingsFileOverride() = temp.getChildFile ("fd2_doc_shots_ui.settings");
    FD2Processor::uiSettingsFileOverride().deleteFile();

    FD2Processor p; // starts from the (empty) init patch, as a new instance does
    p.setPlayConfigDetails (0, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    waitForRender (p);

    std::unique_ptr<juce::AudioProcessorEditor> editorHolder (p.createEditorAndMakeActive());
    auto* edPtr = dynamic_cast<FD2Editor*> (editorHolder.get());
    if (edPtr == nullptr)
    {
        std::printf ("No editor\n");
        return 1;
    }
    auto& ed = *edPtr;
    ed.setSize (1360, 1060);
    pump (900); // the welcome tip appears after half a second

    auto* topBar = findChild<TopBar> (ed);
    auto* formulaBar = findChild<FormulaBar> (ed);
    auto* preview = &ed.previewPanel();
    std::vector<HarmonicsView*> strips;
    findChildren<HarmonicsView> (ed, strips);
    auto* palette = findChild<Palette> (ed);
    auto* treePanel = findChild<TreePanel> (ed);
    auto* tree = findChild<TreeEditor> (ed);
    auto* inspector = findChild<Inspector> (ed);
    auto* params = findChild<ParamPanel> (ed);
    auto* synth = findChild<SynthPanel> (ed);
    auto* keyboard = findChild<juce::MidiKeyboardComponent> (ed);
    auto* overlay = findChild<MutateOverlay> (ed);

    if (topBar == nullptr || formulaBar == nullptr || strips.size() < 2 || palette == nullptr || treePanel == nullptr
        || tree == nullptr || inspector == nullptr || params == nullptr || synth == nullptr || keyboard == nullptr || overlay == nullptr)
    {
        std::printf ("Editor parts not found\n");
        return 1;
    }

    auto* harmonics = strips[0];
    auto* phases = strips[1];
    auto& layers = treePanel->layersView();

    auto area = [&ed] (juce::Component* c) { return boundsIn (ed, *c); };
    auto shotOf = [&] (juce::Component* c, const juce::String& name, int margin = 0)
    {
        save (crop (grab (ed), area (c).expanded (margin)), name);
    };

    //==========================================================================
    std::printf ("Getting started\n");
    save (grab (ed), "01_first_launch");
    dismissTips (ed);

    // The overview: a small, typical sound with a knob.
    setFormula (p, "fold(saw(), sweep(0.1, drive))");
    p.setFrameSliderPosition (0.4f);
    p.select (p.document().state.root->id);
    waitForRender (p);
    dismissTips (ed);
    p.setStatus ("Wrapped saw() in fold.");
    {
        const auto full = grab (ed);
        save (full, "02_overview");

        const auto statusTop = area (tree).getBottom();
        const auto statusBottom = area (synth).getY();
        const auto status = juce::Rectangle<int> (0, statusTop, ed.getWidth(), statusBottom - statusTop);
        const auto at = [] (juce::Rectangle<int> r, int dx, int dy) { return r.getTopLeft().translated (dx, dy); };
        save (annotate (full, {
                  { area (topBar), "1", { area (topBar).getCentreX() + 90, area (topBar).getCentreY() } },
                  { area (formulaBar), "2", area (formulaBar).getCentre() },
                  { area (harmonics).getUnion (area (phases)), "3", at (area (harmonics), 122, 46) },
                  { area (preview), "4", at (area (preview), 430, 20) },
                  { area (palette), "5", { area (palette).getCentreX(), area (palette).getBottom() - 22 } },
                  { area (treePanel), "6", area (treePanel).getBottomRight().translated (-30, -30) },
                  { area (inspector), "7", at (area (inspector), area (inspector).getWidth() - 30, 18) },
                  { area (params), "8", at (area (params), 170, 20) },
                  { status, "9", { 330, status.getCentreY() } },
                  { area (synth).withLeft (0), "10", { area (synth).getRight() - 24, area (synth).getCentreY() } },
                  { area (keyboard).withLeft (0), "11", { area (keyboard).getRight() - 24, area (keyboard).getY() + 16 } },
              }),
              "02_overview_annotated");

        save (crop (full, area (topBar)), "03_top_bar");
    }

    // Menu and ? menu.
    {
        const auto base = grab (ed);
        auto* menuButton = findButton (*topBar, "Menu");
        const int before = desktopCount();
        menuButton->triggerClick();
        const auto menu = captureMenu (before);
        const auto at = area (menuButton).getBottomLeft().translated (0, 2);
        save (crop (withOverlay (base, menu, at), { 0, 0, juce::jmin (ed.getWidth(), at.x + menu.getWidth() + 60), at.y + menu.getHeight() + 30 }),
              "04_main_menu");

        auto* help = findButton (*topBar, "?");
        const int before2 = desktopCount();
        help->triggerClick();
        const auto helpMenu = captureMenu (before2);
        const auto at2 = area (help).getBottomRight().translated (-helpMenu.getWidth(), 2);
        save (crop (withOverlay (base, helpMenu, at2), { ed.getWidth() - 520, 0, 520, at2.y + helpMenu.getHeight() + 30 }), "05_help_menu");
    }

    // Tips: the shortcuts list, then a tip with an action (live variables in Poly).
    p.showTip ("shortcuts");
    pump (300);
    save (grab (ed), "06_shortcuts_tip");
    dismissTips (ed);

    setFormula (p, "fold(saw(), velocity)");
    waitForRender (p);
    pump (300);
    {
        auto full = grab (ed);
        auto* card = findChild<TipCard> (ed);
        if (card != nullptr && card->isVisible())
            save (crop (full, area (card).expanded (10)), "07_tip_live_variables");
        else
            problem ("live-variables tip not shown");
    }
    dismissTips (ed);

    // Safe output readout: on, then off with a clipping formula.
    setFormula (p, "saw() * 2.5");
    waitForRender (p);
    save (crop (grab (ed), area (topBar).withWidth (820)), "08a_safe_output_on");
    p.setSafeOutput (false);
    waitForRender (p);
    dismissTips (ed);
    save (crop (grab (ed), area (topBar).withWidth (820)), "08b_safe_output_off");
    p.setSafeOutput (true);
    waitForRender (p);

    //==========================================================================
    std::printf ("Formula bar\n");
    setFormula (p, "fold(saw(), 0.6) + 0.3 * sine(phase, 3)");
    {
        auto* root = p.document().state.root.get();
        p.select (root->children[1]->children[1]->id); // sine(phase, 3)
    }
    waitForRender (p);
    dismissTips (ed);
    p.setStatus ("Formula updated.");
    shotOf (formulaBar, "09_formula_bar_selection");

    formulaBar->mouseDoubleClick (mouse (*formulaBar, { 10 + 86 + 60, 16 }, { 10 + 86 + 60, 16 }, leftButton, 2));
    pump (100);
    shotOf (formulaBar, "10_formula_bar_editing");
    if (auto* te = findChild<juce::TextEditor> (*formulaBar))
    {
        te->setText ("fold(saw(), 0.6 + 0.3 * sine(phase, 3)", false);
        te->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
        pump (100);
        shotOf (formulaBar, "11_formula_bar_error");
        te->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        pump (100);
    }
    else
    {
        problem ("formula bar editor not found");
    }

    formulaBar->setFolded (true);
    pump (100);
    shotOf (formulaBar, "12_formula_bar_folded");
    formulaBar->setFolded (false);
    pump (100);

    //==========================================================================
    std::printf ("Views\n");
    // The wave view, with a part selected: the part in colour, the whole formula faint behind it.
    shotOf (preview, "13_wave_view");

    // Hovering the wave view: a crosshair that follows the curve, with its x and y.
    {
        const juce::Point<int> at (juce::roundToInt ((float) preview->getWidth() * 0.4f), preview->getHeight() / 3);
        preview->mouseMove (mouse (*preview, at, at, {}));
        shotOf (preview, "13b_wave_crosshair");
        preview->mouseExit (mouse (*preview, at, at, {}));
    }

    // A taller preview row for the 3D pictures.
    p.uiPreviewHeight = 640;
    ed.resized();
    p.loadTemplate (templateNamed ("FM growl"));
    p.select (p.document().state.root->id);
    waitForRender (p);
    click (*preview, "3D");
    waitForRender (p);
    dismissTips (ed);
    shotOf (preview, "14_view_3d");

    // The 3D view swept along a parameter instead of the frame.
    setFormula (p, "square(_, _, width)");
    waitForRender (p);
    dismissTips (ed);
    p.set3DAxis ("width");
    waitForRender (p);
    pump (300);
    shotOf (preview, "15_view_3d_parameter");
    p.set3DAxis ("frame");
    click (*preview, "Wave");
    p.uiPreviewHeight = -1;
    ed.resized();

    // Frame count menu.
    {
        std::vector<juce::ComboBox*> boxes;
        findChildren<juce::ComboBox> (*preview, boxes);
        juce::ComboBox* frames = nullptr;
        for (auto* b : boxes)
            if (b->isVisible() && b->getTooltip() == "Frame count")
                frames = b;
        if (frames != nullptr)
        {
            const auto base = grab (ed);
            const int before = desktopCount();
            frames->showPopup();
            const auto menu = captureMenu (before);
            const auto at = area (frames).getBottomLeft().translated (0, 2);
            save (crop (withOverlay (base, menu, at), area (preview).withHeight (at.y - area (preview).getY() + menu.getHeight() + 20)), "16_frame_count_menu");
        }
        else
        {
            problem ("frame count box not found");
        }
    }

    // Harmonics from the formula (green), then a drawn node's own drawing (orange).
    // Always in Waveform mode, and with the top bar in the picture, so the lit mode button shows
    // which mode the bars belong to (the strips mean different things in Spectral mode).
    p.setMode (Mode::Waveform);
    setFormula (p, "saw()");
    p.select (p.document().state.root->id);
    waitForRender (p);
    const auto stripsWithMode = [&] { return area (topBar).getUnion (area (phases)); };
    save (crop (grab (ed), stripsWithMode()), "17_harmonics_formula");

    {
        const auto base = grab (ed);
        const int before = desktopCount();
        const juce::Point<int> where (harmonics->getWidth() / 3, harmonics->getHeight() / 2);
        harmonics->mouseDown (mouse (*harmonics, where, where, leftButton));
        const auto menu = captureMenu (before);
        const auto at = area (harmonics).getPosition() + where;
        save (crop (withOverlay (base, menu, at), stripsWithMode()), "17c_harmonics_click_menu");
    }

    setFormula (p, "saw() + drawn * 0.5");
    p.select (drawnNodes (*p.document().state.root)[0]->id);
    p.beginDrawing();
    for (int h = 0; h < 32; ++h)
        p.setDrawn (h, h % 3 == 0 ? 0.95f - (float) h * 0.025f : (h % 3 == 1 ? 0.25f : 0.0f));
    p.endDrawing();
    p.beginDrawing (HarmonicChannel::Phases);
    for (int h = 0; h < 32; ++h)
        p.setDrawn (h, (float) (h % 4) * 0.25f);
    p.endDrawing();
    waitForRender (p);
    dismissTips (ed);
    save (crop (grab (ed), stripsWithMode()), "18_harmonics_drawn");

    {
        const auto base = grab (ed);
        const int before = desktopCount();
        const juce::Point<int> where (harmonics->getWidth() / 2, harmonics->getHeight() / 2);
        rightClick (*harmonics, where);
        const auto menu = captureMenu (before);
        const auto at = area (harmonics).getPosition() + where;
        save (crop (withOverlay (base, menu, at), { 0, 0, ed.getWidth(), juce::jmin (ed.getHeight(), at.y + menu.getHeight() + 30) }),
              "19_harmonics_menu");
    }

    phases->setCollapsed (true);
    pump (150);
    save (crop (grab (ed), area (harmonics).getUnion (area (phases)).getUnion (area (preview)).withHeight (area (phases).getBottom() - area (harmonics).getY() + 40)),
          "20_phase_collapsed");
    phases->setCollapsed (false);
    pump (150);

    // A finer grid (1/4x): drawn harmonics between the whole ones.
    setFormula (p, "saw()");
    setFormula (p, "drawn");
    p.select (drawnNodes (*p.document().state.root)[0]->id);
    p.uiHarmonicStep = kHarmonicTicks / 4;
    p.beginDrawing();
    for (const auto& [harmonic, level] : { std::pair { 1.0, 1.0f }, { 1.25, 0.7f }, { 2.0, 0.5f }, { 3.5, 0.65f },
                                           { 5.0, 0.4f }, { 7.75, 0.5f }, { 11.0, 0.3f }, { 13.25, 0.35f } })
        p.setDrawnAt (juce::roundToInt (harmonic * kHarmonicTicks), level);
    p.endDrawing();
    waitForRender (p);
    dismissTips (ed);
    save (crop (grab (ed), stripsWithMode()), "18b_harmonics_grid");
    p.uiHarmonicStep = kHarmonicTicks;
    p.uiHarmonicStart = kHarmonicTicks;

    // The same strips in Spectral mode: the formula bars are now the formula's own value for each harmonic.
    p.setMode (Mode::Spectral);
    setFormula (p, "falloff(1) * (0.2 + formant(12, 3))");
    p.select (p.document().state.root->id);
    waitForRender (p);
    dismissTips (ed);
    save (crop (grab (ed), stripsWithMode()), "17b_harmonics_spectral");
    p.setMode (Mode::Waveform);

    //==========================================================================
    std::printf ("Palette\n");
    // From here to Mutate, a shorter preview row gives the palette and the tree more room.
    p.uiPreviewHeight = 280;
    ed.resized();
    setFormula (p, "fold(saw(), 0.6)");
    p.select (p.document().state.root->id);
    waitForRender (p);
    palette->showGroup ({});
    shotOf (palette, "21_palette_groups");

    palette->showGroup ("Shapers");
    shotOf (palette, "22_palette_group_open");

    if (palette->previewEntry ("fold"))
    {
        pump (200);
        auto* card = findChild<PalettePreviewCard> (ed);
        save (crop (grab (ed), area (palette).getUnion (card != nullptr ? area (card).expanded (8) : juce::Rectangle<int>())), "23_palette_hover_preview");
    }
    else
    {
        problem ("palette preview");
    }
    palette->showGroup ("Spectral");
    if (palette->previewEntry ("formant"))
    {
        pump (200);
        auto* card = findChild<PalettePreviewCard> (ed);
        save (crop (grab (ed), area (palette).getUnion (card != nullptr ? area (card).expanded (8) : juce::Rectangle<int>())), "24_palette_hover_formant");
    }
    palette->previewEntry ({});

    if (auto* search = findChild<juce::TextEditor> (*palette))
    {
        search->setText ("bright", true);
        pump (100);
        shotOf (palette, "25_palette_search");
        search->setText ({}, true);
    }

    p.saveSelectionAsBlock ("my fold");
    palette->showGroup ("My blocks");
    shotOf (palette, "26_palette_my_blocks");
    palette->showGroup ("Playing");
    shotOf (palette, "27_palette_playing");
    palette->showGroup ({});

    //==========================================================================
    std::printf ("Tree\n");
    setFormula (p, "mix(fold(saw(), 0.6), _, 0.3)");
    p.select (p.document().state.root->id);
    waitForRender (p);
    dismissTips (ed);
    shotOf (treePanel, "28_tree");

    // Rows: 0 mix, 1 fold, 2 saw, 3 0.6, 4 empty, 5 0.3
    {
        const auto& root = *p.document().state.root;
        const auto foldId = root.children[0]->id;
        const auto sawId = root.children[0]->children[0]->id;

        // A block from the palette dragged over saw(): functions wrap.
        const juce::DragAndDropTarget::SourceDetails wrapDrag (encodeItem (InsertItem::function ("softclip")), palette, treeRow (2, 2));
        tree->itemDragEnter (wrapDrag);
        tree->itemDragMove (wrapDrag);
        shotOf (treePanel, "29_tree_drop_wrap");
        tree->itemDragExit (wrapDrag);

        const juce::DragAndDropTarget::SourceDetails valueDrag (encodeItem (InsertItem::number (0.5)), palette, treeRow (2, 2));
        tree->itemDragEnter (valueDrag);
        tree->itemDragMove (valueDrag);
        shotOf (treePanel, "30_tree_drop_replace");
        tree->itemDragExit (valueDrag);

        const juce::DragAndDropTarget::SourceDetails emptyDrag (encodeItem (InsertItem::function ("triangle")), palette, treeRow (4, 1));
        tree->itemDragEnter (emptyDrag);
        tree->itemDragMove (emptyDrag);
        shotOf (treePanel, "31_tree_drop_fill");
        tree->itemDragExit (emptyDrag);

        // A node dropped onto another node: the menu.
        {
            const auto base = grab (ed);
            const int before = desktopCount();
            const auto target = treeRow (3, 2); // 0.6
            const juce::DragAndDropTarget::SourceDetails nodeDrag ("node|" + juce::String ((juce::int64) sawId), tree, target);
            tree->itemDropped (nodeDrag);
            const auto menu = captureMenu (before);
            const auto at = boundsIn (ed, *tree).getPosition() + target;
            save (crop (withOverlay (base, menu, at), area (treePanel).getUnion (area (inspector))), "32_tree_node_drop_menu");
        }

        // Right-click a node: the context menu.
        {
            p.select (foldId);
            const auto base = grab (ed);
            const int before = desktopCount();
            tree->showContextMenu (foldId);
            const auto menu = captureMenu (before);
            const auto at = boundsIn (ed, *tree).getPosition() + treeRow (1, 1, 80);
            save (crop (withOverlay (base, menu, at), area (treePanel).getUnion (area (inspector))), "33_tree_context_menu");
        }

        // Typing a number in place.
        tree->startInlineEdit (root.children[2]->id);
        pump (100);
        shotOf (treePanel, "34_tree_inline_edit");
        if (auto* te = findChild<juce::TextEditor> (*tree))
            te->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        pump (100);

        // Bypass and collapse.
        p.editTree (foldId, [foldId] (NodePtr& r) { return toggleBypass (r, foldId); });
        waitForRender (p);
        shotOf (treePanel, "35_tree_bypassed");
        p.undo();
        waitForRender (p);
    }

    {
        const auto foldId = p.document().state.root->children[0]->id;
        p.toggleCollapsed (foldId);
        pump (100);
        shotOf (treePanel, "36_tree_collapsed");
        p.toggleCollapsed (foldId);
        pump (100);
    }

    // Thumbnails on every row.
    click (*treePanel, "Waves");
    waitForRender (p);
    shotOf (treePanel, "37_tree_thumbnails");
    click (*treePanel, "Waves");

    // Open the box.
    {
        const auto foldId = p.document().state.root->children[0]->id;
        p.select (foldId);
        waitForRender (p);
        shotOf (inspector, "38_inspector_block");
        p.openBox (foldId);
        waitForRender (p);
        dismissTips (ed);
        shotOf (treePanel, "39_open_the_box");
        p.undo();
        waitForRender (p);
    }

    // The inspector on a live variable (Poly): the lead-voice note.
    setFormula (p, "fold(saw(), velocity)");
    p.select (p.document().state.root->children[1]->id);
    waitForRender (p);
    dismissTips (ed);
    shotOf (inspector, "40_inspector_live_variable");

    // Sketches.
    setFormula (p, "fold(saw(), 0.6)");
    waitForRender (p);
    p.copyToNewSketch (p.document().state.root->id);
    p.select (p.document().state.sketches[0]->id);
    p.applyItem (p.document().state.sketches[0]->children[0]->id, InsertItem::function ("crush"), false);
    waitForRender (p);
    dismissTips (ed);
    save (grab (ed), "41_sketches");
    {
        const auto base = grab (ed);
        const int before = desktopCount();
        tree->showContextMenu (p.document().state.sketches[0]->id);
        const auto menu = captureMenu (before);
        const auto at = area (tree).getPosition() + juce::Point<int> (120, 140);
        save (crop (withOverlay (base, menu, at), area (treePanel).getUnion (area (inspector))), "42_sketch_menu");
    }
    {
        // The empty area below the last row starts a sketch (scroll to the bottom first).
        if (auto* vp = tree->findParentComponentOfClass<juce::Viewport>())
            vp->setViewPosition (0, juce::jmax (0, tree->getHeight() - vp->getViewHeight()));
        const auto zone = juce::Point<int> (tree->getWidth() / 2, tree->getHeight() - 24);
        const juce::DragAndDropTarget::SourceDetails sketchDrag (encodeItem (InsertItem::function ("triangle")), palette, zone);
        tree->itemDragEnter (sketchDrag);
        tree->itemDragMove (sketchDrag);
        shotOf (treePanel, "43_new_sketch_drop");
        tree->itemDragExit (sketchDrag);
        if (auto* vp = tree->findParentComponentOfClass<juce::Viewport>())
            vp->setViewPosition (0, 0);
    }
    p.deleteSketch (0);
    waitForRender (p);

    // Clicking "New sketch" de-selects the node; right-click offers Paste.
    setFormula (p, "fold(saw(), 0.6)");
    p.select (p.document().state.root->id);
    waitForRender (p);
    dismissTips (ed);
    {
        const juce::Point<int> row (tree->getWidth() / 3, treeRow (3).y);
        tree->mouseDown (mouse (*tree, row, row, leftButton));
        const auto base = grab (ed);
        const int before = desktopCount();
        rightClick (*tree, row);
        const auto menu = captureMenu (before);
        save (crop (withOverlay (base, menu, area (tree).getPosition() + row.translated (0, 22)), area (treePanel)), "43b_new_sketch_paste");
        p.select (p.document().state.root->children[0]->id); // ends the "New sketch" selection
        waitForRender (p);
    }

    //==========================================================================
    std::printf ("Parameters\n");
    setFormula (p, "fold(saw(), 0.6) * 0.8 + sine(phase, 2) * 0.2");
    {
        const auto& root = *p.document().state.root;
        p.makeParameter (root.children[0]->children[0]->children[1]->id); // 0.6
    }
    waitForRender (p);
    p.renameParameter (p.document().slotIndex ("p1"), "drive");
    {
        const auto& root = *p.document().state.root;
        p.makeParameter (root.children[1]->children[1]->id); // 0.2
    }
    waitForRender (p);
    p.renameParameter (p.document().slotIndex ("p1"), "shimmer");
    p.setParameterWheelDepth (p.document().slotIndex ("shimmer"), 0.5);
    p.createParameter ("p");
    waitForRender (p);
    dismissTips (ed);
    shotOf (params, "44_parameters");
    {
        std::vector<juce::Slider*> sliders;
        findChildren<juce::Slider> (*params, sliders);
        if (! sliders.empty())
        {
            auto* knob = sliders[0]->getParentComponent();
            const auto base = grab (ed);
            const int before = desktopCount();
            rightClick (*knob, { 20, 8 });
            const auto menu = captureMenu (before);
            const auto at = area (knob).getCentre();
            save (crop (withOverlay (base, menu, at), area (inspector).getUnion (area (params))), "45_parameter_menu");
        }
        else
        {
            problem ("no knobs");
        }
    }

    // Make parameter from the context menu, on a number.
    {
        setFormula (p, "fold(saw(), 0.6)");
        waitForRender (p);
        const auto id = p.document().state.root->children[1]->id;
        p.select (id);
        const auto base = grab (ed);
        const int before = desktopCount();
        tree->showContextMenu (id);
        const auto menu = captureMenu (before);
        const auto at = area (tree).getPosition() + juce::Point<int> (220, 30);
        save (crop (withOverlay (base, menu, at), area (treePanel).getUnion (area (inspector))), "46_make_parameter_menu");
    }

    //==========================================================================
    std::printf ("Mutate\n");
    p.uiPreviewHeight = -1;
    ed.resized();
    p.loadTemplate (templateNamed ("Folded sine"));
    p.select (p.document().state.root->id);
    p.setFrameSliderPosition (0.0f);
    waitForRender (p);
    dismissTips (ed);
    click (*topBar, "Mutate");
    waitForRender (p);
    pump (300);
    save (grab (ed), "47_mutate");
    dismissTips (ed);

    overlay->choose (2);
    waitForRender (p);
    save (grab (ed), "48_mutate_chosen");

    click (*overlay, "Across the wavetable");
    waitForRender (p);
    p.setFrameSliderPosition (0.7f);
    pump (200);
    overlay->setWhere (MutateOverlay::Where::Around);
    overlay->choose (1);
    waitForRender (p);
    save (grab (ed), "49_mutate_around_here");

    overlay->breedFromChosen();
    waitForRender (p);
    save (grab (ed), "50_mutate_bred");

    {
        const auto base = grab (ed);
        const int before = desktopCount();
        const auto ob = overlay->getLocalBounds().reduced (10);
        const juce::Point<int> tile (10 + ob.getWidth() / 8, 10 + 130 + (ob.getHeight() - 160) / 4);
        rightClick (*overlay, tile);
        const auto menu = captureMenu (before);
        save (withOverlay (base, menu, area (overlay).getPosition() + tile), "51_mutate_tile_menu");
    }

    click (*overlay, "Mixed");
    click (*overlay, "Something new");
    waitForRender (p);
    save (grab (ed), "52_mutate_something_new");
    click (*overlay, "Cancel");
    p.setFrameSliderPosition (0.0f);
    waitForRender (p);

    //==========================================================================
    std::printf ("Layers\n");
    p.uiPreviewHeight = 280;
    ed.resized();
    p.loadTemplate (templateNamed ("Harmonic layers"));
    treePanel->showTab (1);
    p.setFrameSliderPosition (0.5f);
    p.select (p.currentLayerStack().layerIds[1]);
    waitForRender (p);
    dismissTips (ed);
    save (grab (ed), "53_layers");
    shotOf (treePanel, "54_layers_panel");

    p.select (p.currentLayerStack().baseId);
    waitForRender (p);
    shotOf (treePanel, "54b_layers_base_buttons");
    p.select (p.currentLayerStack().layerIds[1]);
    waitForRender (p);

    {
        // "+ Layer" adds a blank layer on top, which asks for its source; clicking that opens the source menu.
        findButton (layers, "+ Layer")->triggerClick();
        waitForRender (p);
        dismissTips (ed);
        const int last = (int) p.currentLayerStack().layerIds.size() - 1;
        shotOf (treePanel, "90_layers_blank");

        const auto chip = layers.layerSourceBounds (last).getCentre();
        const auto base = grab (ed);
        const int before = desktopCount();
        layers.mouseDown (mouse (layers, chip, chip, leftButton));
        const auto menu = captureMenu (before, 0); // this menu closes itself if left waiting
        save (crop (withOverlay (base, menu, boundsIn (ed, layers).getPosition() + chip.translated (0, 12)),
                    area (treePanel).getUnion (area (inspector)).withBottom (ed.getHeight())),
              "55_layers_add_menu");

        p.undo();
        p.select (p.currentLayerStack().layerIds[1]);
        waitForRender (p);
    }

    {
        const auto header = layers.layerHeaderBounds (1);
        const juce::Point<int> chip (header.getX() + 8 + 4 + 30, header.getY() + 4 + 10);
        const auto base = grab (ed);
        const int before = desktopCount();
        layers.mouseDown (mouse (layers, chip, chip, leftButton));
        const auto menu = captureMenu (before, 0); // this menu closes itself if left waiting
        save (crop (withOverlay (base, menu, boundsIn (ed, layers).getPosition() + chip.translated (0, 12)), area (treePanel).getUnion (area (inspector))),
              "56_layers_mode_menu");
    }

    {
        const auto lane = layers.layerCurveArea (1);
        const auto base = grab (ed);
        const int before = desktopCount();
        rightClick (layers, lane.getCentre());
        const auto menu = captureMenu (before);
        save (crop (withOverlay (base, menu, boundsIn (ed, layers).getPosition() + lane.getCentre()), area (treePanel).getUnion (area (inspector)).withBottom (ed.getHeight())),
              "57_layers_lane_menu");
    }

    // Every blend mode, a muted layer, an effect with a dry/wet curve.
    p.addLayers ({ { BlendMode::Blend, parseFormula ("fold(dry, 0.7)").root, "folded (dry/wet)" } });
    p.setCurve (strengthCurveNode (*p.document().state.root)->id, curvePreset (CurvePreset::FromHere, 0.6, CurveShape::Exponential), "Curve: From here on");
    p.addLayers ({ { BlendMode::FM, harmonicWave (3, Mode::Waveform), "FM by harmonic 3" } });
    p.setCurve (strengthCurveNode (*p.document().state.root)->id, curvePreset (CurvePreset::Middle, 0.5, CurveShape::Steps), "Curve: Middle only");
    p.toggleLayerMute (p.currentLayerStack().layerIds[0]);
    waitForRender (p);
    dismissTips (ed);
    save (grab (ed), "58_layers_modes");

    // Snap grid and a taller lane.
    p.loadTemplate (templateNamed ("Harmonic layers"));
    p.select (p.currentLayerStack().layerIds[1]);
    waitForRender (p);
    p.uiCurveSnap = true;
    p.uiCurveGridColumns = 8;
    p.uiCurveGridRows = 4;
    pump (200);
    {
        const auto lane = layers.layerCurveArea (1);
        const juce::Point<int> down (lane.getCentreX(), lane.getBottom() + 3);
        layers.mouseDown (mouse (layers, down, down, leftButton));
        layers.mouseDrag (mouse (layers, down.translated (0, 110), down, leftButton));
        layers.mouseUp (mouse (layers, down.translated (0, 110), down, leftButton));
        pump (150);
    }
    shotOf (treePanel, "59_layers_snap_tall");
    {
        const auto base = grab (ed);
        auto* snapButton = findButton (layers, "Snap 8x4");
        if (snapButton != nullptr)
        {
            const int before = desktopCount();
            snapButton->triggerClick();
            const auto menu = captureMenu (before);
            save (crop (withOverlay (base, menu, area (snapButton).getBottomLeft().translated (0, 2)), area (treePanel).getUnion (area (inspector))),
                  "60_layers_snap_menu");
        }
        else
        {
            problem ("snap button");
        }
        auto* smooth = findButton (layers, "Smooth off");
        if (smooth != nullptr)
        {
            const int before = desktopCount();
            smooth->triggerClick();
            const auto menu = captureMenu (before);
            save (crop (withOverlay (base, menu, area (smooth).getBottomLeft().translated (0, 2)), area (treePanel).getUnion (area (inspector))),
                  "61_layers_smooth_menu");
        }
        else
        {
            problem ("smooth button");
        }
    }
    p.uiCurveSnap = false;

    // The eraser (hold Ctrl over a lane) on a densely painted curve.
    p.loadTemplate (templateNamed ("Harmonic layers"));
    p.select (p.currentLayerStack().layerIds[0]);
    waitForRender (p);
    {
        const auto lane = layers.layerCurveArea (0);
        auto at = [lane] (float fx, float fy)
        {
            return juce::Point<int> (lane.getX() + juce::roundToInt (fx * (float) (lane.getWidth() - 1)),
                                     lane.getBottom() - 3 - juce::roundToInt (fy * (float) (lane.getHeight() - 6)));
        };
        const auto down = at (0.05f, 0.5f);
        layers.mouseDown (mouse (layers, down, down, leftButton));
        for (float fx = 0.05f; fx <= 0.95f; fx += 0.01f)
            layers.mouseDrag (mouse (layers, at (fx, 0.5f + 0.4f * std::sin (fx * 19.0f) * std::sin (fx * 3.0f)), down, leftButton));
        layers.mouseUp (mouse (layers, at (0.95f, 0.5f), down, leftButton));
        pump (150);
        const auto hover = at (0.45f, 0.5f);
        layers.mouseMove (mouse (layers, hover, hover, juce::ModifierKeys (juce::ModifierKeys::commandModifier)));
        pump (150);
        shotOf (treePanel, "62_layers_eraser");
        layers.mouseMove (mouse (layers, hover, hover, {}));
    }

    // A strength that is a formula, shown dashed.
    p.loadTemplate (templateNamed ("Harmonic layers"));
    {
        const auto layerId = p.currentLayerStack().layerIds[2];
        p.setLayerStrength (layerId, parseFormula ("sweep(0, 1, 0.7)").root, "sweep(0, 1, 0.7)");
        p.select (layerId);
    }
    waitForRender (p);
    shotOf (treePanel, "63_layers_formula_strength");

    // A curve that drives an input (not a layer).
    setFormula (p, "fold(saw(), curve)");
    p.select (curveNodes (*p.document().state.root)[0]->id);
    p.setCurve (p.document().state.selectedId, curvePreset (CurvePreset::FadeIn, 0.5, CurveShape::Smooth), "Curve: Fade in");
    waitForRender (p);
    dismissTips (ed);
    shotOf (treePanel, "64_layers_loose_curve");

    // Automation lanes: curves in ordinary inputs, with their own ranges. The template is a whole sound, so
    // put every synth knob back afterwards.
    p.loadTemplate (templateNamed ("Automation lanes"));
    p.select (p.document().state.root->id);
    p.setFrameSliderPosition (0.5f);
    waitForRender (p);
    dismissTips (ed);
    {
        // Dragging the middle dot of the first lane (4.5 in a range of 1 to 6), so the frame and value readout shows.
        const auto lane = layers.automationCurveArea (0);
        const juce::Point<int> down (lane.getX() + (lane.getWidth() - 1) / 2,
                                     lane.getBottom() - 3 - juce::roundToInt (0.7f * (float) (lane.getHeight() - 6)));
        const auto to = down.translated (lane.getWidth() / 12, lane.getHeight() / 5);
        layers.mouseDown (mouse (layers, down, down, leftButton));
        layers.mouseDrag (mouse (layers, to, down, leftButton));
        shotOf (treePanel, "64b_layers_automation");
        layers.mouseUp (mouse (layers, to, down, leftButton));
        p.undo();
        waitForRender (p);
    }
    {
        const auto lane = layers.automationCurveArea (1);
        const juce::Point<int> where (lane.getX() + lane.getWidth() * 3 / 8, lane.getCentreY()); // between dots
        const auto base = grab (ed);
        const int before = desktopCount();
        rightClick (layers, where);
        const auto menu = captureMenu (before);
        save (crop (withOverlay (base, menu, boundsIn (ed, layers).getPosition() + where),
                    area (treePanel).getUnion (area (inspector)).withBottom (ed.getHeight())),
              "64c_layers_automation_menu");
    }
    for (auto* param : p.getParameters())
        param->setValueNotifyingHost (param->getDefaultValue());
    p.setFrameSliderPosition (0.5f);

    // Dragging a palette block between two lanes adds a layer there.
    p.loadTemplate (templateNamed ("Harmonic layers"));
    p.select (p.currentLayerStack().layerIds[0]);
    waitForRender (p);
    {
        const auto a = layers.layerCurveArea (0), b = layers.layerCurveArea (1);
        const juce::Point<int> gap (a.getX() - 120, (a.getBottom() + 3 + b.getY() - 3) / 2);
        const juce::DragAndDropTarget::SourceDetails drag (encodeItem (InsertItem::function ("fold")), palette, gap);
        layers.itemDragEnter (drag);
        layers.itemDragMove (drag);
        shotOf (treePanel, "65_layers_drop_between");
        layers.itemDragExit (drag);

        const juce::Point<int> onCurve = b.getCentre();
        const juce::DragAndDropTarget::SourceDetails strengthDrag (encodeItem (InsertItem::function ("sweep")), palette, onCurve);
        layers.itemDragEnter (strengthDrag);
        layers.itemDragMove (strengthDrag);
        shotOf (treePanel, "66_layers_drop_strength");
        layers.itemDragExit (strengthDrag);
    }

    // The harmonic strip's "Enter Harmonics..." prompt.
    {
        TextPrompt::show (*harmonics, { 120, 40, 8, 8 }, "Harmonics", { "Harmonics (9, 2 5 7, 1-6)" }, { "2 5 7" }, [] (const juce::StringArray&) {});
        pump (300);
        auto* box = findChild<juce::CallOutBox> (ed);
        save (crop (grab (ed), area (harmonics).getUnion (box != nullptr ? area (box) : juce::Rectangle<int>())), "67_harmonics_enter");
        if (box != nullptr)
            box->dismiss();
        pump (300);
    }

    // Curves in the tree.
    treePanel->showTab (0);
    p.select (p.document().state.root->id);
    waitForRender (p);
    shotOf (treePanel, "68_tree_curves");
    {
        const auto base = grab (ed);
        const int before = desktopCount();
        const auto curveId = curveNodes (*p.document().state.root)[0]->id;
        p.select (curveId);
        tree->showContextMenu (curveId);
        const auto menu = captureMenu (before);
        save (crop (withOverlay (base, menu, area (tree).getPosition() + juce::Point<int> (260, 80)), area (treePanel).getUnion (area (inspector))),
              "69_tree_curve_menu");
    }

    //==========================================================================
    std::printf ("Spectral and effects\n");
    p.uiPreviewHeight = -1;
    ed.resized();
    p.loadTemplate (templateNamed ("Vowel (spectral)"));
    p.select (p.document().state.root->id);
    p.setFrameSliderPosition (0.3f);
    waitForRender (p);
    dismissTips (ed);
    save (grab (ed), "70_spectral_mode");

    p.loadTemplate (templateNamed ("Draw your own (spectral)"));
    p.select (drawnNodes (*p.document().state.root)[0]->id);
    waitForRender (p);
    dismissTips (ed);
    save (crop (grab (ed), area (topBar).getUnion (area (preview))), "71_spectral_drawn");

    p.setMode (Mode::Waveform);
    setFormula (p, "lpf(saw(), frame, 0.3)");
    p.select (p.document().state.root->id);
    p.setFrameSliderPosition (0.45f);
    palette->showGroup ("Effects");
    waitForRender (p);
    dismissTips (ed);
    save (grab (ed), "72_effect_blocks");
    palette->showGroup ({});

    //==========================================================================
    std::printf ("Synth controls\n");
    setFormula (p, "saw()");
    p.setFrameSliderPosition (0.0f);
    waitForRender (p);
    synth->showTab (0);
    shotOf (synth, "73_synth_tab");
    synth->showTab (1);
    shotOf (synth, "74_voice_tab");
    synth->showTab (2);
    shotOf (synth, "75_fx_tab");

    setParam (p, ids::reverbMix, 0.2f);
    setParam (p, ids::chorusMix, 0.4f);
    p.routeFrameTo (ids::reverbMix, 0.6f);
    p.routeFrameTo (ids::chorusDepth, -0.4f);
    setFormula (p, "morph(saw(), square())");
    p.setFrameSliderPosition (0.5f);
    noteOn (p, 60);
    pump (300);
    shotOf (synth, "76_fx_frame_routes");
    {
        std::vector<juce::Slider*> sliders;
        findChildren<juce::Slider> (*synth, sliders);
        juce::Slider* reverb = nullptr;
        for (auto* s : sliders)
            if (s->isVisible() && s->getTooltip() == "Reverb wet mix")
                reverb = s;
        if (reverb != nullptr)
        {
            const auto base = grab (ed);
            const int before = desktopCount();
            rightClick (*reverb, reverb->getLocalBounds().getCentre());
            const auto menu = captureMenu (before);
            const auto at = area (reverb).getCentre().translated (-menu.getWidth() / 2, -menu.getHeight() - 30);
            save (crop (withOverlay (base, menu, at), area (synth).withTop (area (synth).getY() - 220).withLeft (area (synth).getRight() - 700)),
                  "77_knob_frame_menu");
        }
        else
        {
            problem ("reverb knob");
        }
    }
    allNotesOff (p);

    setParam (p, ids::fltType, 2.0f);
    setParam (p, ids::fltCutoff, 900.0f);
    p.routeFrameTo (ids::fltCutoff, 0.5f);
    synth->showTab (1);
    pump (200);
    shotOf (synth, "78_voice_filter_route");
    for (int r = 0; r < 4; ++r)
        p.clearFrameRoute (r);
    setParam (p, ids::fltType, 0.0f);
    setParam (p, ids::reverbMix, 0.0f);
    setParam (p, ids::chorusMix, 0.0f);
    synth->showTab (0);

    //==========================================================================
    std::printf ("Modulation and playing\n");
    setFormula (p, "morph(saw(), fold(sine(), 0.8))");
    p.setFrameSliderPosition (0.1f);
    p.select (p.document().state.root->id);
    waitForRender (p);
    {
        const juce::DragAndDropTarget::SourceDetails envDrag ("mod|env", synth, { 0, 0 });
        preview->itemDragEnter (envDrag);
        pump (100);
        save (crop (grab (ed), area (preview).getUnion (area (synth))), "79_frame_slider_drop");
        preview->itemDropped (envDrag);
        pump (100);
    }
    setParam (p, ids::modA, 1.5f);
    setParam (p, ids::envToFrame, 0.8f);
    noteOn (p, 60);
    playBlocks (p, 60);
    pump (300);
    save (crop (grab (ed), area (preview).getUnion (area (synth))), "80_live_frame_marker");
    allNotesOff (p);
    setParam (p, ids::envToFrame, 0.0f);

    // Mono mode and the live readout.
    setParam (p, ids::voiceMode, 1.0f);
    setFormula (p, "fold(sine(), velocity)");
    waitForRender (p);
    noteOn (p, 64, 0.8f);
    for (int i = 0; i < 30; ++i)
    {
        playBlocks (p, 2);
        pump (15);
    }
    waitForRender (p);
    dismissTips (ed);
    shotOf (preview, "81_live_readout");
    allNotesOff (p);
    setParam (p, ids::voiceMode, 0.0f);

    // Hear selection.
    setFormula (p, "fold(saw(), 0.6) + 0.3 * sine(phase, 3)");
    p.select (p.document().state.root->children[1]->id);
    p.setHearSelection (true);
    waitForRender (p);
    dismissTips (ed);
    save (crop (grab (ed), area (topBar).getUnion (area (preview)).getUnion (area (harmonics))), "82_hear_selection");
    p.setHearSelection (false);

    // Drone and the keyboard.
    p.keyboardState().noteOn (1, 60, 0.8f);
    playBlocks (p, 4);
    p.setDrone (true);
    playBlocks (p, 4);
    p.keyboardState().noteOff (1, 60, 0.0f);
    playBlocks (p, 4);
    topBar->refresh();
    pump (300);
    save (crop (grab (ed), area (topBar)), "83_drone_on");
    p.keyboardState().noteOn (1, 64, 0.8f);
    p.keyboardState().noteOn (1, 67, 0.8f);
    playBlocks (p, 4);
    pump (200);
    shotOf (keyboard, "84_keyboard");
    p.keyboardState().allNotesOff (1);
    p.setDrone (false);
    allNotesOff (p);

    //==========================================================================
    std::printf ("Layout\n");
    setFormula (p, "fold(saw(), sweep(0.1, 0.9))");
    p.select (p.document().state.root->id);
    waitForRender (p);
    p.uiSynthFolded = true;
    p.uiKeyboardFolded = true;
    formulaBar->setFolded (true);
    ed.resized();
    pump (200);
    save (grab (ed), "85_panels_folded");
    p.uiFormulaHidden = true;
    p.uiKeyboardFolded = false;
    ed.resized();
    pump (200);
    save (grab (ed), "86_formula_hidden");
    p.uiFormulaHidden = false;
    p.uiSynthFolded = false;
    formulaBar->setFolded (false);
    ed.resized();

    ed.setSize (1100, 760);
    pump (300);
    save (grab (ed), "87_minimum_size");
    ed.setSize (1360, 1060);
    pump (300);

    //==========================================================================
    std::printf ("Importing audio\n");
    {
        // A saw that turns into a square over two seconds (its even harmonics fade out), as a WAV file.
        const auto wavFile = temp.getChildFile ("fd2_doc_shots_saw_to_square.wav");
        {
            constexpr int length = 88200;
            constexpr double period = 400.4;
            juce::AudioBuffer<float> buffer (1, length);
            for (int i = 0; i < length; ++i)
            {
                const double t = (double) i / length;
                double v = 0.0;
                for (int h = 1; h <= 25; ++h)
                    v += std::sin (juce::MathConstants<double>::twoPi * h * i / period) / h * (h % 2 == 1 ? 1.0 : 1.0 - t);
                buffer.setSample (0, i, (float) (0.4 * v));
            }
            wavFile.deleteFile();
            std::unique_ptr<juce::OutputStream> stream (wavFile.createOutputStream());
            juce::WavAudioFormat wav;
            if (auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (16)))
                writer->writeFromAudioSampleBuffer (buffer, 0, length);
        }

        auto* target = dynamic_cast<juce::FileDragAndDropTarget*> (&ed);
        auto* importOverlay = findChild<ImportOverlay> (ed);
        if (target == nullptr || importOverlay == nullptr)
        {
            std::printf ("Import parts not found\n");
            ++problemCount;
        }
        else
        {
            const juce::StringArray files { wavFile.getFullPathName() };
            target->fileDragEnter (files, 0, 0);

            // Hover "Pitch average" (into the formula), as if dragging the file there.
            juce::Point<int> spot;
            for (int y = 0; y < importOverlay->getHeight() && spot.isOrigin(); y += 4)
                for (int x = 0; x < importOverlay->getWidth() && spot.isOrigin(); x += 8)
                    if (auto c = importOverlay->choiceAt ({ x, y }); c.has_value() && c->settings.mode == ImportMode::PitchAverage && ! c->asSketch)
                        spot = ed.getLocalPoint (importOverlay, juce::Point<int> (x + 40, y + 6));
            target->fileDragMove (files, spot.x, spot.y);
            pump (100);
            save (grab (ed), "88_import_overlay");

            target->filesDropped (files, spot.x, spot.y);
            waitForRender (p);
            p.select (p.document().state.root->id);
            p.setFrameSliderPosition (0.5f);
            waitForRender (p);
            pump (300);
            save (crop (grab (ed), area (treePanel).getUnion (area (inspector))), "89_imported_sample");
        }
        wavFile.deleteFile();
    }

    std::printf ("\n%d screenshots, %d problems\n", shotCount, problemCount);

    editorHolder.reset();
    pump (100);
    return problemCount == 0 ? 0 : 2;
}
