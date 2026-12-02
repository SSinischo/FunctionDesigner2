#include "MutateOverlay.h"

#include "core/Printer.h"
#include "ui/Theme.h"

namespace fd2
{

namespace
{
    constexpr double kFocusWidth = 0.16; // default width of "around here" / "except here"

    juce::Colour colourForCategory (const std::string& c)
    {
        if (c == "NEW")    return theme::accent;
        if (c == "SHAPER") return theme::forCategory (Category::Shaper);
        if (c == "PHASE")  return theme::forCategory (Category::Phase);
        if (c == "LAYER")  return theme::forCategory (Category::Combiner);
        if (c == "MOTION") return theme::forCategory (Category::Motion);
        if (c == "WINDOW") return theme::forCategory (Category::Spectral);
        if (c == "SWAP")   return theme::accentBlue;
        return theme::textDim;
    }

    /** Draws how much of the variation is heard across the wavetable (left = first frame), filled underneath. */
    void drawProfile (juce::Graphics& g, juce::Rectangle<float> r, const SweepProfile& p, juce::Colour colour, float thickness, bool fill)
    {
        juce::Path line;
        constexpr int steps = 40;
        for (int i = 0; i <= steps; ++i)
        {
            const double t = (double) i / steps;
            const float x = r.getX() + r.getWidth() * (float) t;
            const float y = r.getBottom() - r.getHeight() * (float) sweepProfileAt (p, t);
            if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }

        if (fill)
        {
            juce::Path area (line);
            area.lineTo (r.getRight(), r.getBottom());
            area.lineTo (r.getX(), r.getBottom());
            area.closeSubPath();
            g.setColour (colour.withAlpha (0.18f));
            g.fillPath (area);
        }

        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    /** The parts of a tile: header (number, kind, motion), wave, change strip, description. */
    struct TileLayout
    {
        juce::Rectangle<int> header, wave, strip, text;
    };

    TileLayout layoutTile (juce::Rectangle<int> area)
    {
        TileLayout l;
        auto inner = area.reduced (8, 6);
        l.header = inner.removeFromTop (theme::scaled (16));
        inner.removeFromTop (2);
        l.text = inner.removeFromBottom (juce::jlimit (theme::scaled (16), theme::scaled (30), inner.getHeight() / 3));
        l.strip = inner.removeFromBottom (juce::jlimit (10, 18, inner.getHeight() / 5));
        inner.removeFromBottom (4);
        l.wave = inner;
        return l;
    }

    juce::String shortProfile (const SweepProfile& p)
    {
        switch (p.shape)
        {
            case SweepShape::Ramp: return juce::String::fromUTF8 (p.reversed ? "END \xE2\x86\x92 START" : "START \xE2\x86\x92 END");
            case SweepShape::Peak: return "AROUND " + juce::String (p.center, 2);
            case SweepShape::Dip:  return "EXCEPT " + juce::String (p.center, 2);
            case SweepShape::Rise: return "FROM " + juce::String (p.center, 2);
            case SweepShape::Fall: return "UP TO " + juce::String (p.center, 2);
        }
        return "MOVES";
    }
} // namespace

//==============================================================================
/** A distribution choice, drawn as its envelope: low = your sound, high = the variation. */
class MutateOverlay::WhereButton : public juce::Button
{
public:
    WhereButton (MutateOverlay& o, Where w, const juce::String& text) : juce::Button (text), owner (o), which (w)
    {
        setButtonText (text);
        setWantsKeyboardFocus (false);
    }

    Where where() const noexcept { return which; }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (on ? theme::accent.withAlpha (0.2f) : theme::panelRaised.brighter (over ? 0.08f : 0.0f).darker (down ? 0.1f : 0.0f));
        theme::fillBox (g, r, 4.0f);
        g.setColour (on ? theme::accent : theme::outline);
        theme::strokeBox (g, r, 4.0f, 1.0f);

        auto inner = getLocalBounds().reduced (7, 6);
        auto icon = inner.removeFromLeft (28).toFloat();
        inner.removeFromLeft (6);
        const auto colour = on ? theme::accent : theme::textDim;

        g.setColour (theme::outline);
        g.drawHorizontalLine ((int) icon.getBottom(), icon.getX(), icon.getRight());

        if (which == Where::Mixed)
        {
            drawProfile (g, icon, { SweepShape::Ramp, false, 0.5, 0.25, 0.5 }, colour.withAlpha (0.8f), 1.1f, false);
            drawProfile (g, icon, { SweepShape::Peak, false, 0.35, 0.18, 0.5 }, colour.withAlpha (0.6f), 1.1f, false);
            drawProfile (g, icon, { SweepShape::Ramp, true, 0.5, 0.25, 0.75 }, colour.withAlpha (0.45f), 1.1f, false);
        }
        else if (auto p = owner.profileFor (which, anchor()))
        {
            drawProfile (g, icon, *p, colour, 1.5f, true);
            if (anchored())
            {
                const float x = icon.getX() + icon.getWidth() * (float) anchor();
                g.setColour (theme::warning.withAlpha (0.9f));
                g.drawVerticalLine ((int) x, icon.getY() - 1.0f, icon.getBottom() + 2.0f);
            }
        }

