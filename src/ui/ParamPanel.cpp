#include "ParamPanel.h"

#include "core/Printer.h"
#include "ui/Prompt.h"
#include "ui/Theme.h"

namespace fd2
{

class ParamPanel::Knob : public juce::Component,
                         public juce::DragAndDropTarget
{
public:
    Knob (FD2Processor& p, int slotIndex) : proc (p), slot (slotIndex)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setColour (juce::Slider::rotarySliderFillColourId, theme::paramColour);
        slider.setPopupMenuEnabled (false);
        addAndMakeVisible (slider);

        if (auto* param = proc.slotParameter (slot))
            attachment = std::make_unique<juce::SliderParameterAttachment> (*param, slider);

        slider.onValueChange = [this] { repaint(); };
        slider.addMouseListener (this, false);
        refresh();
    }

    void refresh()
    {
        const auto& s = proc.document().state.slots[(size_t) slot];
        name = toJuce (s.name);
        slider.setTooltip (name + ": " + toJuce (formatNumber (s.minValue)) + " to " + toJuce (formatNumber (s.maxValue))
                           + "  (Param " + juce::String (slot + 1) + ")"
                           + (s.wheelDepth != 0.0 ? "  [wheel]" : "")
                           + (proc.document().paramUsedInTree (s.name) ? "" : "  [unused]"));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& s = proc.document().state.slots[(size_t) slot];
        auto area = getLocalBounds();

        if (dropHighlight)
        {
            g.setColour (theme::accent.withAlpha (0.2f));
            theme::fillBox (g, area.toFloat(), 5.0f);
        }

        const int nameH = theme::scaled (16), valH = theme::scaled (14);
        const bool used = proc.document().paramUsedInTree (s.name);
        g.setColour (used ? theme::text : theme::textFaint);
        g.setFont (theme::mono (12.5f));
        g.drawText (name, area.removeFromTop (nameH), juce::Justification::centred, true);

        const double value = proc.parameterValue (slot);
        g.setColour (theme::textDim);
        g.setFont (theme::mono (11.0f));
        g.drawText (toJuce (formatNumber (std::round (value * 1000.0) / 1000.0)), getLocalBounds().removeFromBottom (valH),
                    juce::Justification::centred, true);

        if (s.wheelDepth != 0.0)
        {
            g.setColour (theme::accentBlue);
            g.fillEllipse ((float) getWidth() - 9.0f, (float) nameH + 2.0f, 5.0f, 5.0f);
        }

    }

    void resized() override
    {
        slider.setBounds (getLocalBounds().withTrimmedTop (theme::scaled (16)).withTrimmedBottom (theme::scaled (14)).reduced (4, 0));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            showMenu();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.eventComponent == this && e.y < theme::scaled (16))
            rename();
    }

    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        return d.description.toString().startsWith ("mod|");
    }

    void itemDragEnter (const SourceDetails&) override { dropHighlight = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHighlight = false; repaint(); }

    void itemDropped (const SourceDetails& d) override
    {
        dropHighlight = false;
        repaint();

        if (d.description.toString() == "mod|wheel")
            proc.setParameterWheelDepth (slot, 0.5);
        else
            proc.setStatus ("Parameters accept the mod wheel only");
    }

