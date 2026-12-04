#include "PluginEditor.h"

#include "ui/Prompt.h"

#include <algorithm>

namespace fd2
{

FD2Editor::FD2Editor (FD2Processor& p)
    : AudioProcessorEditor (p),
      proc (p),
      topBar (p),
      formulaBar (p),
      preview (p),
      harmonics (p),
      phaseView (p, HarmonicChannel::Phases),
      palette (p),
      tree (p),
      inspector (p),
      paramPanel (p),
      synthPanel (p),
      keyboardComponent (p.keyboardState(), juce::KeyboardComponentBase::horizontalKeyboard),
      mutateOverlay (p),
      palettePreview (p)
{
    setLookAndFeel (&lookAndFeel);
    // Text JUCE draws with its default font (menus, the keyboard's labels) follows the theme's fonts too.
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    juce::Typeface::clearTypefaceCache();

    addAndMakeVisible (topBar);
    addAndMakeVisible (formulaBar);
    addAndMakeVisible (preview);
    addAndMakeVisible (harmonics);
    addAndMakeVisible (phaseView);
    addAndMakeVisible (palette);
    addAndMakeVisible (tree);
    addAndMakeVisible (inspector);
    addAndMakeVisible (paramPanel);
    addAndMakeVisible (synthPanel);
    addAndMakeVisible (keyboardComponent);
    addAndMakeVisible (synthFold);
    addAndMakeVisible (keyboardFold);
    addAndMakeVisible (rowSplitter);
    addAndMakeVisible (harmonicsSplitter);
    addChildComponent (phaseSplitter);
    addChildComponent (mutateOverlay);
    addChildComponent (importOverlay);

    rowSplitter.setTooltip ("Drag to resize. Double-click to reset.");
    rowSplitter.onDragStart = [this] { dragStartSize = preview.getBottom() - harmonics.getY(); };
    rowSplitter.onDrag = [this] (int delta) { proc.uiPreviewHeight = dragStartSize + delta; resized(); };
    rowSplitter.onReset = [this] { proc.uiPreviewHeight = -1; resized(); };

    harmonicsSplitter.setTooltip ("Drag to resize. Double-click to reset.");
    harmonicsSplitter.onDragStart = [this] { dragStartSize = harmonics.getHeight(); };
    harmonicsSplitter.onDrag = [this] (int delta) { proc.uiHarmonicsHeight = dragStartSize + delta; resized(); };
    harmonicsSplitter.onReset = [this] { proc.uiHarmonicsHeight = -1; resized(); };

    phaseSplitter.setTooltip ("Drag to resize. Double-click to reset.");
    phaseSplitter.onDragStart = [this] { dragStartSize = phaseView.getHeight(); };
    phaseSplitter.onDrag = [this] (int delta) { proc.uiPhaseHeight = dragStartSize + delta; resized(); };
    phaseSplitter.onReset = [this] { proc.uiPhaseHeight = -1; resized(); };
    phaseView.onCollapsedChanged = [this] { resized(); };
    addChildComponent (palettePreview);
    addChildComponent (tipCard);

    palette.onHoverEntry = [this] (const PaletteEntry& entry, juce::Rectangle<int> boundsInPalette, bool immediate)
    {
        const auto anchor = getLocalArea (&palette, boundsInPalette);
        palettePreview.showFor (entry, anchor, palette.getRight(), immediate);
        if (tipCard.isVisible())
            tipCard.toFront (false);
    };
    palette.onHoverEnd = [this] { palettePreview.clear(); };

    tipCard.onDismiss = [this]
    {
        tipStore.markSeen (tipCard.currentId());
        tipCard.setVisible (false);
        showNextTip();
    };
    tipCard.onAction = [this]
    {
        if (auto* p = proc.parameters().getParameter (ids::voiceMode))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (1.0f);
            p->endChangeGesture();
        }
        proc.setStatus ("Switched to Mono");
        tipCard.onDismiss();
    };
    tipCard.onTurnOff = [this]
    {
        tipStore.setEnabled (false);
        tipQueue.clear();
        tipCard.setVisible (false);
        proc.setStatus ("Tips off (? menu to re-enable)");
    };

