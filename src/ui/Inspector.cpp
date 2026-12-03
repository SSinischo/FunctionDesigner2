#include "Inspector.h"

#include "core/Layers.h"
#include "core/Library.h"
#include "core/Printer.h"
#include "ui/ImportOverlay.h"
#include "ui/Prompt.h"
#include "ui/Theme.h"

namespace fd2
{

Inspector::Inspector (FD2Processor& p) : proc (p)
{
    for (auto* b : { &openButton, &bypassButton, &unwrapButton, &paramButton, &saveButton, &reimportButton })
    {
        addChildComponent (b);
        b->setWantsKeyboardFocus (false);
    }

    openButton.setTooltip ("Expand block into its math (Ctrl+E)");
    bypassButton.setTooltip ("Bypass: pass first input through (Ctrl+B)");
    unwrapButton.setTooltip ("Remove node, keep first input");
    paramButton.setTooltip ("Make parameter");
    saveButton.setTooltip ("Save to My blocks");
    reimportButton.onClick = [this] { showReimportMenu(); };

    auto selected = [this] { return proc.document().state.selectedId; };
    openButton.onClick = [this, selected] { proc.openBox (selected()); };
    bypassButton.onClick = [this, selected] { auto id = selected(); proc.editTree (id, [id] (NodePtr& root) { return toggleBypass (root, id); }); };
    unwrapButton.onClick = [this, selected] { auto id = selected(); proc.editTree (id, [id] (NodePtr& root) { return unwrapNode (root, id); }); };
    paramButton.onClick = [this, selected] { proc.makeParameter (selected()); };
    saveButton.onClick = [this]
    {
        TextPrompt::show (*this, saveButton.getBounds(), "Save as block", { "Name" }, { "myblock" },
                          [this] (const juce::StringArray& v) { proc.saveSelectionAsBlock (v[0]); });
    };

    proc.addListener (this);
    documentChanged();
}

Inspector::~Inspector()
{
    proc.removeListener (this);
}

void Inspector::documentChanged()
{
    const auto& lib = Library::instance();
    const auto& doc = proc.document();
    auto* n = doc.selectedNode();

    juce::AttributedString s;
    s.setJustification (juce::Justification::topLeft);
    s.setLineSpacing (2.0f);

    auto add = [&s] (const juce::String& text, juce::Font f, juce::Colour c) { s.append (text, f, c); };

    if (n == nullptr)
    {
        add ("No selection", theme::font (13.0f), theme::textDim);
    }
    else
    {
        juce::String kind;
        switch (n->kind)
        {
            case NodeKind::Number:   kind = "Number"; break;
            case NodeKind::Variable: kind = lib.variable (n->name) != nullptr && lib.variable (n->name)->isConstant ? "Constant" : "Variable"; break;
            case NodeKind::Param:    kind = "Parameter"; break;
            case NodeKind::Empty:    kind = "Empty slot"; break;
            case NodeKind::Operator: kind = "Operator"; break;
            case NodeKind::Call:
                if (auto* f = lib.function (n->name))
                    kind = (f->isBlock() || f->cycleFx != CycleFx::None) ? juce::String ("Sound block: ") + categoryName (f->category)
                                                                         : juce::String ("Function: ") + categoryName (f->category);
                break;
        }

        add (toJuce (lib.displayName (*n)), theme::font (18.0f, true), theme::forNode (*n).brighter (0.2f));
        add ("   " + kind + (n->bypassed ? "  (bypassed)" : "") + "\n", theme::font (12.0f), n->bypassed ? theme::warning : theme::textDim);
        add (toJuce (lib.describe (*n)) + "\n", theme::font (13.5f), theme::text);

        // Imported audio: the file and how it was imported, before the inputs so it is seen without scrolling.
        if (n->isSample())
        {
            if (const auto& t = n->sample)
            {
                const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
                juce::String info = juce::String (t->numFrames) + (t->numFrames == 1 ? " frame" : " frames") + dot
                                  + importModeName (t->mode);
                if (t->mode == ImportMode::Fixed)
                    info << " " << t->fixedSize;
                if (t->samplesPerCycle > 0.0 && t->mode != ImportMode::Fixed && ! isFftMode (t->mode))
                    info << dot << juce::String (t->samplesPerCycle, 1) << " smp/cycle";
                add ("\n" + toJuce (t->name) + "\n", theme::font (13.0f, true), theme::text);
                add (info + "\n", theme::font (12.5f), theme::textDim);
            }
            else
            {
                add ("\nNo audio\n", theme::font (12.5f), theme::warning);
            }
        }

        if (n->kind == NodeKind::Empty)
        {
            size_t index = 0;
            if (auto* parent = doc.parentAnywhere (n->id, &index))
                if (auto* spec = lib.argSpecFor (*parent, index))
                    add ("\nDefault: " + toJuce (spec->defaultExpr) + "\n", theme::font (13.0f), theme::textDim);
        }

        const std::vector<ArgSpec>* args = nullptr;
        if (n->kind == NodeKind::Call)
            if (auto* f = lib.function (n->name))
                args = &f->args;
        if (n->kind == NodeKind::Operator)
            if (auto* o = lib.operatorFor (*n))
                args = &o->args;

        if (args != nullptr && n->kind == NodeKind::Call && ! args->empty())
        {
            add ("\nINPUTS\n", theme::font (11.0f, true), theme::textDim);
            for (size_t i = 0; i < args->size(); ++i)
            {
                const auto& a = (*args)[i];
                const bool empty = i >= n->children.size() || n->children[i]->kind == NodeKind::Empty;
                add (toJuce (a.name), theme::mono (13.0f), theme::text);
                add (empty ? "  = default " + toJuce (a.defaultExpr) : "  = " + toJuce (toText (*n->children[i])),
                     theme::mono (12.0f), empty ? theme::textFaint : theme::accentBlue);
                if (! a.description.empty())
                    add ("\n   " + toJuce (a.description), theme::font (12.0f), theme::textDim);
                add ("\n", theme::font (8.0f), theme::text);
            }
        }

        if (n->kind == NodeKind::Call)
            if (auto* f = lib.function (n->name); f != nullptr && f->isBlock())
            {
                add ("\nINSIDE THE BOX\n", theme::font (11.0f, true), theme::textDim);
                add (toJuce (f->body) + "\n", theme::mono (13.0f), theme::forCategory (f->category).brighter (0.3f));
            }

        if (n->kind == NodeKind::Variable)
            if (auto* v = lib.variable (n->name); v != nullptr && v->live && n->name != "wheel")
                add (proc.isMonoMode()
                         ? juce::String ("\nMono: follows the playing note.\n")
                         : juce::String ("\nPoly: follows the newest note, shared by all voices.\n"),
                     theme::font (12.5f), theme::warning);

        if (n->kind == NodeKind::Variable && n->name == "harmonic" && doc.state.mode != Mode::Spectral)
            add ("\n'harmonic' is 1 in waveform mode.\n", theme::font (12.5f), theme::warning);

        if (n->kind == NodeKind::Variable && n->name == "phase" && doc.state.mode == Mode::Spectral)
            add ("\nSpectral: 'phase' spans 0-1 across harmonics.\n", theme::font (12.5f), theme::warning);

        // Layers and curves
        if (n->isCurve())
        {
            const auto& range = n->curve.range;
            const double here = curveOutput (n->curve, proc.displayFramePosition());
            add ("\nCurrent frame: " + toJuce (curveValueText (range, here)) + "   (" + juce::String ((int) n->curve.points.size()) + " points, "
                     + juce::String (curveShapeName (n->curve.shape)).toLowerCase() + ")\n",
                 theme::font (12.5f), theme::textDim);
            if (! range.isDefault())
                add ("Range: " + toJuce (curveValueText (range, range.low)) + " to " + toJuce (curveValueText (range, range.high))
                         + (range.whole ? ", whole numbers" : "") + "\n",
                     theme::font (12.5f), theme::textDim);
        }

        if (n->kind == NodeKind::Variable && n->name == "dry")
        {
            // 'dry' means something only inside a layer's wave input.
            bool inWave = false;
            for (auto id = n->id;;)
            {
                size_t index = 0;
                auto* parent = doc.parentAnywhere (id, &index);
                if (parent == nullptr)
                    break;
                const auto* f = parent->kind == NodeKind::Call ? lib.function (parent->name) : nullptr;
                if (f != nullptr && f->dryInput == (int) index)
                {
                    inWave = true;
                    break;
                }
                id = parent->id;
            }
            if (! inWave)
                add ("\n'dry' is 0 outside a layer's wave input.\n",
                     theme::font (12.5f), theme::warning);
        }

        if (auto mode = blendModeOf (*n))
        {
            add ("\nBlend mode: " + juce::String (blendModeName (*mode)) + "\n", theme::font (12.5f), theme::accentBlue);
            if (*mode == BlendMode::FM && doc.state.mode == Mode::Spectral)
                add ("FM has no effect in spectral mode.\n",
                     theme::font (12.5f), theme::warning);
        }
    }

    layout.createLayout (s, (float) juce::jmax (100, textArea.getWidth()));

    if (doc.state.selectedId != shownId)
    {
        shownId = doc.state.selectedId;
        scrollY = 0.0f;
    }

    updateButtons();
    repaint();
}

void Inspector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const float maxScroll = juce::jmax (0.0f, layout.getHeight() - (float) textArea.getHeight());
    scrollY = juce::jlimit (0.0f, maxScroll, scrollY - wheel.deltaY * 80.0f);
    repaint();
}