        g.setColour (on ? theme::text : theme::textDim);
        g.setFont (theme::font (12.0f, on));
        g.drawText (getButtonText(), inner, juce::Justification::centredLeft, true);
    }

private:
    bool anchored() const { return which == Where::Around || which == Where::Except || which == Where::After || which == Where::Before; }

    /** The chosen anchor while selected, otherwise the frame you are on (what clicking would use). */
    double anchor() const
    {
        if (getToggleState() && owner.distribution.has_value())
            return owner.distribution->center;
        return owner.sliderFrame();
    }

    MutateOverlay& owner;
    Where which;
};

//==============================================================================
MutateOverlay::MutateOverlay (FD2Processor& p) : proc (p)
{
    setWantsKeyboardFocus (true);

    for (auto* b : { &yoursButton, &freshButton, &shapeButton, &motionButton, &anyButton, &breedButton, &keepButton,
                     &sketchButton, &morphButton, &blendButton, &againButton, &cancelButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
    }

    // Start from
    yoursButton.setTooltip ("Vary current sound (or selection)");
    freshButton.setTooltip ("Generate new sounds");
    yoursButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    freshButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    yoursButton.onClick = [this] { setFresh (false); };
    freshButton.onClick = [this] { setFresh (true); };

    // Vary
    shapeButton.setTooltip ("Vary wave shape");
    motionButton.setTooltip ("Vary motion across frames");
    anyButton.setTooltip ("Vary shape and motion");
    shapeButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    motionButton.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
    anyButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    shapeButton.onClick = [this] { setFocus (MutateFocus::Shape); };
    motionButton.onClick = [this] { setFocus (MutateFocus::Motion); };
    anyButton.onClick = [this] { setFocus (MutateFocus::Any); };

    // Where in the wavetable
    const std::pair<Where, const char*> wheres[] = {
        { Where::Mixed, "Mixed" },
        { Where::Forward, "Start \xE2\x86\x92 End" },
        { Where::Reverse, "End \xE2\x86\x92 Start" },
        { Where::Around, "Around here" },
        { Where::Except, "Except here" },
        { Where::After, "From here on" },
        { Where::Before, "Up to here" },
    };

    for (auto& [w, text] : wheres)
    {
        auto b = std::make_unique<WhereButton> (*this, w, juce::String::fromUTF8 (text));
        const Where which = w;
        b->onClick = [this, which] { setWhere (which); };
        addAndMakeVisible (*b);
        whereButtons.push_back (std::move (b));
    }

    whereButtons[0]->setTooltip ("Each variation picks its own");
    whereButtons[1]->setTooltip ("Current sound to variation");
    whereButtons[2]->setTooltip ("Variation to current sound");
    whereButtons[3]->setTooltip ("Only around current frame");
    whereButtons[4]->setTooltip ("All except around current frame");
    whereButtons[5]->setTooltip ("Current sound until current frame, then variation");
    whereButtons[6]->setTooltip ("Variation until current frame, then current sound");

    // Using the chosen variation
    breedButton.setTooltip ("Mutate chosen variation (B)");
    lookAndFeelChanged();
    keepButton.setTooltip ("Replace with chosen variation (Enter)");
    sketchButton.setTooltip ("Save chosen variation as sketch");
    morphButton.setTooltip ("morph(current, variation) across frames");
    blendButton.setTooltip ("mix(current, variation, knob)");
    breedButton.onClick = [this] { breedFromChosen(); };
    keepButton.onClick = [this] { keep (FD2Processor::AuditionUse::Replace); };
    sketchButton.onClick = [this] { keep (FD2Processor::AuditionUse::NewSketch); };
    morphButton.onClick = [this] { keep (FD2Processor::AuditionUse::Morph); };
    blendButton.onClick = [this] { keep (FD2Processor::AuditionUse::Blend); };
    againButton.setTooltip ("New batch, same settings");
    againButton.onClick = [this] { generate(); };
    cancelButton.onClick = [this] { cancel(); };

    addAndMakeVisible (frameSlider);
    frameSlider.setTooltip ("Frame position");
    frameAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.parameters(), ids::frame, frameSlider);
    frameSlider.onValueChange = [this] { repaint(); };

    seed = (uint32_t) juce::Time::currentTimeMillis();
    setFocus (MutateFocus::Shape);
    updateButtons();
    proc.addListener (this);
}

MutateOverlay::~MutateOverlay()
{
    proc.removeListener (this);
}

void MutateOverlay::documentChanged()
{
    // If the formula was edited elsewhere, the variations are stale: close rather than risk overwriting the edit.
    if (isVisible() && documentSignature() != baseFormula)
    {
        proc.clearAudition();
        close();
    }
}

std::string MutateOverlay::documentSignature() const
{
    const auto& doc = proc.document();
    std::string s = doc.formulaText();
    for (auto& sk : doc.state.sketches)
        s += "|" + toText (*sk);

    // Drawing in a drawn node changes the sound without changing the text.
    auto addDrawings = [&s] (const Node& tree)
    {
        for (auto* n : drawnNodes (tree))
        {
            s += "|d";
            for (auto v : n->levels)
                s += std::to_string (v) + ",";
            s += "/";
            for (auto v : n->phases)
                s += std::to_string (v) + ",";
            for (auto [tick, v] : n->partialLevels)
                s += "/" + std::to_string (tick) + ":" + std::to_string (v);
            s += "/";
            for (auto [tick, v] : n->partialPhases)
                s += "/" + std::to_string (tick) + ":" + std::to_string (v);
        }
        s += "|c" + curvesToString (tree); // and so does painting a curve
    };
    addDrawings (*doc.state.root);
    for (auto& sk : doc.state.sketches)
        addDrawings (*sk);
    return s;
}

void MutateOverlay::timerCallback()
{
    // Follow playing notes (their frame position moves with modulation) so the tiles show the live frame.
    const float f = currentFrame();
    if (std::abs (f - lastFrame) > 0.004f)
    {
        lastFrame = f;
        repaint();
    }
}

float MutateOverlay::currentFrame() const
{
    const float live = proc.synth().liveFramePosition();
    return live >= 0.0f ? live : sliderFrame();
}

float MutateOverlay::sliderFrame() const
{
    return (float) frameSlider.getValue();
}

const Node* MutateOverlay::originalScope() const
{
    const auto& g = gen();
    if (g.baseTree == nullptr)
        return nullptr;
    if (g.scopeId != 0)
        if (auto* n = findNode (g.baseTree, g.scopeId))
            return n;
    return g.baseTree.get();
}

juce::String MutateOverlay::baseName() const
{
    return history.size() > 1 ? "variation " + gen().label : juce::String ("your sound");
}

//==============================================================================
void MutateOverlay::setFocus (MutateFocus f)
{
    focus = f;
    updateButtons();
    if (isVisible())
        generate();
}

void MutateOverlay::setFresh (bool f)
{
    fresh = f;
    updateButtons();
    if (isVisible())
        generate();
}

std::optional<SweepProfile> MutateOverlay::profileFor (Where w, double anchor) const
{
    // Keep the focus width or ramp curve chosen from a tile's menu when the shape stays the same.
    const double width = distribution.has_value() && (distribution->shape == SweepShape::Peak || distribution->shape == SweepShape::Dip)
                           ? distribution->width : kFocusWidth;
    const double curve = distribution.has_value() && distribution->shape == SweepShape::Ramp ? distribution->curve : 0.5;
    anchor = juce::jlimit (0.0, 1.0, std::round (anchor * 100.0) / 100.0);

    switch (w)
    {
        case Where::Mixed:   return std::nullopt;
        case Where::Forward: return SweepProfile { SweepShape::Ramp, false, 0.5, 0.25, curve };
        case Where::Reverse: return SweepProfile { SweepShape::Ramp, true, 0.5, 0.25, curve };
        case Where::Around:  return SweepProfile { SweepShape::Peak, false, anchor, width, 0.5 };
        case Where::Except:  return SweepProfile { SweepShape::Dip, false, anchor, width, 0.5 };
        case Where::After:   return SweepProfile { SweepShape::Rise, false, juce::jlimit (0.0, 0.95, anchor), 0.25, 0.5 };
        case Where::Before:  return SweepProfile { SweepShape::Fall, false, juce::jlimit (0.05, 1.0, anchor), 0.25, 0.5 };
    }
    return std::nullopt;
}

void MutateOverlay::setWhere (Where w)
{
    where = w;
    applyDistribution (profileFor (w, sliderFrame()), true);
}

void MutateOverlay::applyDistribution (std::optional<SweepProfile> profile, bool announce)
{
    distribution = profile;

    if (profile.has_value())
    {
        switch (profile->shape)
        {
            case SweepShape::Ramp: where = profile->reversed ? Where::Reverse : Where::Forward; break;
            case SweepShape::Peak: where = Where::Around; break;
            case SweepShape::Dip:  where = Where::Except; break;
            case SweepShape::Rise: where = Where::After; break;
            case SweepShape::Fall: where = Where::Before; break;
        }
    }
    else
    {
        where = Where::Mixed;
    }

    // Every tile follows the same distribution.
    auto& g = gen();
    const auto& doc = proc.document();
    const auto params = proc.effectiveParameterValues();
    const Node* orig = originalScope();
    for (size_t i = 0; i < g.sources.size() && i < g.variations.size(); ++i)
        g.variations[i] = profile.has_value()
                            ? retargetVariation (g.sources[i], *profile, orig, doc.state.mode, params, &g.basePreview)
                            : g.sources[i];

    if (g.chosen >= 0 && g.chosen < (int) g.variations.size())
        proc.setAudition (g.variations[(size_t) g.chosen].root, treeIndex);

    updateButtons();
    repaint();

    if (announce)
        proc.setStatus ("Where: " + whereExplanation());
}

juce::String MutateOverlay::whereExplanation() const
{
    const auto base = baseName();
    if (! distribution.has_value())
        return "mixed";

    const auto& p = *distribution;
    const auto at = juce::String (p.center, 2);
    if (originalScope() == nullptr || originalScope()->kind == NodeKind::Empty)
        return "nothing to fade from; applies to moving variations only";

    switch (p.shape)
    {
        case SweepShape::Ramp:
            return p.reversed ? "variation to " + base : base + " to variation";
        case SweepShape::Peak: return "only around " + at;
        case SweepShape::Dip:  return "all except around " + at;
        case SweepShape::Rise: return base + " until " + at + ", then variation";
        case SweepShape::Fall: return "variation until " + at + ", then " + base;
    }
    return {};
}

//==============================================================================
void MutateOverlay::open()
{
    history.assign (1, Generation {});
    setVisible (true);
    startTimerHz (20);
    generate();
    grabKeyboardFocus();
}

void MutateOverlay::close()
{
    stopTimer();
    setVisible (false);
    if (auto* parent = getParentComponent())
        if (parent->isShowing())
            parent->grabKeyboardFocus();
}

void MutateOverlay::generate()
{
    proc.clearAudition();
    auto& g = gen();
    const auto& doc = proc.document();

    if (history.size() == 1)
    {
        // Mutate the tree that holds the selection (the formula or a sketch); only the selected part if it isn't the top.
        const auto selected = doc.state.selectedId;
        const NodePtr* tree = doc.treeRootFor (selected);
        if (tree == nullptr)
            tree = &doc.state.root;
        treeIndex = doc.treeIndexOf ((*tree)->id);
        scoped = selected != (*tree)->id;

        g.baseTree = cloneTree (**tree, false);
        g.scopeId = scoped ? selected : 0;
        g.label = treeIndex >= 0 ? "Sketch " + juce::String (treeIndex + 1) : juce::String ("Your sound");
        baseFormula = documentSignature();
    }

    MutateOptions opt;
    opt.mode = doc.state.mode;
    opt.params = proc.effectiveParameterValues();
    opt.scopeId = g.scopeId;
    opt.focus = focus;
    opt.count = 8;
    opt.seed = seed++;
    opt.fresh = fresh;
    opt.profile = distribution;

    g.chosen = -1;
    g.sources = mutate (*g.baseTree, opt);
    g.variations = g.sources;
    g.basePreview = previewOf (*g.baseTree, opt.mode, opt.params);
    hoverTile = -1;
    hoverFrame = -1.0f;

    updateButtons();

    if (g.variations.empty())
        proc.setStatus ("No distinct variations found");
    else if (history.size() > 1)
        proc.setStatus ("Variations of " + g.label);
    else
        proc.setStatus ("Audition: click or 1-8");

    resized();
    repaint();
}

void MutateOverlay::choose (int index)
{
    auto& g = gen();
    if (index < 0 || index >= (int) g.variations.size())
        return;

    g.chosen = index;
    proc.setAudition (g.variations[(size_t) index].root, treeIndex);
    proc.setStatus ("#" + juce::String (index + 1) + ": " + toJuce (g.variations[(size_t) index].description));
    updateButtons();
    repaint();
}

void MutateOverlay::breedFromChosen()
{
    const auto& cur = gen();
    if (cur.chosen < 0 || cur.chosen >= (int) cur.variations.size())
        return;

    const auto& v = cur.variations[(size_t) cur.chosen];
    Generation next;
    next.baseTree = cloneTree (*v.root, false);
    next.scopeId = scoped ? v.scopeNodeId : 0;
    next.label = "#" + juce::String (cur.chosen + 1);

    history.push_back (std::move (next));
    generate();
}

void MutateOverlay::goBackTo (int generationIndex)
{
    if (generationIndex < 0 || generationIndex >= (int) history.size() - 1)
        return;

    history.resize ((size_t) generationIndex + 1);
    // The distribution may have changed since this generation was shown.
    applyDistribution (distribution, false);

    const auto& g = gen();
    if (g.chosen >= 0)
        proc.setAudition (g.variations[(size_t) g.chosen].root, treeIndex);
    else
        proc.clearAudition();

    proc.setStatus ("Back to variations of " + (history.size() > 1 ? g.label : juce::String ("your sound")));
    resized();
    repaint();
}

void MutateOverlay::keep (FD2Processor::AuditionUse use)
{
    if (gen().chosen < 0)
        return;

    close();
    proc.commitAudition (use);
}

void MutateOverlay::cancel()
{
    proc.clearAudition();
    proc.setStatus ("Mutate cancelled");
    close();
}

void MutateOverlay::updateButtons()
{
    const bool hasChoice = gen().chosen >= 0;
    for (auto* b : { &breedButton, &keepButton, &sketchButton, &morphButton, &blendButton })
        b->setEnabled (hasChoice);

    const auto* orig = originalScope();
    const bool empty = orig != nullptr && orig->kind == NodeKind::Empty;
    yoursButton.setEnabled (! empty);
    yoursButton.setToggleState (! fresh && ! empty, juce::dontSendNotification);
    freshButton.setToggleState (fresh || empty, juce::dontSendNotification);
    freshButton.setTooltip (empty ? "Empty slot: new sounds only" : "Generate new sounds");

    shapeButton.setToggleState (focus == MutateFocus::Shape, juce::dontSendNotification);
    motionButton.setToggleState (focus == MutateFocus::Motion, juce::dontSendNotification);
    anyButton.setToggleState (focus == MutateFocus::Any, juce::dontSendNotification);

    for (auto& b : whereButtons)
        b->setToggleState (b->where() == where, juce::dontSendNotification);

    // The trail of generations: Your sound > #3 > #5. Click one to go back to it.
    crumbs.clear();
    if (history.size() > 1)
    {
        for (size_t i = 0; i < history.size(); ++i)
        {
            auto* b = crumbs.add (new juce::TextButton (i == 0 ? juce::String ("Start") : history[i].label));
            b->setWantsKeyboardFocus (false);
            b->setToggleState (i + 1 == history.size(), juce::dontSendNotification);
            b->setTooltip (i + 1 == history.size() ? "Current" : "Go back");
            const int index = (int) i;
            // Going back rebuilds this trail, so don't delete the button while its click is running.
            b->onClick = [safe = juce::Component::SafePointer<MutateOverlay> (this), index]
            {
                juce::MessageManager::callAsync ([safe, index] { if (safe != nullptr) safe->goBackTo (index); });
            };
            addAndMakeVisible (b);
        }
    }

    resized();
}

//==============================================================================
int MutateOverlay::tileAt (juce::Point<int> p) const
{
    for (size_t i = 0; i < tiles.size(); ++i)
        if (tiles[i].contains (p))
            return (int) i;
    return -1;
}

void MutateOverlay::mouseMove (const juce::MouseEvent& e)
{
    const int i = tileAt (e.getPosition());
    float f = -1.0f;
    if (i >= 0)
    {
        const auto strip = layoutTile (tiles[(size_t) i]).strip;
        if (strip.expanded (0, 3).contains (e.getPosition()))
            f = juce::jlimit (0.0f, 1.0f, (float) (e.x - strip.getX()) / (float) juce::jmax (1, strip.getWidth()));
    }

    if (i != hoverTile || std::abs (f - hoverFrame) > 0.001f)
    {
        hoverTile = i;
        hoverFrame = f;
        repaint();
    }
}

void MutateOverlay::mouseExit (const juce::MouseEvent&)
{
    hoverTile = -1;
    hoverFrame = -1.0f;
    repaint();
}

void MutateOverlay::mouseDown (const juce::MouseEvent& e)
{
    const int i = tileAt (e.getPosition());
    if (i < 0 || i >= (int) gen().variations.size())
        return;

    // Clicking the change strip also moves the frame there, so you hear the variation at that point.
    const auto strip = layoutTile (tiles[(size_t) i]).strip;
    if (! e.mods.isPopupMenu() && strip.expanded (0, 3).contains (e.getPosition()))
        frameSlider.setValue (juce::jlimit (0.0, 1.0, (double) (e.x - strip.getX()) / juce::jmax (1, strip.getWidth())),
                              juce::sendNotificationSync);

    if (i != gen().chosen)
        choose (i);

    if (e.mods.isPopupMenu())
        showTileMenu (i);
}

void MutateOverlay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (tileAt (e.getPosition()) == gen().chosen)
        keep (FD2Processor::AuditionUse::Replace);
}