    keyboardComponent.setAvailableRange (24, 108);
    keyboardComponent.setLowestVisibleKey (24);
    keyboardComponent.setWantsKeyboardFocus (false);
    keyboardComponent.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::accent.withAlpha (0.6f));
    keyboardComponent.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::accent.withAlpha (0.25f));
    keyboardComponent.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, theme::keyWhite);
    keyboardComponent.setColour (juce::MidiKeyboardComponent::blackNoteColourId, theme::keyBlack);
    keyboardComponent.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme::keyLine);
    keyboardComponent.setColour (juce::MidiKeyboardComponent::textLabelColourId,
                                 theme::keyWhite.getPerceivedBrightness() > 0.5f ? theme::keyBlack.withAlpha (0.75f) : theme::textDim);
    keyboardComponent.setScrollButtonsVisible (false);

    topBar.onMutate = [this] { openMutate(); };
    topBar.onHelp = [this] (juce::Component& anchor) { showHelpMenu (anchor); };
    topBar.onMenu = [this] (juce::Component& anchor) { showMainMenu (anchor); };

    synthFold.onToggle = [this] { proc.uiSynthFolded = ! proc.uiSynthFolded.load(); resized(); };
    keyboardFold.onToggle = [this] { proc.uiKeyboardFolded = ! proc.uiKeyboardFolded.load(); resized(); };
    tree.onMutate = [this] { openMutate(); };

    proc.addListener (this);

    // Opens at the size last used; the first time, 80% of the screen's height.
    constexpr int minWidth = 1100, minHeight = 760, defaultWidth = 1360;
    juce::Rectangle<int> screen (defaultWidth, 1125);
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        screen = display->userBounds.toNearestInt();
    const int maxWidth = juce::jmax (2400, screen.getWidth()), maxHeight = juce::jmax (1600, screen.getHeight());
    const int savedWidth = proc.uiEditorWidth.load(), savedHeight = proc.uiEditorHeight.load();
    const int width = savedWidth > 0 ? savedWidth : juce::jmin (defaultWidth, screen.getWidth());
    const int height = savedHeight > 0 ? savedHeight : juce::roundToInt (screen.getHeight() * 0.8);

    // The children were added after setLookAndFeel(): let them rebuild their parts (slider text boxes...) with it.
    sendLookAndFeelChange();

    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, maxWidth, maxHeight);
    setSize (juce::jlimit (minWidth, maxWidth, width), juce::jlimit (minHeight, maxHeight, height));
    setWantsKeyboardFocus (true);

    juce::Component::SafePointer<FD2Editor> safe (this);
    juce::Timer::callAfterDelay (500, [safe] { if (safe != nullptr) safe->requestTip ("welcome"); });
}

FD2Editor::~FD2Editor()
{
    // Closing the editor (or quitting the standalone app) keeps the layout for next time.
    proc.uiEditorWidth = getWidth();
    proc.uiEditorHeight = getHeight();
    proc.saveUiSettings();

    proc.removeListener (this);
    setLookAndFeel (nullptr);
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        juce::Typeface::clearTypefaceCache();
    }
}

void FD2Editor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    g.setColour (theme::panel);
    g.fillRect (statusArea);
    g.setColour (theme::accent.withAlpha (0.8f));
    g.fillEllipse (statusArea.getX() + 10.0f, statusArea.getCentreY() - 3.0f, 6.0f, 6.0f);
    g.setColour (theme::textDim);
    g.setFont (theme::font (13.0f));
    g.drawText (proc.getStatus(), statusArea.withTrimmedLeft (24).withTrimmedRight (8), juce::Justification::centredLeft, true);
}

