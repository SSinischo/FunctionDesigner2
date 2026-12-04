#include "SynthPanel.h"

#include "ui/Theme.h"

namespace fd2
{

/** A knob's slider that hands a right-click to its owner (for the frame route menu) instead of moving. */
class SynthPanel::KnobSlider : public juce::Slider
{
public:
    KnobSlider() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow) {}

    std::function<void()> onPopupMenu;

    void mouseDown (const juce::MouseEvent& e) override
    {
        popupClick = e.mods.isPopupMenu() && onPopupMenu != nullptr;
        if (popupClick)
            onPopupMenu();
        else
            juce::Slider::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! popupClick)
            juce::Slider::mouseDrag (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! popupClick)
            juce::Slider::mouseUp (e);
        popupClick = false;
    }

private:
    bool popupClick = false;
};

struct SynthPanel::Knob
{
    KnobSlider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String paramId;
    FrameTarget frameTarget = FrameTarget::None; // what a frame route to this knob moves (None: not routable)

    // What the knob shows of its frame route, so it only repaints on a change.
    bool shownRouted = false;
    float shownAmount = 0.0f, shownNow = -1.0f;

    juce::Rectangle<int> area() const { return slider.getBounds().getUnion (label.getBounds()); }
};

/** A draggable modulation source: ENV, LFO... onto the frame slider (or the mod wheel onto a parameter knob),
    or FRAME onto an FX or filter knob. `dragDescription` is what the drop targets see ("mod|env", "fxmod|frame"). */
class SynthPanel::ModChip : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    ModChip (juce::String dragDescription, juce::String text, juce::Colour c)
        : description (std::move (dragDescription)), label (std::move (text)), colour (c)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (colour.withAlpha (0.2f));
        theme::fillBox (g, r, 4.0f);
        g.setColour (colour);
        theme::strokeBox (g, r, 4.0f, 1.0f);
        g.setFont (theme::font (11.0f, true));
        g.drawText (label, getLocalBounds(), juce::Justification::centred);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 4)
            return;

        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
            if (! c->isDragAndDropActive())
                c->startDragging (description, this, juce::ScaledImage (createComponentSnapshot (getLocalBounds())));
    }

private:
    juce::String description, label;
    juce::Colour colour;
};

//==============================================================================
/** The FX tab's list of frame routes: a FRAME chip to drag onto knobs, then one row per route
    (target, a bipolar amount bar to drag, x to remove; right-click for amounts). */
class SynthPanel::FrameRoutesView : public juce::Component
{
public:
    explicit FrameRoutesView (FD2Processor& p) : proc (p)
    {
        chip = std::make_unique<ModChip> ("fxmod|frame", "FRAME", theme::accentBlue);
        chip->setTooltip ("Drag to an FX or filter knob");
        addAndMakeVisible (*chip);
    }

    /** Repaints when a route changed (polled by the panel's timer). */
    void refresh()
    {
        juce::String sig;
        for (int i = 0; i < kNumFrameRoutes; ++i)
            sig << (int) proc.frameRouteTarget (i) << ":" << juce::roundToInt (proc.frameRouteAmount (i) * 1000.0f) << ";";
        if (sig != signature)
        {
            signature = sig;
            repaint();
        }
    }

    void resized() override
    {
        chip->setBounds (getLocalBounds().removeFromTop (theme::scaled (18)).removeFromLeft (theme::scaled (64)));
    }