bool MutateOverlay::keyPressed (const juce::KeyPress& key)
{
    const auto c = key.getTextCharacter();
    if (! key.getModifiers().isAnyModifierKeyDown() && c >= '1' && c <= '8')
    {
        choose ((int) (c - '1'));
        return true;
    }

    if (key == juce::KeyPress::returnKey)
    {
        keep (FD2Processor::AuditionUse::Replace);
        return true;
    }

    if (! key.getModifiers().isAnyModifierKeyDown() && (c == 'b' || c == 'B'))
    {
        breedFromChosen();
        return true;
    }

    if (key == juce::KeyPress::backspaceKey && history.size() > 1)
    {
        goBackTo ((int) history.size() - 2);
        return true;
    }

    return false; // Space (drone), Escape (cancel) and undo go to the editor
}

void MutateOverlay::showTileMenu (int index)
{
    const auto& g = gen();
    if (index < 0 || index >= (int) g.variations.size())
        return;

    const auto& v = g.variations[(size_t) index];
    const SweepProfile cur = distribution.has_value() ? *distribution : (v.hasSweep ? v.sweepProfile : SweepProfile {});
    const bool has = distribution.has_value();
    const bool peaky = has && (cur.shape == SweepShape::Peak || cur.shape == SweepShape::Dip);
    const bool ramp = has && cur.shape == SweepShape::Ramp;
    auto near = [] (double a, double b) { return std::abs (a - b) < 0.02; };
    const auto here = juce::String (sliderFrame(), 2);

    juce::PopupMenu m;
    m.addSectionHeader ("Where in the wavetable");
    m.addItem (1, "Mixed", true, ! has);
    m.addItem (2, juce::String::fromUTF8 ("Start \xE2\x86\x92 End"), true, where == Where::Forward);
    m.addItem (3, juce::String::fromUTF8 ("End \xE2\x86\x92 Start"), true, where == Where::Reverse);
    m.addItem (4, "Around here (" + here + ")", true, where == Where::Around);
    m.addItem (5, "Except here (" + here + ")", true, where == Where::Except);
    m.addItem (6, "From here on (" + here + ")", true, where == Where::After);
    m.addItem (7, "Up to here (" + here + ")", true, where == Where::Before);

    juce::PopupMenu focusMenu;
    const double widths[] = { 0.08, 0.16, 0.25, 0.38 };
    const char* widthNames[] = { "Narrow", "Focused", "Medium", "Broad" };
    for (int i = 0; i < 4; ++i)
        focusMenu.addItem (20 + i, widthNames[i], true, peaky && near (cur.width, widths[i]));
    m.addSubMenu ("Width", focusMenu, true);

    juce::PopupMenu curveMenu;
    const double curves[] = { 0.2, 0.35, 0.5, 0.65, 0.8 };
    const char* curveNames[] = { "Changes early", "A little early", "Even", "A little late", "Changes late" };
    for (int i = 0; i < 5; ++i)
        curveMenu.addItem (30 + i, curveNames[i], true, ramp && near (cur.curve, curves[i]));
    m.addSubMenu ("Pace", curveMenu, true);

    m.addSeparator();
    m.addItem (50, "Keep");
    m.addItem (51, "Keep as sketch");
    m.addItem (52, "Morph to it");
    m.addItem (53, "Blend with knob");
    m.addItem (54, "Mutate this one");

    juce::Component::SafePointer<MutateOverlay> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, cur, widths, curves] (int r)
    {
        if (safe == nullptr || r == 0)
            return;

        SweepProfile next = cur;
        switch (r)
        {
            case 1: safe->setWhere (Where::Mixed); return;
            case 2: safe->setWhere (Where::Forward); return;
            case 3: safe->setWhere (Where::Reverse); return;
            case 4: safe->setWhere (Where::Around); return;
            case 5: safe->setWhere (Where::Except); return;
            case 6: safe->setWhere (Where::After); return;
            case 7: safe->setWhere (Where::Before); return;

            case 20: case 21: case 22: case 23:
                if (next.shape != SweepShape::Peak && next.shape != SweepShape::Dip)
                    next = { SweepShape::Peak, false, (double) safe->sliderFrame(), kFocusWidth, 0.5 };
                next.width = widths[r - 20];
                break;

            case 30: case 31: case 32: case 33: case 34:
                if (next.shape != SweepShape::Ramp)
                    next = { SweepShape::Ramp, false, 0.5, 0.25, 0.5 };
                next.curve = curves[r - 30];
                break;

            case 50: safe->keep (FD2Processor::AuditionUse::Replace); return;
            case 51: safe->keep (FD2Processor::AuditionUse::NewSketch); return;
            case 52: safe->keep (FD2Processor::AuditionUse::Morph); return;
            case 53: safe->keep (FD2Processor::AuditionUse::Blend); return;
            case 54: safe->breedFromChosen(); return;
            default: return;
        }

        safe->applyDistribution (next, true);
    });
}