void FD2Editor::resized()
{
    auto area = getLocalBounds();

    topBar.setBounds (area.removeFromTop (juce::jlimit (36, 76, theme::scaled (42))));

    // The formula bar can be folded to one line (its arrow) or hidden (Menu > Show).
    const bool formulaShown = ! proc.uiFormulaHidden.load();
    formulaBar.setVisible (formulaShown);
    if (formulaShown)
        formulaBar.setBounds (area.removeFromTop (formulaBar.preferredHeight (area.getWidth())));

    // The keyboard and the synth controls each fold away to a slim bar; both folded share one bar.
    const bool keysFolded = proc.uiKeyboardFolded.load(), synthFolded = proc.uiSynthFolded.load();
    keyboardFold.setFolded (keysFolded);
    synthFold.setFolded (synthFolded);
    keyboardComponent.setVisible (! keysFolded);
    synthPanel.setVisible (! synthFolded);

    const int foldH = FoldTab::foldedHeight();
    const int stripW = FoldTab::stripWidth();

    if (keysFolded && synthFolded)
    {
        auto bar = area.removeFromBottom (foldH);
        synthFold.setBounds (bar.removeFromLeft (bar.getWidth() / 2));
        keyboardFold.setBounds (bar);
    }
    else
    {
        if (keysFolded)
        {
            keyboardFold.setBounds (area.removeFromBottom (foldH));
        }
        else
        {
            auto row = area.removeFromBottom (58);
            keyboardFold.setBounds (row.removeFromLeft (stripW));
            keyboardComponent.setBounds (row);
            keyboardComponent.setKeyWidth ((float) keyboardComponent.getWidth() / 50.0f); // 50 white keys: C1 to C8
        }

        if (synthFolded)
        {
            synthFold.setBounds (area.removeFromBottom (foldH));
        }
        else
        {
            auto row = area.removeFromBottom (juce::jmin (area.getHeight() / 3, SynthPanel::preferredHeight()));
            synthFold.setBounds (row.removeFromLeft (stripW));
            synthPanel.setBounds (row);
        }
    }

    statusArea = area.removeFromBottom (theme::scaled (26));

    // The preview row is the harmonics strip, then the phase strip (which folds away), on top of the
    // wave view (as in Serum). Every split can be changed with the splitters; the sizes are kept with the project.
    constexpr int minHarmonics = 64, minPhase = 44, minWave = 150, minTree = 200, gap = 6;
    const bool phaseOpen = ! phaseView.isCollapsed();
    const int automaticPhase = 56;
    const int wantedPhase = proc.uiPhaseHeight > 0 ? proc.uiPhaseHeight.load() : automaticPhase;
    // Everything the phase strip takes: the strip and its splitter, or just the folded title bar.
    const int phaseCollapsedH = HarmonicsView::collapsedHeight();
    const int minPhaseBlock = phaseOpen ? minPhase + gap : phaseCollapsedH;
    const int minRow = minHarmonics + gap + minPhaseBlock + minWave;

    const int automaticHeight = juce::jlimit (minRow, 470, area.getHeight() / 2)
                              + (phaseOpen ? automaticPhase + gap : phaseCollapsedH);
    const int wantedHeight = proc.uiPreviewHeight > 0 ? proc.uiPreviewHeight.load() : automaticHeight;
    const int rowHeight = juce::jlimit (minRow, juce::jmax (minRow, area.getHeight() - minTree), wantedHeight);
    auto previewRow = area.removeFromTop (rowHeight);
    rowSplitter.setBounds (area.removeFromTop (gap));

    const int phaseBlock = phaseOpen ? juce::jlimit (minPhase, juce::jmax (minPhase, rowHeight - minHarmonics - gap - minWave - gap), wantedPhase) + gap
                                     : phaseCollapsedH;

    const int automaticHarmonics = juce::jlimit (minHarmonics, 150, (rowHeight - phaseBlock) * 3 / 10);
    const int wantedHarmonics = proc.uiHarmonicsHeight > 0 ? proc.uiHarmonicsHeight.load() : automaticHarmonics;
    const int harmonicsHeight = juce::jlimit (minHarmonics, juce::jmax (minHarmonics, rowHeight - phaseBlock - minWave - gap), wantedHarmonics);
    harmonics.setBounds (previewRow.removeFromTop (harmonicsHeight));
    harmonicsSplitter.setBounds (previewRow.removeFromTop (gap));

    phaseSplitter.setVisible (phaseOpen);
    if (phaseOpen)
    {
        phaseView.setBounds (previewRow.removeFromTop (phaseBlock - gap));
        phaseSplitter.setBounds (previewRow.removeFromTop (gap));
    }
    else
    {
        phaseView.setBounds (previewRow.removeFromTop (phaseBlock));
    }
    preview.setBounds (previewRow);


    palette.setBounds (area.removeFromLeft (juce::jmin (area.getWidth() / 4, theme::scaled (230))));
    auto right = area.removeFromRight (juce::jmin (area.getWidth() / 3, theme::scaled (330)));
    inspector.setBounds (right.removeFromTop (juce::jmax (170, right.getHeight() * 3 / 5)));
    paramPanel.setBounds (right);
    tree.setBounds (area);

    // Mutate covers the preview row and the middle row, so its tiles are big enough to show motion across frames.
    mutateOverlay.setBounds (preview.getBounds().getUnion (harmonics.getBounds()).getUnion (phaseView.getBounds()).getUnion (tree.getBounds()));
    importOverlay.setBounds (getLocalBounds().withTrimmedTop (topBar.getBottom()));

    layoutTipCard();
}

void FD2Editor::layoutTipCard()
{
    const bool welcome = tipCard.currentId() == "welcome" || tipCard.currentId() == "shortcuts";
    const int w = juce::jmin (getWidth() - 28, theme::scaled (welcome ? 520 : 420));
    const int h = tipCard.preferredHeight (w);

    if (welcome)
        tipCard.setBounds (getLocalBounds().withSizeKeepingCentre (w, h));
    else
        tipCard.setBounds (getWidth() - w - 14, statusArea.getY() - h - 10, w, h);
}

void FD2Editor::tipEvent (const juce::String& id)
{
    requestTip (id);
}

void FD2Editor::requestTip (const juce::String& id, bool force)
{
    if (findTip (id) == nullptr)
        return;

    if (! force && (! tipStore.enabled() || tipStore.seen (id)))
        return;

    if ((tipCard.isVisible() && tipCard.currentId() == id) || tipQueue.contains (id))
        return;

    tipQueue.add (id);
    if (! tipCard.isVisible())
        showNextTip();
}