    void paint (juce::Graphics& g) override
    {
        const auto used = usedRoutes();
        if (used.empty())
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::font (10.5f));
            g.drawFittedText ("Drag FRAME to a knob\nor right-click one", getLocalBounds().withTrimmedTop (theme::scaled (22)), juce::Justification::topLeft, 2);
            return;
        }

        for (size_t k = 0; k < used.size(); ++k)
        {
            const int route = used[k];
            const auto row = rowBounds ((int) k);
            const auto name = row.withWidth (nameWidth());
            const auto bar = barBounds (row).toFloat();
            const auto cross = crossBounds (row);
            const float amount = proc.frameRouteAmount (route);

            g.setColour (theme::text);
            g.setFont (theme::font (10.5f));
            g.drawText (frameTargetName (proc.frameRouteTarget (route)), name, juce::Justification::centredLeft, true);

            g.setColour (theme::background);
            theme::fillBox (g, bar, 2.0f);
            const float zero = bar.getCentreX();
            const float x = zero + amount * bar.getWidth() * 0.5f;
            g.setColour (theme::accentBlue.withAlpha (0.75f));
            theme::fillBox (g, juce::Rectangle<float> (juce::jmin (zero, x), bar.getY(), std::abs (x - zero), bar.getHeight()), 2.0f);
            g.setColour (theme::outline);
            g.drawVerticalLine ((int) zero, bar.getY(), bar.getBottom());
            g.setColour (theme::text);
            g.setFont (theme::font (9.5f));
            const int pct = juce::roundToInt (amount * 100.0f);
            g.drawText ((pct > 0 ? "+" : "") + juce::String (pct) + "%", bar.toNearestInt(), juce::Justification::centred);

            g.setColour (theme::textDim);
            g.setFont (theme::font (11.0f));
            g.drawText (juce::String::charToString (0x00d7), cross, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragRoute = -1;
        const auto used = usedRoutes();
        for (size_t k = 0; k < used.size(); ++k)
        {
            const auto row = rowBounds ((int) k);
            if (! row.contains (e.getPosition()))
                continue;

            const int route = used[k];
            if (crossBounds (row).contains (e.getPosition()))
            {
                proc.clearFrameRoute (route);
            }
            else if (e.mods.isPopupMenu())
            {
                showMenu (route);
            }
            else
            {
                dragRoute = route;
                dragStart = proc.frameRouteAmount (route);
                dragWidth = (float) juce::jmax (20, barBounds (row).getWidth());
            }
            return;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragRoute < 0)
            return;
        const float scale = e.mods.isShiftDown() ? 0.2f : 1.0f; // Shift: fine
        const float amount = dragStart + scale * 2.0f * (float) e.getDistanceFromDragStartX() / dragWidth;
        proc.setFrameRouteAmount (dragRoute, juce::jlimit (-1.0f, 1.0f, std::round (amount * 100.0f) / 100.0f));
    }

    void mouseUp (const juce::MouseEvent&) override { dragRoute = -1; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto used = usedRoutes();
        for (size_t k = 0; k < used.size(); ++k)
            if (barBounds (rowBounds ((int) k)).contains (e.getPosition()))
                proc.setFrameRouteAmount (used[k], 0.5f);
    }

private:
    int nameWidth() const { return juce::jmin (theme::scaled (60), getWidth() * 2 / 5); }

    std::vector<int> usedRoutes() const
    {
        std::vector<int> out;
        for (int i = 0; i < kNumFrameRoutes; ++i)
            if (proc.frameRouteTarget (i) != FrameTarget::None)
                out.push_back (i);
        return out;
    }

    juce::Rectangle<int> rowBounds (int k) const
    {
        const int rowH = theme::scaled (16);
        return { 0, theme::scaled (21) + k * rowH, getWidth(), rowH - 1 };
    }
    juce::Rectangle<int> crossBounds (juce::Rectangle<int> row) const { return row.withLeft (row.getRight() - theme::scaled (12)); }
    juce::Rectangle<int> barBounds (juce::Rectangle<int> row) const
    {
        return row.withTrimmedLeft (nameWidth() + 2).withTrimmedRight (theme::scaled (14)).reduced (0, 1);
    }

    void showMenu (int route)
    {
        static const float amounts[] = { 0.25f, 0.5f, 1.0f, -0.25f, -0.5f, -1.0f };
        static const char* labels[] = { "+25%", "+50%", "+100%", "-25%", "-50%", "-100%" };
        const float current = proc.frameRouteAmount (route);

        juce::PopupMenu m;
        for (int i = 0; i < 6; ++i)
            m.addItem (i + 1, labels[i], true, std::abs (current - amounts[i]) < 0.001f);
        m.addSeparator();
        m.addItem (100, "Remove");

        juce::Component::SafePointer<FrameRoutesView> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, route] (int r)
        {
            if (safe == nullptr || r == 0)
                return;
            if (r == 100)
                safe->proc.clearFrameRoute (route);
            else
                safe->proc.setFrameRouteAmount (route, amounts[r - 1]);
        });
    }

    FD2Processor& proc;
    std::unique_ptr<ModChip> chip;
    juce::String signature;
    int dragRoute = -1;
    float dragStart = 0.0f, dragWidth = 100.0f;
};