//==============================================================================
void MutateOverlay::paintTile (juce::Graphics& g, int index, juce::Rectangle<int> area) const
{
    const auto& gn = gen();
    const auto& v = gn.variations[(size_t) index];
    const bool chosenTile = index == gn.chosen;
    const bool hovered = index == hoverTile;
    const auto r = area.toFloat();

    g.setColour (chosenTile ? theme::panelRaised.brighter (0.1f) : theme::panelRaised.brighter (hovered ? 0.04f : 0.0f));
    theme::fillBox (g, r, 6.0f);
    g.setColour (chosenTile ? theme::warning : (hovered ? theme::textFaint : theme::outline));
    theme::strokeBox (g, r.reduced (0.5f), 6.0f, chosenTile ? 2.0f : 1.0f);

    const auto l = layoutTile (area);
    const auto mainColour = chosenTile ? theme::warning : theme::accent;

    // Header: number (also its key), kind of change, and how it moves.
    {
        auto h = l.header;
        g.setFont (theme::font (12.0f, true));
        g.setColour (chosenTile ? theme::warning : theme::textDim);
        g.drawText (juce::String (index + 1), h.removeFromLeft (14), juce::Justification::centredLeft);

        const auto cat = juce::String (v.category.empty() ? "CHANGE" : v.category);
        g.setFont (theme::font (9.5f, true));
        const int w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), cat) + 10;
        auto chip = h.removeFromLeft (w).reduced (0, 1).toFloat();
        const auto cc = colourForCategory (v.category);
        g.setColour (cc.withAlpha (0.18f));
        theme::fillBox (g, chip, 3.0f);
        g.setColour (cc);
        g.drawText (cat, chip, juce::Justification::centred);

        const juce::String badge = v.hasSweep ? shortProfile (v.sweepProfile) : (v.motion > 0.03f ? juce::String ("MOVES") : juce::String ("SAME ON ALL FRAMES"));
        g.setColour (v.hasSweep || v.motion > 0.03f ? theme::accentBlue : theme::textFaint);
        g.drawText (badge, h, juce::Justification::centredRight, true);
    }

    const bool fullPreview = v.preview.size() >= (size_t) kPreviewFrames * kFingerprintSize;
    const float showFrame = (hovered && hoverFrame >= 0.0f) ? hoverFrame : currentFrame();
    const int fi = juce::jlimit (0, kPreviewFrames - 1, (int) std::round (showFrame * (kPreviewFrames - 1)));

    // Wave at the frame you're on, over what it was made from (faint).
    {
        const auto wave = l.wave.toFloat();
        g.setColour (theme::outline.withAlpha (0.6f));
        g.drawHorizontalLine ((int) wave.getCentreY(), wave.getX(), wave.getRight());

        if (gn.basePreview.size() >= (size_t) kPreviewFrames * kFingerprintSize)
            theme::drawWave (g, wave, gn.basePreview.data() + (size_t) fi * kFingerprintSize, kFingerprintSize, 1.0f,
                             theme::textFaint.withAlpha (0.55f), 1.0f);

        if (fullPreview)
            theme::drawWave (g, wave, v.preview.data() + (size_t) fi * kFingerprintSize, kFingerprintSize, 1.0f, mainColour, 1.7f);

        if (hovered && hoverFrame >= 0.0f)
        {
            g.setColour (theme::warning);
            g.setFont (theme::font (10.0f, true));
            g.drawText ("frame " + juce::String (hoverFrame, 2), l.wave.withHeight (14), juce::Justification::topRight);
        }
    }

    // Change strip: where in the wavetable this differs from what it was made from, with the frame you're on.
    {
        const auto s = l.strip.toFloat();
        g.setColour (theme::background);
        theme::fillBox (g, s, 3.0f);

        if (v.change.size() == (size_t) kPreviewFrames)
        {
            juce::Path fillPath, line;
            fillPath.startNewSubPath (s.getX(), s.getBottom());
            for (int f = 0; f < kPreviewFrames; ++f)
            {
                const float x = s.getX() + s.getWidth() * (float) f / (kPreviewFrames - 1);
                const float y = s.getBottom() - (s.getHeight() - 2.0f) * juce::jlimit (0.0f, 1.0f, v.change[(size_t) f]);
                fillPath.lineTo (x, y);
                if (f == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            fillPath.lineTo (s.getRight(), s.getBottom());
            fillPath.closeSubPath();

            const auto col = chosenTile ? theme::warning : theme::accentBlue;
            g.setColour (col.withAlpha (0.3f));
            g.fillPath (fillPath);
            g.setColour (col.withAlpha (0.9f));
            g.strokePath (line, juce::PathStrokeType (1.2f));
        }

        const float px = s.getX() + s.getWidth() * juce::jlimit (0.0f, 1.0f, showFrame);
        g.setColour (theme::text.withAlpha (0.85f));
        g.drawLine (px, s.getY() - 1.0f, px, s.getBottom() + 1.0f, 1.5f);
    }

    g.setColour (theme::textDim);
    g.setFont (theme::font (11.5f));
    g.drawFittedText (toJuce (v.description), l.text, juce::Justification::topLeft, 2, 0.9f);
}

void MutateOverlay::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    g.setColour (theme::outline);
    g.drawRect (getLocalBounds());

    g.setColour (theme::text);
    g.setFont (theme::font (15.0f, true));
    g.drawText ("Mutate", titleArea, juce::Justification::centredLeft);

    // What is being mutated, and what the tiles show.
    {
        juce::String what = treeIndex >= 0 ? "Sketch " + juce::String (treeIndex + 1) : juce::String ("Your formula");
        what += scoped ? " (selection)" : "";
        if (history.size() > 1)
            what = "Variations of " + gen().label;
        g.setColour (theme::textDim);
        g.setFont (theme::font (12.5f));
        g.drawText (what + "   |   faint: " + baseName(),
                    targetArea, juce::Justification::centredLeft, true);
    }

    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f, true));
    g.drawText ("START FROM", startLabelArea, juce::Justification::centredLeft);
    g.drawText ("VARY", varyLabelArea, juce::Justification::centredLeft);
    g.drawText ("WHERE IN THE WAVETABLE", whereLabelArea, juce::Justification::centredLeft);

    g.setFont (theme::font (12.0f));
    g.setColour (distribution.has_value() ? theme::text : theme::textDim);
    auto explanation = whereExplanation();
    explanation = explanation.substring (0, 1).toUpperCase() + explanation.substring (1);
    g.drawFittedText (explanation, whereHintArea, juce::Justification::centredLeft, 2);

    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f, true));
    g.drawText ("FRAME " + juce::String (currentFrame(), 2), frameLabelArea, juce::Justification::centredLeft);

    // The anchor of "around here", "from here on"... on the frame slider.
    if (distribution.has_value() && distribution->shape != SweepShape::Ramp)
    {
        const float x = (float) frameSlider.getX() + (float) frameSlider.getPositionOfValue (distribution->center);
        const float y = (float) frameSlider.getY() + 2.0f;
        juce::Path tri;
        tri.addTriangle (x - 5.0f, y - 4.0f, x + 5.0f, y - 4.0f, x, y + 3.0f);
        g.setColour (theme::warning);
        g.fillPath (tri);
    }

    const auto& gn = gen();
    if (gn.variations.empty())
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (14.0f));
        auto area = getLocalBounds().withTrimmedTop (130).withTrimmedBottom (50);
        g.drawFittedText ("No variations",
                          area, juce::Justification::centred, 2);
    }

    for (size_t i = 0; i < tiles.size() && i < gn.variations.size(); ++i)
        paintTile (g, (int) i, tiles[i]);
}