void FD2Editor::showNextTip()
{
    if (tipQueue.isEmpty())
        return;

    const auto id = tipQueue[0];
    tipQueue.remove (0);

    if (auto* tip = findTip (id))
    {
        const bool offerMono = id == "live-variables" && ! proc.isMonoMode();
        tipCard.show (*tip, offerMono ? "Switch to Mono" : juce::String());
        layoutTipCard();
        tipCard.setVisible (true);
        tipCard.toFront (false);
    }
}

void FD2Editor::showHelpMenu (juce::Component& anchor)
{
    juce::PopupMenu m;
    m.addItem (1, "Welcome tip");
    m.addItem (2, "Keyboard shortcuts");
    m.addSeparator();
    m.addItem (3, "Reset tips");
    m.addItem (4, "Tips on", true, tipStore.enabled());

    juce::Component::SafePointer<FD2Editor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor), [safe] (int r)
    {
        if (safe == nullptr)
            return;

        auto& self = *safe;
        switch (r)
        {
            case 1: self.requestTip ("welcome", true); break;
            case 2: self.requestTip ("shortcuts", true); break;
            case 3:
                self.tipStore.resetAll();
                self.proc.setStatus ("Tips reset");
                break;
            case 4:
                self.tipStore.setEnabled (! self.tipStore.enabled());
                self.proc.setStatus (self.tipStore.enabled() ? "Tips on" : "Tips off");
                break;
            default: break;
        }
    });
}

//==============================================================================
namespace
{
    /** Two colour pickers (main, second) and a reset, for themes whose colours can be chosen. */
    class ColourPickerPanel : public juce::Component,
                              private juce::ChangeListener
    {
    public:
        ColourPickerPanel (juce::Colour main, juce::Colour second, std::function<void (juce::Colour, juce::Colour)> changed)
            : onChange (std::move (changed))
        {
            for (auto* s : { &mainPicker, &secondPicker })
            {
                s->setColour (juce::ColourSelector::backgroundColourId, juce::Colours::transparentBlack);
                s->setColour (juce::ColourSelector::labelTextColourId, theme::textDim);
                s->addChangeListener (this);
                addAndMakeVisible (*s);
            }
            mainPicker.setCurrentColour (main, juce::dontSendNotification);
            secondPicker.setCurrentColour (second, juce::dontSendNotification);

            reset.onClick = [this]
            {
                mainPicker.setCurrentColour (theme::defaultMainColour(), juce::dontSendNotification);
                secondPicker.setCurrentColour (theme::defaultSecondColour(), juce::dontSendNotification);
                if (onChange)
                    onChange ({}, {});
            };
            addAndMakeVisible (reset);
            setSize (2 * 260 + 30, 330);
        }

        void paint (juce::Graphics& g) override
        {
            g.setColour (theme::textDim);
            const int h = theme::scaled (18);
            for (auto [picker, title] : { std::pair { &mainPicker, "Main" }, std::pair { &secondPicker, "Second" } })
                theme::drawSectionTitle (g, picker->getBounds().withY (6).withHeight (h), title);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10);
            auto bottom = r.removeFromBottom (theme::scaled (26));
            reset.setBounds (bottom.removeFromRight (theme::scaled (70)));
            r.removeFromTop (theme::scaled (20));
            r.removeFromBottom (6);
            mainPicker.setBounds (r.removeFromLeft (260));
            r.removeFromLeft (10);
            secondPicker.setBounds (r);
        }

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override
        {
            if (onChange)
                onChange (mainPicker.getCurrentColour(), secondPicker.getCurrentColour());
        }