//==============================================================================
namespace
{
    // The rotary knob itself stays fixed size when UI scale increases; only its labels and group chrome scale.
    constexpr int kKnobDialHeight = 56;
} // namespace

int SynthPanel::preferredHeight()
{
    const int headerH = theme::scaled (18);
    const int knobColH = theme::scaled (14) + kKnobDialHeight + theme::scaled (14);
    const int extraColH = theme::scaled (20) + 4 + theme::scaled (24) + 4 + theme::scaled (24);
    return 12 + 8 + headerH + juce::jmax (knobColH, extraColH);
}

SynthPanel::SynthPanel (FD2Processor& p) : proc (p)
{
    auto group = [this] (int tab, const juce::String& title, std::vector<Knob*> ks,
                         std::vector<juce::Component*> extras = {}, int extraWidth = 0, int knobW = 58)
    {
        Group g;
        g.tab = tab;
        g.title = title;
        g.knobs = std::move (ks);
        g.extras = std::move (extras);
        g.knobWidth = knobW;
        g.extraWidth = extraWidth;
        g.width = (int) g.knobs.size() * knobW + extraWidth + 16;
        groups.push_back (std::move (g));
    };

    // ---- Tab 0: Synth (Amp env, Mod env, LFO, Frame mod, Output) -----------------
    group (0, "Amp envelope", {
        makeKnob (ids::ampA, "Attack", "Amp attack"),
        makeKnob (ids::ampD, "Decay", "Amp decay"),
        makeKnob (ids::ampS, "Sustain", "Amp sustain"),
        makeKnob (ids::ampR, "Release", "Amp release"),
    });

    auto envChip = std::make_unique<ModChip> ("mod|env", "ENV", theme::accentBlue);
    envChip->setTooltip ("Drag to frame slider");
    group (0, "Mod envelope", {
        makeKnob (ids::modA, "Attack", "Mod attack"),
        makeKnob (ids::modD, "Decay", "Mod decay"),
        makeKnob (ids::modS, "Sustain", "Mod sustain"),
        makeKnob (ids::modR, "Release", "Mod release"),
    }, { envChip.get() }, 44);
    chips.push_back (std::move (envChip));

    auto lfoChip = std::make_unique<ModChip> ("mod|lfo", "LFO", theme::accentBlue);
    lfoChip->setTooltip ("Drag to frame slider");
    auto* lfoShape = makeCombo (ids::lfoShape, { "Sine", "Triangle", "Saw Up", "Square", "Saw Down", "S&H" }, "LFO waveform");
    auto* lfoRetrig = makeToggle (ids::lfoRetrig, "Retrig", "Retrigger LFO on note");
    group (0, "LFO", { makeKnob (ids::lfoRate, "Rate", "LFO rate (Hz)") }, { lfoChip.get(), lfoShape, lfoRetrig }, 96);
    chips.push_back (std::move (lfoChip));

    auto velChip = std::make_unique<ModChip> ("mod|vel", "VEL", theme::accentBlue);
    velChip->setTooltip ("Velocity: drag to frame slider");
    auto noteChip = std::make_unique<ModChip> ("mod|note", "NOTE", theme::accentBlue);
    noteChip->setTooltip ("Note: drag to frame slider");
    auto wheelChip = std::make_unique<ModChip> ("mod|wheel", "WHEEL", theme::accentBlue);
    wheelChip->setTooltip ("Mod wheel: drag to frame slider or parameter");
    group (0, "Frame mod", {
        makeKnob (ids::envToFrame, "Env", "Mod env to frame (bipolar)"),
        makeKnob (ids::lfoToFrame, "LFO", "LFO to frame"),
        makeKnob (ids::velToFrame, "Vel", "Velocity to frame"),
        makeKnob (ids::noteToFrame, "Note", "Note to frame (centred on middle C)"),
        makeKnob (ids::wheelToFrame, "Wheel", "Mod wheel to frame"),
    }, { velChip.get(), noteChip.get(), wheelChip.get() }, 54);
    chips.push_back (std::move (velChip));
    chips.push_back (std::move (noteChip));
    chips.push_back (std::move (wheelChip));

    group (0, "Output", {
        makeKnob (ids::gain, "Gain", "Output gain (dB)"),
        makeKnob (ids::stereoWidth, "Width", "Master stereo width (0% mono, 100% normal, 200% wide)"),
    });

    // ---- Tab 1: Voice & Filter (Unison, Voice/Tuning, Sub Osc, Filter) -----------
    auto* uniMode = makeCombo (ids::uniMode, { "Linear", "Super", "Octave", "Fifth" }, "Unison detune spread mode");
    group (1, "Unison", {
        makeKnob (ids::uniVoices, "Voices", "Unison voices (1-8)"),
        makeKnob (ids::uniDetune, "Detune", "Unison detune (cents)"),
        makeKnob (ids::uniSpread, "Spread", "Stereo spread"),
        makeKnob (ids::uniBlend, "Blend", "Side voice level relative to center"),
        makeKnob (ids::uniPhase, "Phase", "Initial phase randomization (0% punchy, 100% smooth)"),
    }, { uniMode }, 76, 52);

    auto* voiceMode = makeCombo (ids::voiceMode, { "Poly", "Mono Leg", "Mono Ret" },
                                 "Poly: polyphonic. Mono Leg: legato, last-note priority. Mono Ret: retrigger envelopes.");
    group (1, "Voice", {
        makeKnob (ids::maxVoices, "Poly", "Maximum simultaneous voices (1-16)"),
        makeKnob (ids::glide, "Glide", "Portamento glide time (works in mono and poly)"),
        makeKnob (ids::octave, "Oct", "Octave transpose (-3 to +3)"),
        makeKnob (ids::fineTune, "Fine", "Fine tune (-100 to +100 cents)"),
        makeKnob (ids::bendRange, "Bend", "Pitch bend range (semitones)"),
        makeKnob (ids::velToAmp, "Vel>Amp", "Velocity sensitivity to amplitude"),
    }, { voiceMode }, 84, 48);

    auto* subOct = makeCombo (ids::subOctave, { "-2 Oct", "-1 Oct", "0 Oct" }, "Sub oscillator octave");
    auto* subShape = makeCombo (ids::subShape, { "Sine", "Triangle", "Saw", "Square" }, "Sub oscillator waveform");
    group (1, "Sub", {
        makeKnob (ids::subLevel, "Level", "Sub oscillator level"),
    }, { subOct, subShape }, 74, 52);

    auto* fltType = makeCombo (ids::fltType, { "Off", "LP 12", "LP 24", "HP 12", "BP 12", "Notch" }, "Per-voice filter type");
    auto filterFrameChip = std::make_unique<ModChip> ("fxmod|frame", "FRAME", theme::accentBlue);
    filterFrameChip->setTooltip ("Drag to Cutoff or Reso (each note's own frame)");
    group (1, "Filter", {
        makeKnob (ids::fltCutoff, "Cutoff", "Filter cutoff frequency"),
        makeKnob (ids::fltReso, "Reso", "Filter resonance"),
        makeKnob (ids::fltDrive, "Drive", "Pre-filter saturation drive"),
        makeKnob (ids::fltEnv, "Env", "Mod envelope to filter cutoff"),
        makeKnob (ids::fltLfo, "LFO", "LFO to filter cutoff"),
        makeKnob (ids::fltKey, "Key", "Keyboard tracking to filter cutoff"),
    }, { fltType, filterFrameChip.get() }, 74, 50);
    chips.push_back (std::move (filterFrameChip));

    // ---- Tab 2: FX (Frame routes, Distortion, Chorus, Phaser, Delay, Reverb) -----
    routesView = std::make_unique<FrameRoutesView> (proc);
    addAndMakeVisible (*routesView);
    group (2, juce::String::fromUTF8 ("Frame \xe2\x86\x92"), {}, { routesView.get() }, 176);

    auto* distMode = makeCombo (ids::distMode, { "Off", "Soft", "Hard", "Tube", "Fold", "Crush", "Rectify" }, "Distortion algorithm");
    group (2, "Distortion", {
        makeKnob (ids::distDrive, "Drive", "Distortion drive / intensity"),
        makeKnob (ids::distTone, "Tone", "Post-distortion lowpass tone"),
        makeKnob (ids::distMix, "Mix", "Distortion dry/wet mix"),
    }, { distMode }, 78, 52);

    group (2, "Chorus", {
        makeKnob (ids::chorusMix, "Mix", "Chorus wet mix"),
        makeKnob (ids::chorusRate, "Rate", "Chorus LFO rate (Hz)"),
        makeKnob (ids::chorusDepth, "Depth", "Chorus modulation depth"),
        makeKnob (ids::chorusFeedback, "Feedbk", "Chorus feedback"),
        makeKnob (ids::chorusDelay, "Delay", "Chorus base delay (ms)"),
    }, {}, 0, 52);

    group (2, "Phaser", {
        makeKnob (ids::phaserMix, "Mix", "Phaser wet mix"),
        makeKnob (ids::phaserRate, "Rate", "Phaser LFO rate (Hz)"),
        makeKnob (ids::phaserDepth, "Depth", "Phaser sweep depth"),
        makeKnob (ids::phaserFeedback, "Feedbk", "Phaser resonance feedback (bipolar)"),
        makeKnob (ids::phaserFreq, "Freq", "Phaser center frequency"),
    }, {}, 0, 52);

    auto* delayPingPong = makeToggle (ids::delayPingPong, "Ping-Pong", "Bounce delay echoes between left and right");
    group (2, "Delay", {
        makeKnob (ids::delayMix, "Mix", "Delay wet mix"),
        makeKnob (ids::delayTime, "Time", "Delay time (ms)"),
        makeKnob (ids::delayFeedback, "Feedbk", "Delay feedback"),
        makeKnob (ids::delayTone, "Tone", "Delay feedback damping tone"),
    }, { delayPingPong }, 70, 52);

    group (2, "Reverb", {
        makeKnob (ids::reverbMix, "Mix", "Reverb wet mix"),
        makeKnob (ids::reverbSize, "Size", "Reverb room size"),
        makeKnob (ids::reverbDamp, "Damp", "Reverb high-frequency damping"),
        makeKnob (ids::reverbWidth, "Width", "Reverb stereo width"),
    }, {}, 0, 52);

    for (auto& c : chips)
        addAndMakeVisible (*c);

    setTab (0);
    startTimerHz (30);
}