void MutateOverlay::resized()
{
    auto area = getLocalBounds().reduced (10);

    // Row 1: title, what is being mutated, the trail of generations, try again / cancel.
    const int row1H = theme::scaled (28);
    auto row1 = area.removeFromTop (row1H);
    titleArea = row1.removeFromLeft (theme::scaled (70));
    cancelButton.setBounds (row1.removeFromRight (theme::scaled (80)));
    row1.removeFromRight (6);
    againButton.setBounds (row1.removeFromRight (theme::scaled (90)));
    row1.removeFromRight (10);
    for (int i = crumbs.size(); --i >= 0;)
    {
        auto* b = crumbs[i];
        b->setBounds (row1.removeFromRight (juce::jmax (theme::scaled (52), b->getBestWidthForHeight (row1H - 4) + 8)).reduced (0, 2));
        row1.removeFromRight (2);
    }
    targetArea = row1.withTrimmedRight (8);
    area.removeFromTop (6);

    // Row 2: start from, vary.
    auto row2 = area.removeFromTop (theme::scaled (26));
    startLabelArea = row2.removeFromLeft (theme::scaled (80));
    int yoursW = theme::scaled (100), freshW = theme::scaled (118), varyGap = theme::scaled (24), varyLabelW = theme::scaled (40);
    int shapeW = theme::scaled (100), motionW = theme::scaled (160), anyW = theme::scaled (84);
    const int row2Need = yoursW + freshW + varyGap + varyLabelW + shapeW + motionW + anyW;
    if (row2Need > row2.getWidth() && row2Need > 0)
    {
        const float fit = (float) row2.getWidth() / (float) row2Need;
        auto sc = [fit] (int v) { return juce::jmax (1, juce::roundToInt ((float) v * fit)); };
        yoursW = sc (yoursW); freshW = sc (freshW); varyGap = sc (varyGap); varyLabelW = sc (varyLabelW);
        shapeW = sc (shapeW); motionW = sc (motionW); anyW = sc (anyW);
    }
    yoursButton.setBounds (row2.removeFromLeft (yoursW));
    freshButton.setBounds (row2.removeFromLeft (freshW));
    row2.removeFromLeft (varyGap);
    varyLabelArea = row2.removeFromLeft (varyLabelW);
    shapeButton.setBounds (row2.removeFromLeft (shapeW));
    motionButton.setBounds (row2.removeFromLeft (motionW));
    anyButton.setBounds (row2.removeFromLeft (anyW));
    area.removeFromTop (6);

    // Row 3: where in the wavetable (shared by every tile), with what the choice means.
    const int whereLabelW = theme::scaled (164);
    auto row3 = area.removeFromTop (theme::scaled (30));
    whereLabelArea = row3.removeFromLeft (whereLabelW);
    std::vector<int> whereWs;
    int whereTotal = 0;
    for (auto& b : whereButtons)
    {
        const int w = 40 + juce::GlyphArrangement::getStringWidthInt (theme::font (12.0f, true), b->getButtonText()) + 12;
        whereWs.push_back (w);
        whereTotal += w + 4;
    }
    const float whereFit = whereTotal > row3.getWidth() && whereTotal > 0 ? (float) row3.getWidth() / (float) whereTotal : 1.0f;
    for (size_t i = 0; i < whereButtons.size(); ++i)
    {
        whereButtons[i]->setBounds (row3.removeFromLeft (juce::jmax (1, juce::roundToInt ((float) whereWs[i] * whereFit))));
        row3.removeFromLeft (4);
    }
    whereHintArea = row3.withTrimmedLeft (8);

    // Footer: frame slider on the left, what to do with the chosen variation on the right.
    auto footer = area.removeFromBottom (theme::scaled (28));
    int blendW = theme::scaled (124), morphW = theme::scaled (104), sketchW = theme::scaled (120);
    int keepW = theme::scaled (70), breedW = theme::scaled (124), frameLblW = theme::scaled (84);
    const int footerFixed = blendW + morphW + sketchW + keepW + breedW + frameLblW + 6 * 4 + 16 + 100;
    if (footerFixed > footer.getWidth() && footerFixed > 0)
    {
        const float fit = (float) (footer.getWidth() - 100) / (float) juce::jmax (1, footerFixed - 100);
        auto sc = [fit] (int v) { return juce::jmax (1, juce::roundToInt ((float) v * fit)); };
        blendW = sc (blendW); morphW = sc (morphW); sketchW = sc (sketchW);
        keepW = sc (keepW); breedW = sc (breedW); frameLblW = sc (frameLblW);
    }
    blendButton.setBounds (footer.removeFromRight (blendW));
    footer.removeFromRight (6);
    morphButton.setBounds (footer.removeFromRight (morphW));
    footer.removeFromRight (6);
    sketchButton.setBounds (footer.removeFromRight (sketchW));
    footer.removeFromRight (6);
    keepButton.setBounds (footer.removeFromRight (keepW));
    footer.removeFromRight (6);
    breedButton.setBounds (footer.removeFromRight (breedW));
    footer.removeFromRight (16);
    frameLabelArea = footer.removeFromLeft (frameLblW);
    frameSlider.setBounds (footer);
    area.removeFromBottom (4);
    area.removeFromTop (8);

    // If the explanation doesn't fit beside the buttons, it goes on its own line.
    if (whereHintArea.getWidth() < theme::scaled (260))
    {
        whereHintArea = area.removeFromTop (theme::scaled (18)).withTrimmedLeft (whereLabelW);
        area.removeFromTop (2);
    }

    tiles.clear();
    const int cols = 4, rowsCount = 2;
    const int w = area.getWidth() / cols, h = area.getHeight() / rowsCount;
    for (size_t i = 0; i < gen().variations.size(); ++i)
    {
        const int c = (int) i % cols, r = (int) i / cols;
        tiles.push_back (juce::Rectangle<int> (area.getX() + c * w, area.getY() + r * h, w, h).reduced (4));
    }
}

void MutateOverlay::lookAndFeelChanged()
{
    keepButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.3f));
}

} // namespace fd2