        static constexpr int flags = juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour
                                   | juce::ColourSelector::showColourspace;
        juce::ColourSelector mainPicker { flags }, secondPicker { flags };
        juce::TextButton reset { "Reset" };
        std::function<void (juce::Colour, juce::Colour)> onChange;
    };

    /** Granular UI text/button scaler with slider, presets and default reset. */
    class UiScalePanel : public juce::Component
    {
    public:
        UiScalePanel (float initialScale, std::function<void (float)> changed)
            : onChange (std::move (changed)), currentScale (initialScale)
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange (theme::kMinUiScale, theme::kMaxUiScale, 0.01);
            slider.setDoubleClickReturnValue (true, theme::kDefaultUiScale);
            slider.setValue (initialScale, juce::dontSendNotification);
            slider.setTooltip ("Drag to scale fonts, buttons and menus (double-click: reset)");
            slider.onValueChange = [this] { apply ((float) slider.getValue()); };
            addAndMakeVisible (slider);

            static constexpr float kPresets[] = { 0.85f, 1.0f, 1.15f, 1.25f, 1.5f, 1.75f };
            for (float p : kPresets)
            {
                auto* b = presetButtons.add (new juce::TextButton (juce::String (juce::roundToInt (p * 100.0f)) + "%"));
                b->setWantsKeyboardFocus (false);
                b->onClick = [this, p]
                {
                    slider.setValue (p, juce::dontSendNotification);
                    apply (p);
                };
                addAndMakeVisible (b);
                presetValues.push_back (p);
            }

            reset.setWantsKeyboardFocus (false);
            reset.setTooltip ("Reset to default (" + juce::String (juce::roundToInt (theme::kDefaultUiScale * 100.0f)) + "%)");
            reset.onClick = [this]
            {
                slider.setValue (theme::kDefaultUiScale, juce::dontSendNotification);
                apply (theme::kDefaultUiScale);
            };
            addAndMakeVisible (reset);

            updatePresets();
            const int w = juce::jlimit (330, 500, theme::scaled (360));
            const int h = juce::jlimit (152, 236, theme::scaled (162));
            setSize (w, h);
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (12, 10);
            auto top = r.removeFromTop (juce::jmax (18, getHeight() / 8));
            theme::drawSectionTitle (g, top.withTrimmedRight (64), "UI size");
            g.setColour (theme::accent);
            g.setFont (theme::mono (13.0f));
            g.drawText (juce::String (juce::roundToInt (currentScale * 100.0f)) + "%", top, juce::Justification::centredRight, false);

            g.setColour (theme::textDim);
            g.setFont (theme::font (11.0f));
            g.drawText ("Scales text & buttons; keeps views and knobs fixed",
                        r.removeFromTop (juce::jmax (16, getHeight() / 9)), juce::Justification::centredLeft, true);

            const auto bottom = getLocalBounds().reduced (12, 10).removeFromBottom (reset.getHeight());
            g.setColour (theme::textFaint);
            g.setFont (theme::font (11.0f));
            g.drawText ("75% - 200%   (default " + juce::String (juce::roundToInt (theme::kDefaultUiScale * 100.0f)) + "%)",
                        bottom.withTrimmedRight (reset.getWidth() + 8), juce::Justification::centredLeft, true);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (12, 10);
            r.removeFromTop (juce::jmax (18, getHeight() / 8) + juce::jmax (16, getHeight() / 9) + 4);
            const int btnH = juce::jlimit (24, 34, getHeight() / 6);
            auto bottom = r.removeFromBottom (btnH);
            reset.setBounds (bottom.removeFromRight (juce::jlimit (64, 110, getWidth() / 5)));

            r.removeFromBottom (8);
            auto presets = r.removeFromBottom (btnH);
            const int gap = 4;
            const int n = presetButtons.size();
            const int bw = (presets.getWidth() - gap * (n - 1)) / juce::jmax (1, n);
            for (int i = 0; i < n; ++i)
            {
                presetButtons[i]->setBounds (presets.removeFromLeft (i == n - 1 ? presets.getWidth() : bw));
                presets.removeFromLeft (gap);
            }

            r.removeFromBottom (6);
            slider.setBounds (r);
        }

    private:
        void apply (float s)
        {
            currentScale = juce::jlimit (theme::kMinUiScale, theme::kMaxUiScale, std::round (s * 100.0f) / 100.0f);
            updatePresets();
            if (onChange)
                onChange (currentScale);
            repaint();
        }

        void updatePresets()
        {
            for (int i = 0; i < presetButtons.size(); ++i)
                presetButtons[i]->setToggleState (std::abs (currentScale - presetValues[(size_t) i]) < 0.005f, juce::dontSendNotification);
        }

        juce::Slider slider;
        juce::OwnedArray<juce::TextButton> presetButtons;
        std::vector<float> presetValues;
        juce::TextButton reset { "Reset" };
        std::function<void (float)> onChange;
        float currentScale = theme::kDefaultUiScale;
    };
} // namespace

void FD2Editor::showColourPicker (juce::Component& anchor)
{
    if (! theme::hasCustomColours())
        return;

    juce::Component::SafePointer<FD2Editor> safe (this);
    auto panel = std::make_unique<ColourPickerPanel> (theme::accent, theme::accent2, [safe] (juce::Colour main, juce::Colour second)
    {
        if (safe == nullptr)
            return;
        auto& p = safe->proc;
        // Transparent (from Reset) means the theme's own colours.
        p.uiMainColour = main == theme::defaultMainColour() ? juce::Colour() : main;
        p.uiSecondColour = second == theme::defaultSecondColour() ? juce::Colour() : second;
        theme::setCustomColours (p.uiMainColour, p.uiSecondColour);
        p.saveUiSettings();
        safe->themeColoursChanged();
    });
    juce::CallOutBox::launchAsynchronously (std::move (panel), getLocalArea (&anchor, anchor.getLocalBounds()), this);
}