private:
    void rename()
    {
        TextPrompt::show (*this, getLocalBounds(), "Rename parameter", { "Name" }, { name },
                          [this] (const juce::StringArray& v) { proc.renameParameter (slot, v[0]); });
    }

    void showMenu()
    {
        const auto& s = proc.document().state.slots[(size_t) slot];

        juce::PopupMenu wheel;
        for (int i = 0; i < 6; ++i)
        {
            static const double depths[] = { 0.0, 0.25, 0.5, 1.0, -0.5, -1.0 };
            static const char* labels[] = { "Off", "+25%", "+50%", "+100%", "-50%", "-100%" };
            wheel.addItem (100 + i, labels[i], true, s.wheelDepth == depths[i]);
        }

        juce::PopupMenu m;
        m.addItem (1, "Rename...");
        m.addItem (2, "Set range...");
        m.addSubMenu ("Mod wheel", wheel);
        m.addItem (3, "Insert at selection");
        m.addItem (4, "Sweep in 3D view");
        m.addSeparator();
        m.addItem (5, "Remove");

        juce::Component::SafePointer<Knob> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int r)
        {
            if (safe == nullptr || r == 0)
                return;

            auto& self = *safe;
            const auto& slotInfo = self.proc.document().state.slots[(size_t) self.slot];

            if (r >= 100)
            {
                static const double depths[] = { 0.0, 0.25, 0.5, 1.0, -0.5, -1.0 };
                self.proc.setParameterWheelDepth (self.slot, depths[r - 100]);
                return;
            }

            switch (r)
            {
                case 1: self.rename(); break;
                case 2:
                    TextPrompt::show (self, self.getLocalBounds(), "Range of " + self.name, { "Minimum", "Maximum" },
                                      { toJuce (formatNumber (slotInfo.minValue)), toJuce (formatNumber (slotInfo.maxValue)) },
                                      [&p = self.proc, slot = self.slot] (const juce::StringArray& v)
                                      { p.setParameterRange (slot, v[0].getDoubleValue(), v[1].getDoubleValue()); });
                    break;
                case 3: self.proc.applyItem (0, InsertItem::param (slotInfo.name), false); break;
                case 4: self.proc.set3DAxis (slotInfo.name); self.proc.setStatus ("3D axis: " + toJuce (slotInfo.name)); break;
                case 5: self.proc.removeParameter (self.slot); break;
                default: break;
            }
        });
    }

    FD2Processor& proc;
    int slot;
    juce::String name;
    juce::Slider slider;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    bool dropHighlight = false;
};

//==============================================================================
ParamPanel::ParamPanel (FD2Processor& p) : proc (p)
{
    addAndMakeVisible (addButton);
    addButton.setWantsKeyboardFocus (false);
    addButton.setTooltip ("New parameter");
    addButton.onClick = [this] { proc.createParameter ("p"); };

    proc.addListener (this);
    documentChanged();
}

ParamPanel::~ParamPanel()
{
    proc.removeListener (this);
}

void ParamPanel::documentChanged()
{
    std::vector<int> slots;
    for (int i = 0; i < kNumParamSlots; ++i)
        if (proc.document().state.slots[(size_t) i].inUse())
            slots.push_back (i);

    if (slots != shownSlots)
    {
        shownSlots = slots;
        knobs.clear();
        for (int s : slots)
            addAndMakeVisible (knobs.add (new Knob (proc, s)));
        resized();
    }

    for (auto* k : knobs)
        k->refresh();

    repaint();
}

void ParamPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    g.setColour (theme::outline);
    g.drawVerticalLine (0, 0.0f, (float) getHeight());
    const int headerH = theme::scaled (24);
    theme::drawSectionTitle (g, getLocalBounds().reduced (10, 6).removeFromTop (headerH), "Parameters");

    if (knobs.isEmpty())
    {
        g.setColour (theme::textFaint);
        g.setFont (theme::font (13.0f));
        g.drawFittedText ("No parameters", getLocalBounds().reduced (14).withTrimmedTop (headerH + 6), juce::Justification::topLeft, 1);
    }
}

void ParamPanel::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    const int headerH = theme::scaled (24);
    auto header = area.removeFromTop (headerH);
    addButton.setBounds (header.removeFromRight (theme::scaled (60)).reduced (0, 1));
    area.removeFromTop (6);

    // Rotary knob height stays fixed at 50 px; only label/value rows grow with UI scale.
    const int knobW = juce::jmax (72, theme::scaled (60));
    const int knobH = theme::scaled (16) + 50 + theme::scaled (14) + 4;
    const int perRow = juce::jmax (1, area.getWidth() / knobW);

    for (int i = 0; i < knobs.size(); ++i)
    {
        knobs[i]->setBounds (area.getX() + (i % perRow) * knobW, area.getY() + (i / perRow) * knobH, knobW - 4, knobH - 4);
        knobs[i]->resized();
    }
}

} // namespace fd2