SynthPanel::~SynthPanel()
{
    stopTimer();
}

void SynthPanel::lookAndFeelChanged()
{
    const auto f = theme::font (11.0f);
    const int valH = theme::scaled (14);
    for (auto& k : knobs)
    {
        k->label.setFont (f);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, theme::scaled (54), valH);
    }
    repaint();
}

SynthPanel::Knob* SynthPanel::makeKnob (const char* paramId, const juce::String& text, const juce::String& tooltip)
{
    auto k = std::make_unique<Knob>();
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, theme::scaled (54), theme::scaled (14));
    k->slider.setTooltip (tooltip);
    k->slider.setColour (juce::Slider::textBoxTextColourId, theme::textDim);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.parameters(), paramId, k->slider);
    k->paramId = paramId;
    k->frameTarget = frameTargetForParam (paramId);
    if (k->frameTarget != FrameTarget::None)
    {
        auto* raw = k.get();
        k->slider.onPopupMenu = [this, raw] { showFrameMenu (*raw); };
    }

    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (theme::font (11.0f));
    k->label.setColour (juce::Label::textColourId, theme::textDim);

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);

    knobs.push_back (std::move (k));
    return knobs.back().get();
}

juce::ComboBox* SynthPanel::makeCombo (const char* paramId, const juce::StringArray& items, const juce::String& tooltip)
{
    auto box = std::make_unique<juce::ComboBox>();
    box->addItemList (items, 1);
    box->setTooltip (tooltip);
    addAndMakeVisible (*box);
    comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.parameters(), paramId, *box));
    combos.push_back (std::move (box));
    return combos.back().get();
}