void FD2Editor::showUiScalePicker (juce::Component& anchor)
{
    juce::Component::SafePointer<FD2Editor> safe (this);
    auto panel = std::make_unique<UiScalePanel> (proc.uiScale.load(), [safe] (float scale)
    {
        if (safe != nullptr)
            safe->applyUiScale (scale);
    });
    juce::CallOutBox::launchAsynchronously (std::move (panel), getLocalArea (&anchor, anchor.getLocalBounds()), this);
}

void FD2Editor::applyUiScale (float scale)
{
    const float clamped = juce::jlimit (theme::kMinUiScale, theme::kMaxUiScale, std::round (scale * 100.0f) / 100.0f);
    proc.uiScale = clamped;
    theme::setUiScale (clamped);
    proc.saveUiSettings();
    sendLookAndFeelChange();
    resized();
    repaint();
    proc.setStatus ("UI size: " + juce::String (juce::roundToInt (clamped * 100.0f)) + "%");
}

void FD2Editor::themeColoursChanged()
{
    lookAndFeel.refreshColours();
    keyboardComponent.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::accent.withAlpha (0.6f));
    keyboardComponent.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::accent.withAlpha (0.25f));
    sendLookAndFeelChange();
    repaint();
}

void FD2Editor::showMainMenu (juce::Component& anchor)
{
    enum
    {
        kUndo = 1, kRedo, kInit = 10, kOpen = 20, kSave, kSaveAs, kSaveInit = 30, kResetInit,
        kShowFormula = 40, kFoldFormula, kShowSynth, kShowKeyboard, kUiScale = 58, kColours = 59, kTheme = 60,
        kImport = 200, kImportSketch = 300, kTemplate = 1000
    };

    const auto& doc = proc.document();
    auto item = [] (int id, const juce::String& text, bool enabled = true, bool ticked = false, const juce::String& shortcut = {})
    {
        juce::PopupMenu::Item i (text);
        i.itemID = id;
        i.isEnabled = enabled;
        i.isTicked = ticked;
        i.shortcutKeyDescription = shortcut;
        return i;
    };

    juce::PopupMenu m;
    m.addItem (item (kUndo, "Undo", doc.canUndo(), false, "Ctrl+Z"));
    m.addItem (item (kRedo, "Redo", doc.canRedo(), false, "Ctrl+Y"));
    m.addSeparator();

    const bool customInit = FD2Processor::hasCustomInitPatch();
    m.addItem (item (kInit, customInit ? "New (custom init)" : "New"));

    // One submenu per category, in the order the categories first appear.
    juce::PopupMenu templateMenu;
    const auto& list = templates();
    std::vector<std::string> categories;
    for (auto& t : list)
        if (std::find (categories.begin(), categories.end(), t.category) == categories.end())
            categories.push_back (t.category);
    for (auto& category : categories)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].category == category)
                sub.addItem (kTemplate + (int) i, toJuce (list[i].name));
        templateMenu.addSubMenu (toJuce (category), sub);
    }
    m.addSubMenu ("New from template", templateMenu);
    m.addSeparator();

    const auto current = proc.currentPatchFile();
    m.addItem (item (kOpen, "Open patch..."));
    m.addItem (item (kSave, current.existsAsFile() ? "Save '" + current.getFileNameWithoutExtension() + "'" : juce::String ("Save patch..."), true));
    m.addItem (item (kSaveAs, "Save patch as..."));

    juce::PopupMenu importMenu, importSketchMenu;
    const auto importChoices = importMenuChoices();
    for (size_t i = 0; i < importChoices.size(); ++i)
    {
        importMenu.addItem (item (kImport + (int) i, importChoices[i].first + "..."));
        importSketchMenu.addItem (item (kImportSketch + (int) i, importChoices[i].first + "..."));
    }
    importMenu.addSeparator();
    importMenu.addSubMenu ("To sketch", importSketchMenu);
    m.addSubMenu ("Import audio", importMenu);

    juce::PopupMenu initMenu;
    initMenu.addItem (item (kSaveInit, "Save as init patch"));
    initMenu.addItem (item (kResetInit, "Reset init patch", customInit));
    m.addSubMenu (customInit ? "Init patch (custom)" : "Init patch", initMenu);
    m.addSeparator();

    juce::PopupMenu show;
    show.addItem (item (kShowFormula, "Formula bar", true, ! proc.uiFormulaHidden.load()));
    show.addItem (item (kFoldFormula, "Fold formula bar", ! proc.uiFormulaHidden.load(), proc.uiFormulaFolded.load()));
    show.addItem (item (kShowSynth, "Synth controls", true, ! proc.uiSynthFolded.load()));
    show.addItem (item (kShowKeyboard, "Keyboard", true, ! proc.uiKeyboardFolded.load()));
    m.addSubMenu ("Show", show);

    juce::PopupMenu themes;
    for (int i = 0; i < theme::numThemes(); ++i)
        themes.addItem (item (kTheme + i, theme::themeName (i), true, theme::themeId (i) == proc.uiTheme));
    themes.addSeparator();
    themes.addItem (item (kColours, "Colours...", theme::hasCustomColours()));
    m.addSubMenu ("Theme", themes);
    m.addItem (item (kUiScale, "UI size (" + juce::String (juce::roundToInt (proc.uiScale.load() * 100.0f)) + "%)..."));

    juce::Component::SafePointer<FD2Editor> safe (this);
    juce::Component::SafePointer<juce::Component> safeAnchor (&anchor);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor), [safe, safeAnchor] (int r)
    {
        if (safe == nullptr || r == 0)
            return;

        auto& self = *safe;
        auto& p = self.proc;

        if (r == kUiScale)
        {
            self.showUiScalePicker (safeAnchor != nullptr ? *safeAnchor : static_cast<juce::Component&> (self));
            return;
        }

        if (r == kColours)
        {
            self.showColourPicker (safeAnchor != nullptr ? *safeAnchor : static_cast<juce::Component&> (self));
            return;
        }

        if (r >= kTheme && r < kTheme + theme::numThemes())
        {
            p.uiTheme = theme::themeId (r - kTheme);
            p.saveUiSettings();
            p.setStatus ("Theme: " + theme::themeName (r - kTheme) + " (reopen window)");
            return;
        }

        if (r >= kTemplate && r < kTemplate + (int) templates().size())
        {
            p.loadTemplate (templates()[(size_t) (r - kTemplate)]);
            return;
        }

        const auto choices = importMenuChoices();
        for (int sketch = 0; sketch < 2; ++sketch)
        {
            const int first = sketch == 0 ? kImport : kImportSketch;
            if (r >= first && r < first + (int) choices.size())
            {
                auto choice = choices[(size_t) (r - first)].second;
                choice.asSketch = sketch == 1;
                self.chooseAudioToImport (choice);
                return;
            }
        }

        switch (r)
        {
            case kUndo:      p.undo(); break;
            case kRedo:      p.redo(); break;
            case kInit:      p.loadInitPatch(); break;
            case kOpen:      self.openPatch(); break;
            case kSave:      self.savePatch (! p.currentPatchFile().existsAsFile()); break;
            case kSaveAs:    self.savePatch (true); break;
            case kSaveInit:
                if (const auto error = p.saveAsInitPatch(); error.isNotEmpty())
                    p.setStatus (error);
                break;
            case kResetInit: p.resetInitPatch(); break;
            case kShowFormula:
                p.uiFormulaHidden = ! p.uiFormulaHidden.load();
                self.resized();
                break;
            case kFoldFormula: self.formulaBar.setFolded (! p.uiFormulaFolded.load()); break;
            case kShowSynth:   p.uiSynthFolded = ! p.uiSynthFolded.load(); self.resized(); break;
            case kShowKeyboard: p.uiKeyboardFolded = ! p.uiKeyboardFolded.load(); self.resized(); break;
            default: break;
        }
    });
}