void Inspector::updateButtons()
{
    auto* n = proc.document().selectedNode();
    const auto& lib = Library::instance();
    const bool isBlock = n != nullptr && n->kind == NodeKind::Call && lib.function (n->name) != nullptr && lib.function (n->name)->isBlock();

    openButton.setVisible (isBlock && ! n->bypassed);
    bypassButton.setVisible (n != nullptr && n->canBypass());
    bypassButton.setButtonText (n != nullptr && n->bypassed ? "Turn on" : "Bypass");
    unwrapButton.setVisible (n != nullptr && ! n->children.empty());
    paramButton.setVisible (n != nullptr && n->kind == NodeKind::Number);
    saveButton.setVisible (n != nullptr && n->kind != NodeKind::Empty);
    reimportButton.setVisible (n != nullptr && n->isSample() && n->sample != nullptr);
    reimportButton.setEnabled (n != nullptr && n->sample != nullptr && n->sample->source != nullptr);
    reimportButton.setTooltip (reimportButton.isEnabled() ? "Re-import in another mode" : "Original audio not loaded");
    resized();
}

void Inspector::showReimportMenu()
{
    auto* n = proc.document().selectedNode();
    if (n == nullptr || ! n->isSample() || n->sample == nullptr || n->sample->source == nullptr)
        return;

    const auto id = n->id;
    const auto source = n->sample->source;
    const auto current = n->sample->mode;
    const auto choices = importMenuChoices();

    juce::PopupMenu m;
    for (size_t i = 0; i < choices.size(); ++i)
        m.addItem ((int) i + 1, choices[i].first, true,
                   choices[i].second.settings.mode == current && ! choices[i].second.askFixedSize
                       && (current != ImportMode::Fixed || n->sample->fixedSize == kTableSize));

    juce::Component::SafePointer<Inspector> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&reimportButton), [safe, id, source, choices] (int r)
    {
        if (safe == nullptr || r <= 0)
            return;

        const auto& choice = choices[(size_t) r - 1].second;
        if (! choice.askFixedSize)
        {
            if (const auto e = safe->proc.reimportSample (id, choice.settings); e.isNotEmpty())
                safe->proc.setStatus (e);
            return;
        }

        TextPrompt::show (*safe, safe->reimportButton.getBounds(), "Fixed cycle length", { "Samples or note (1024, C2)" }, { "2048" },
                          [safe, id, source, choice] (const juce::StringArray& v)
        {
            if (safe == nullptr)
                return;
            const int size = fixedSizeFromText (v[0], source->sampleRate);
            if (size == 0)
            {
                safe->proc.setStatus ("Invalid cycle length");
                return;
            }
            auto settings = choice.settings;
            settings.fixedSize = size;
            if (const auto e = safe->proc.reimportSample (id, settings); e.isNotEmpty())
                safe->proc.setStatus (e);
        });
    });
}