juce::ToggleButton* SynthPanel::makeToggle (const char* paramId, const juce::String& text, const juce::String& tooltip)
{
    auto btn = std::make_unique<juce::ToggleButton> (text);
    btn->setTooltip (tooltip);
    addAndMakeVisible (*btn);
    toggleAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.parameters(), paramId, *btn));
    toggles.push_back (std::move (btn));
    return toggles.back().get();
}

bool SynthPanel::isTabActive (int index) const noexcept
{
    auto val = [this] (const char* id)
    {
        if (auto* p = proc.parameters().getRawParameterValue (id))
            return p->load();
        return 0.0f;
    };

    if (index == 1)
    {
        return val (ids::fltType) > 0.5f
            || val (ids::subLevel) > 0.001f
            || val (ids::uniVoices) > 1.5f
            || val (ids::voiceMode) > 0.5f
            || val (ids::glide) > 0.001f
            || std::abs (val (ids::octave)) > 0.5f;
    }

    if (index == 2)
    {
        return (val (ids::distMode) > 0.5f && val (ids::distMix) > 0.001f)
            || val (ids::chorusMix) > 0.001f
            || val (ids::phaserMix) > 0.001f
            || val (ids::delayMix) > 0.001f
            || val (ids::reverbMix) > 0.001f;
    }

    return false;
}