//==============================================================================
bool FD2Editor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (FD2Processor::isAudioFile (f))
            return true;
    return false;
}

void FD2Editor::fileDragEnter (const juce::StringArray& files, int x, int y)
{
    juce::StringArray audio;
    for (auto& f : files)
        if (FD2Processor::isAudioFile (f))
            audio.add (f);

    importOverlay.begin (audio);
    importOverlay.hover (importOverlay.getLocalPoint (this, juce::Point<int> (x, y)));
}

void FD2Editor::fileDragMove (const juce::StringArray&, int x, int y)
{
    importOverlay.hover (importOverlay.getLocalPoint (this, juce::Point<int> (x, y)));
}

void FD2Editor::fileDragExit (const juce::StringArray&)
{
    importOverlay.end();
}

void FD2Editor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const auto choice = importOverlay.choiceAt (importOverlay.getLocalPoint (this, juce::Point<int> (x, y)));
    importOverlay.end();

    juce::StringArray audio;
    for (auto& f : files)
        if (FD2Processor::isAudioFile (f))
            audio.add (f);

    if (choice.has_value() && ! audio.isEmpty())
        runImport (audio, *choice);
}

void FD2Editor::chooseAudioToImport (const ImportChoice& choice)
{
    const bool several = choice.settings.mode == ImportMode::SingleCycle;
    fileChooser = std::make_unique<juce::FileChooser> ("Import audio", juce::File(), "*.wav;*.wave;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    const int chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                    | (several ? juce::FileBrowserComponent::canSelectMultipleItems : 0);

    juce::Component::SafePointer<FD2Editor> safe (this);
    fileChooser->launchAsync (chooserFlags, [safe, choice] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;
        juce::StringArray paths;
        for (auto& f : chooser.getResults())
            paths.add (f.getFullPathName());
        if (! paths.isEmpty())
            safe->runImport (paths, choice);
    });
}