void Inspector::lookAndFeelChanged()
{
    documentChanged();
}

void Inspector::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    g.setColour (theme::outline);
    g.drawVerticalLine (0, 0.0f, (float) getHeight());
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
    theme::drawSectionTitle (g, getLocalBounds().reduced (10, 6).removeFromTop (theme::scaled (22)), "Selected");

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (textArea);
        layout.draw (g, textArea.toFloat().withY ((float) textArea.getY() - scrollY).withHeight (layout.getHeight()));
    }

    // Hint that there is more to read (scroll with the mouse wheel).
    if (layout.getHeight() - scrollY > (float) textArea.getHeight() + 2.0f)
    {
        const auto fade = textArea.withTop (textArea.getBottom() - theme::scaled (18)).toFloat();
        g.setGradientFill (juce::ColourGradient (theme::panel.withAlpha (0.0f), fade.getX(), fade.getY(),
                                                 theme::panel, fade.getX(), fade.getBottom(), false));
        g.fillRect (fade);
        g.setColour (theme::textFaint);
        g.setFont (theme::font (11.0f));
        g.drawText ("scroll for more", fade.toNearestInt(), juce::Justification::centredRight);
    }
}

void Inspector::resized()
{
    auto area = getLocalBounds().reduced (12, 6);
    area.removeFromTop (theme::scaled (24));

    const int btnH = theme::scaled (26);
    const int gap = 4;
    std::vector<std::pair<juce::TextButton*, int>> visible;
    for (auto* b : { &openButton, &bypassButton, &unwrapButton, &paramButton, &saveButton, &reimportButton })
        if (b->isVisible())
            visible.push_back ({ b, juce::jmin (area.getWidth(), b->getBestWidthForHeight (btnH) + 4) });

    // Wrap action buttons onto multiple rows when large UI scale makes them wider than the panel.
    std::vector<std::vector<std::pair<juce::TextButton*, int>>> btnRows;
    for (auto& entry : visible)
    {
        if (btnRows.empty())
            btnRows.push_back ({ entry });
        else
        {
            int used = 0;
            for (auto& e : btnRows.back())
                used += e.second + gap;
            if (used + entry.second <= area.getWidth())
                btnRows.back().push_back (entry);
            else
                btnRows.push_back ({ entry });
        }
    }

    const int totalBtnH = btnRows.empty() ? 0 : (int) btnRows.size() * btnH + ((int) btnRows.size() - 1) * gap;
    if (totalBtnH > 0)
    {
        auto buttonsArea = area.removeFromBottom (totalBtnH);
        for (size_t r = 0; r < btnRows.size(); ++r)
        {
            auto row = buttonsArea.removeFromTop (btnH);
            buttonsArea.removeFromTop (gap);
            for (auto& [b, w] : btnRows[r])
            {
                b->setBounds (row.removeFromLeft (w));
                row.removeFromLeft (gap);
            }
        }
        area.removeFromBottom (6);
    }
    const bool widthChanged = textArea.getWidth() != area.getWidth();
    textArea = area;

    if (widthChanged)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Inspector> (this)]
        {
            if (safe != nullptr)
                safe->documentChanged();
        });
}

} // namespace fd2