void SynthPanel::timerCallback()
{
    updateFrameRoutes();

    if (++ticks % 8 != 0)
        return;

    bool changed = false;
    for (int i = 0; i < 3; ++i)
    {
        const bool dot = isTabActive (i);
        if (dot != lastTabDot[(size_t) i])
        {
            lastTabDot[(size_t) i] = dot;
            changed = true;
        }
    }
    if (changed)
        repaint (0, 0, 76, getHeight());
}

void SynthPanel::setTab (int index)
{
    currentTab = juce::jlimit (0, 2, index);
    dropKnob = nullptr;

    for (auto& grp : groups)
    {
        const bool vis = (grp.tab == currentTab);
        for (auto* k : grp.knobs)
        {
            k->slider.setVisible (vis);
            k->label.setVisible (vis);
        }
        for (auto* c : grp.extras)
            c->setVisible (vis);
    }

    resized();
    repaint();
}

void SynthPanel::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
    {
        if (tabRects[(size_t) i].contains (e.getPosition()))
        {
            if (currentTab != i)
                setTab (i);
            return;
        }
    }
}

void SynthPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    g.setColour (theme::outline);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    static const char* const kTabNames[3] = { "Synth", "Voice", "FX" };
    for (int i = 0; i < 3; ++i)
    {
        const auto r = tabRects[(size_t) i];
        const bool selected = (i == currentTab);

        g.setColour (selected ? theme::panelRaised : theme::background.withAlpha (0.55f));
        theme::fillBox (g, r.toFloat(), 5.0f);

        if (selected)
        {
            g.setColour (theme::accent);
            theme::fillBox (g, (float) r.getX(), (float) r.getY() + 4.0f, 3.0f, (float) r.getHeight() - 8.0f, 1.5f);
        }
        else
        {
            g.setColour (theme::outline.withAlpha (0.6f));
            theme::strokeBox (g, r.toFloat().reduced (0.5f), 5.0f, 1.0f);
        }

        g.setColour (selected ? theme::text : theme::textDim);
        g.setFont (theme::font (11.5f, selected));
        g.drawText (kTabNames[i], r.withTrimmedLeft (4), juce::Justification::centred);

        if (isTabActive (i))
        {
            g.setColour (theme::accent);
            g.fillEllipse ((float) r.getRight() - 9.0f, (float) r.getY() + 5.0f, 5.0f, 5.0f);
        }
    }

    for (auto& grp : groups)
    {
        if (grp.tab != currentTab)
            continue;
        theme::drawGroup (g, grp.bounds.toFloat(), 6.0f);
        theme::drawSectionTitle (g, grp.bounds.reduced (8, 4).removeFromTop (theme::scaled (16)), grp.title);
    }
}