void FD2Editor::runImport (const juce::StringArray& files, const ImportChoice& choice)
{
    if (! choice.askFixedSize || files.size() != 1)
    {
        if (const auto error = proc.importAudioFiles (files, choice.settings, choice.asSketch); error.isNotEmpty())
            proc.setStatus (error);
        return;
    }

    // Fixed, typed: samples per cycle, or a note name (needs the file's sample rate).
    juce::String error;
    auto source = FD2Processor::loadAudioFile (juce::File (files[0]), error);
    if (source == nullptr)
    {
        proc.setStatus (error);
        return;
    }

    juce::Component::SafePointer<FD2Editor> safe (this);
    TextPrompt::show (*this, getLocalBounds().withSizeKeepingCentre (10, 10), "Fixed cycle length",
                      { "Samples or note (1024, C2)" }, { "2048" },
                      [safe, source, choice] (const juce::StringArray& values)
    {
        if (safe == nullptr)
            return;
        const int size = fixedSizeFromText (values[0], source->sampleRate);
        if (size == 0)
        {
            safe->proc.setStatus ("Invalid cycle length");
            return;
        }
        auto settings = choice.settings;
        settings.fixedSize = size;
        if (const auto e = safe->proc.importAudio (source, settings, choice.asSketch); e.isNotEmpty())
            safe->proc.setStatus (e);
    });
}

void FD2Editor::openPatch()
{
    const auto current = proc.currentPatchFile();
    auto folder = current.existsAsFile() ? current.getParentDirectory() : FD2Processor::defaultPatchFolder();
    folder.createDirectory();

    fileChooser = std::make_unique<juce::FileChooser> ("Open patch", folder, juce::String ("*") + FD2Processor::kPatchExtension);
    juce::Component::SafePointer<FD2Editor> safe (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;
        const auto file = chooser.getResult();
        if (file == juce::File())
            return;
        if (const auto error = safe->proc.loadPatchFile (file); error.isNotEmpty())
            safe->proc.setStatus (error);
    });
}

void FD2Editor::savePatch (bool askForName)
{
    const auto current = proc.currentPatchFile();
    if (! askForName && current != juce::File())
    {
        if (const auto error = proc.savePatchFile (current); error.isNotEmpty())
            proc.setStatus (error);
        return;
    }

    auto folder = current != juce::File() ? current.getParentDirectory() : FD2Processor::defaultPatchFolder();
    folder.createDirectory();
    const auto suggested = folder.getChildFile ((current != juce::File() ? current.getFileNameWithoutExtension() : juce::String ("My sound"))
                                                + FD2Processor::kPatchExtension);

    fileChooser = std::make_unique<juce::FileChooser> ("Save patch", suggested, juce::String ("*") + FD2Processor::kPatchExtension);
    juce::Component::SafePointer<FD2Editor> safe (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr)
            return;
        auto file = chooser.getResult();
        if (file == juce::File())
            return;
        if (! file.hasFileExtension (FD2Processor::kPatchExtension))
            file = file.withFileExtension (FD2Processor::kPatchExtension);
        if (const auto error = safe->proc.savePatchFile (file); error.isNotEmpty())
            safe->proc.setStatus (error);
    });
}

bool FD2Editor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (mods.isCommandDown() && key.getKeyCode() == 'Z')
    {
        if (mods.isShiftDown())
            proc.redo();
        else
            proc.undo();
        return true;
    }

    if (mods.isCommandDown() && key.getKeyCode() == 'Y')
    {
        proc.redo();
        return true;
    }

    if (mods.isCommandDown() && key.getKeyCode() == 'M')
    {
        openMutate();
        return true;
    }

    if (key == juce::KeyPress::spaceKey && proc.isStandalone())
    {
        proc.setDrone (! proc.isDroneOn());
        topBar.refresh();
        if (proc.isDroneOn())
            proc.setStatus ("Drone: " + FD2Processor::noteName (proc.droneNote()));
        return true;
    }

    if (key == juce::KeyPress::escapeKey && tipCard.isVisible())
    {
        tipCard.onDismiss();
        return true;
    }

    if (key == juce::KeyPress::escapeKey && mutateOverlay.isVisible())
    {
        mutateOverlay.cancel();
        return true;
    }

    return false;
}

void FD2Editor::statusChanged()
{
    repaint (statusArea);
}

void FD2Editor::openMutate()
{
    mutateOverlay.open();
    mutateOverlay.toFront (true);
    if (tipCard.isVisible())
        tipCard.toFront (false);
    requestTip ("mutate");
}

} // namespace fd2
