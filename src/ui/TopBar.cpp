#include "TopBar.h"

#include "core/Printer.h"
#include "ui/Theme.h"

namespace fd2
{

TopBar::TopBar (FD2Processor& p) : proc (p)
{
    for (auto* b : { &menuButton, &waveformButton, &spectralButton,
                     &safeButton, &hearButton, &droneButton, &mutateButton, &helpButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
    }

    menuButton.setTooltip ("Menu");
    waveformButton.setTooltip ("Waveform mode (formula of 'phase')");
    spectralButton.setTooltip ("Spectral mode (formula of 'harmonic')");
    safeButton.setTooltip ("Normalize, remove DC, soft-limit");
    hearButton.setTooltip ("Audition selected node only");
    helpButton.setTooltip ("Tips and shortcuts");
    droneButton.setTooltip (proc.isStandalone() ? "Hold last note (Space)" : "Hold last note");
    mutateButton.setTooltip ("Mutate (Ctrl+M)");

    waveformButton.setClickingTogglesState (false);
    spectralButton.setClickingTogglesState (false);
    waveformButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    spectralButton.setConnectedEdges (juce::Button::ConnectedOnLeft);

    menuButton.onClick = [this] { if (onMenu) onMenu (menuButton); };
    waveformButton.onClick = [this] { proc.setMode (Mode::Waveform); };
    spectralButton.onClick = [this] { proc.setMode (Mode::Spectral); };
    safeButton.onClick = [this] { proc.setSafeOutput (! proc.document().state.safeOutput); };
    hearButton.onClick = [this] { proc.setHearSelection (! proc.document().hearSelection); };
    helpButton.onClick = [this] { if (onHelp) onHelp (helpButton); };
    droneButton.onClick = [this]
    {
        proc.setDrone (! proc.isDroneOn());
        refresh();
        if (proc.isDroneOn())
            proc.setStatus ("Drone: " + FD2Processor::noteName (proc.droneNote()));
    };
    mutateButton.onClick = [this] { if (onMutate) onMutate(); };

    mutateButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.22f));

    proc.addListener (this);
    refresh();
    startTimerHz (8);
}

TopBar::~TopBar()
{
    proc.removeListener (this);
}

void TopBar::refresh()
{
    const auto& doc = proc.document();
    waveformButton.setToggleState (doc.state.mode == Mode::Waveform, juce::dontSendNotification);
    spectralButton.setToggleState (doc.state.mode == Mode::Spectral, juce::dontSendNotification);
    safeButton.setToggleState (doc.state.safeOutput, juce::dontSendNotification);
    hearButton.setToggleState (doc.hearSelection, juce::dontSendNotification);
    droneButton.setToggleState (proc.isDroneOn(), juce::dontSendNotification);
    updateDroneLabel();
    repaint();
}

void TopBar::updateDroneLabel()
{
    // The button names the note the drone holds (or would hold): the last note played.
    const auto text = "Drone " + FD2Processor::noteName (proc.droneNote());
    if (droneButton.getButtonText() != text)
        droneButton.setButtonText (text);
    if (droneButton.getToggleState() != proc.isDroneOn())
        droneButton.setToggleState (proc.isDroneOn(), juce::dontSendNotification);
}

void TopBar::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    g.setColour (theme::outline);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    g.setColour (theme::text);
    g.setFont (theme::font (17.0f, true));
    g.drawText ("FunctionDesigner", 14, 0, 160, getHeight(), juce::Justification::centredLeft);
    g.setColour (theme::accent);
    g.drawText ("2", 154, 0, 20, getHeight(), juce::Justification::centredLeft);

    // Safe output readout: show the scaling that was applied so the user can see how the output was fitted.
    if (auto r = proc.latestRender())
    {
        juce::String readout;
        if (r->silent)
            readout = "silent";
        else if (proc.document().state.safeOutput)
            readout = "gain x" + juce::String (r->outputGain, 2) + "   dc " + juce::String (-r->outputDc, 3);
        else
            readout = "raw peak " + juce::String (r->rawPeak, 2) + (r->rawPeak > 1.0f ? "  (clips)" : "");

        g.setColour (r->silent || (! proc.document().state.safeOutput && r->rawPeak > 1.0f) ? theme::warning : theme::textDim);
        g.setFont (theme::mono (12.0f));
        g.drawText (readout, readoutArea, juce::Justification::centredLeft, true);
    }
}

void TopBar::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    const bool compact = getWidth() < 1300;
    area.removeFromLeft (176);

    helpButton.setBounds (area.removeFromRight (30));
    area.removeFromRight (6);
    mutateButton.setBounds (area.removeFromRight (compact ? 76 : 90));
    area.removeFromRight (6);
    droneButton.setBounds (area.removeFromRight (84));
    area.removeFromRight (6);
    hearButton.setBounds (area.removeFromRight (compact ? 84 : 116));
    hearButton.setButtonText (compact ? "Hear sel." : "Hear selection");
    area.removeFromRight (10);

    menuButton.setBounds (area.removeFromLeft (64));
    area.removeFromLeft (compact ? 10 : 18);
    waveformButton.setBounds (area.removeFromLeft (84));
    spectralButton.setBounds (area.removeFromLeft (84));
    area.removeFromLeft (compact ? 10 : 18);
    safeButton.setBounds (area.removeFromLeft (96));
    area.removeFromLeft (6);
    readoutArea = area;
}

} // namespace fd2