void SynthPanel::resized()
{
    auto area = getLocalBounds().reduced (6, 6);

    // Left vertical tab strip
    auto tabCol = area.removeFromLeft (juce::jmin (area.getWidth() / 8, theme::scaled (60)));
    area.removeFromLeft (6);

    const int tabGap = 4;
    const int tabH = (tabCol.getHeight() - tabGap * 2) / 3;
    for (int i = 0; i < 3; ++i)
    {
        tabRects[(size_t) i] = tabCol.removeFromTop (i == 2 ? tabCol.getHeight() : tabH);
        tabCol.removeFromTop (tabGap);
    }

    int total = 0;
    int visibleCount = 0;
    for (auto& grp : groups)
    {
        if (grp.tab == currentTab)
        {
            const int extrasW = grp.extraWidth > 0 ? theme::scaled (grp.extraWidth) : 0;
            grp.width = (int) grp.knobs.size() * grp.knobWidth + extrasW + 16;
            total += grp.width;
            ++visibleCount;
        }
    }
    if (visibleCount > 1)
        total += (visibleCount - 1) * 6;

    const float scale = total > area.getWidth() ? (float) area.getWidth() / (float) total : 1.0f;
    const int headerH = theme::scaled (18);
    const int labelH = theme::scaled (14);
    const int valH = theme::scaled (14);
    const int chipH = theme::scaled (20);
    const int ctrlH = theme::scaled (24);

    for (auto& grp : groups)
    {
        if (grp.tab != currentTab)
            continue;

        const int w = (int) ((float) grp.width * scale);
        grp.bounds = area.removeFromLeft (w);
        area.removeFromLeft (6);

        auto inner = grp.bounds.reduced (6, 4);
        inner.removeFromTop (headerH);

        const int knobW = juce::jmax (38, (int) ((float) grp.knobWidth * scale));
        for (auto* k : grp.knobs)
        {
            auto cell = inner.removeFromLeft (knobW);
            k->label.setBounds (cell.removeFromTop (labelH));
            // Keep the rotary knob height fixed even when the group grows taller for scaled labels/extras.
            const int sliderH = juce::jmin (cell.getHeight(), kKnobDialHeight + valH);
            k->slider.setBounds (cell.removeFromTop (sliderH));
        }

        // Extras (chips, dropdowns, toggles) stack in a column on the right of the group.
        auto column = inner.reduced (2, 0);
        for (auto* c : grp.extras)
        {
            if (c == routesView.get())
            {
                c->setBounds (column);
                continue;
            }
            int h = dynamic_cast<ModChip*> (c) != nullptr ? chipH : ctrlH;
            // A toggle whose label won't fit beside its tick gets the rest of the column, tick over label.
            if (auto* toggle = dynamic_cast<juce::ToggleButton*> (c);
                toggle != nullptr
                && juce::GlyphArrangement::getStringWidth (theme::font (13.0f), toggle->getButtonText()) + (float) theme::scaled (28)
                       > (float) column.getWidth())
                h = column.getHeight();
            c->setBounds (column.removeFromTop (juce::jmin (h, column.getHeight())));
            column.removeFromTop (4);
        }
    }
}

//==============================================================================
SynthPanel::Knob* SynthPanel::routableKnobAt (juce::Point<int> position) const
{
    for (auto& k : knobs)
        if (k->frameTarget != FrameTarget::None && k->slider.isVisible() && k->area().contains (position))
            return k.get();
    return nullptr;
}

bool SynthPanel::isInterestedInDragSource (const SourceDetails& d)
{
    return d.description.toString() == "fxmod|frame";
}

void SynthPanel::itemDragMove (const SourceDetails& d)
{
    auto* k = routableKnobAt (d.localPosition);
    if (k != dropKnob)
    {
        dropKnob = k;
        repaint();
    }
}

void SynthPanel::itemDragExit (const SourceDetails&)
{
    dropKnob = nullptr;
    repaint();
}

void SynthPanel::itemDropped (const SourceDetails& d)
{
    dropKnob = nullptr;
    repaint();

    if (auto* k = routableKnobAt (d.localPosition))
    {
        const int route = proc.frameRouteFor (k->paramId);
        const float amount = route >= 0 ? proc.frameRouteAmount (route) : 0.0f;
        proc.routeFrameTo (k->paramId, amount != 0.0f ? amount : 0.5f);
    }
    else
    {
        proc.setStatus ("Drop FRAME on an FX or filter knob");
    }
}

void SynthPanel::paintOverChildren (juce::Graphics& g)
{
    if (dropKnob != nullptr)
    {
        g.setColour (theme::accentBlue.withAlpha (0.2f));
        theme::fillBox (g, dropKnob->area().toFloat().expanded (2.0f), 5.0f);
        g.setColour (theme::accentBlue);
        theme::strokeBox (g, dropKnob->area().toFloat().expanded (2.0f), 5.0f, 1.0f);
    }
}

void SynthPanel::showFrameMenu (Knob& k)
{
    static const float amounts[] = { 0.25f, 0.5f, 1.0f, -0.25f, -0.5f, -1.0f };
    static const char* labels[] = { "+25%", "+50%", "+100%", "-25%", "-50%", "-100%" };

    const int route = proc.frameRouteFor (k.paramId);
    const float current = route >= 0 ? proc.frameRouteAmount (route) : 0.0f;

    juce::PopupMenu m;
    m.addSectionHeader ("Frame > " + frameTargetName (k.frameTarget));
    for (int i = 0; i < 6; ++i)
        m.addItem (i + 1, labels[i], true, route >= 0 && std::abs (current - amounts[i]) < 0.001f);
    m.addSeparator();
    m.addItem (100, "Off", route >= 0);

    juce::Component::SafePointer<SynthPanel> safe (this);
    const auto id = k.paramId;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&k.slider), [safe, id] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        if (r == 100)
            safe->proc.clearFrameRoute (safe->proc.frameRouteFor (id));
        else
            safe->proc.routeFrameTo (id, amounts[r - 1]);
    });
}

void SynthPanel::updateFrameRoutes()
{
    const float fxNow = proc.synth().fxFramePosition();
    const float voiceNow = proc.synth().liveFramePosition();

    for (auto& k : knobs)
    {
        if (k->frameTarget == FrameTarget::None)
            continue;

        const int route = proc.frameRouteFor (k->paramId);
        const bool routed = route >= 0;
        const float amount = routed ? proc.frameRouteAmount (route) : 0.0f;
        // The filter follows each note's own frame (the dot shows the newest note); the effects follow the lead note.
        const bool perVoice = k->frameTarget == FrameTarget::FilterCutoff || k->frameTarget == FrameTarget::FilterReso;
        const float now = routed ? (perVoice ? voiceNow : fxNow) : -1.0f;

        if (routed == k->shownRouted && amount == k->shownAmount && std::abs (now - k->shownNow) < 0.002f)
            continue;

        auto& props = k->slider.getProperties();
        if (routed)
        {
            props.set ("frameMod", (double) amount);
            props.set ("frameNow", (double) now);
        }
        else
        {
            props.remove ("frameMod");
            props.remove ("frameNow");
        }

        k->shownRouted = routed;
        k->shownAmount = amount;
        k->shownNow = now;
        if (k->slider.isVisible())
            k->slider.repaint();
    }

    if (routesView != nullptr && routesView->isVisible())
        routesView->refresh();
}

} // namespace fd2
