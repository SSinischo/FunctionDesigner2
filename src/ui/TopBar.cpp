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

    lookAndFeelChanged();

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

void TopBar::lookAndFeelChanged()
{
    mutateButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.22f));
}

void TopBar::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    theme::drawHeaderRule (g, juce::Rectangle<float> (0.0f, (float) getHeight() - 1.0f, (float) getWidth(), 1.0f));
    theme::drawLogo (g, logoArea().toFloat());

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

juce::Rectangle<int> TopBar::logoArea() const
{
    const int h = juce::jmin (getHeight() - 8, theme::scaled (26));
    return { 12, (getHeight() - h) / 2, (int) std::ceil (theme::logoWidth ((float) h)) + 4, h };
}

void TopBar::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    const bool compact = getWidth() < theme::scaled (1300);
    area.removeFromLeft (logoArea().getRight() + 6 - area.getX());

    hearButton.setButtonText (compact ? "Hear sel." : "Hear selection");

    int helpW = theme::scaled (30);
    int mutateW = theme::scaled (compact ? 76 : 90);
    int droneW = theme::scaled (84);
    int hearW = theme::scaled (compact ? 84 : 116);
    int menuW = theme::scaled (64);
    int modeW = theme::scaled (84);
    int safeW = theme::scaled (96);
    int gap = theme::scaled (6);
    int bigGap = theme::scaled (compact ? 10 : 18);
    int rightGap = theme::scaled (10);

    // At large UI scales or narrow windows, shrink button widths proportionally so nothing overlaps.
    const int needed = menuW + bigGap + modeW * 2 + bigGap + safeW + gap
                     + rightGap + hearW + gap + droneW + gap + mutateW + gap + helpW;
    if (needed > area.getWidth() && needed > 0)
    {
        const float fit = (float) area.getWidth() / (float) needed;
        auto sc = [fit] (int v) { return juce::jmax (1, juce::roundToInt ((float) v * fit)); };
        helpW = sc (helpW);
        mutateW = sc (mutateW);
        droneW = sc (droneW);
        hearW = sc (hearW);
        menuW = sc (menuW);
        modeW = sc (modeW);
        safeW = sc (safeW);
        gap = juce::jmax (2, sc (gap));
        bigGap = juce::jmax (4, sc (bigGap));
        rightGap = juce::jmax (4, sc (rightGap));
    }

    helpButton.setBounds (area.removeFromRight (helpW));
    area.removeFromRight (gap);
    mutateButton.setBounds (area.removeFromRight (mutateW));
    area.removeFromRight (gap);
    droneButton.setBounds (area.removeFromRight (droneW));
    area.removeFromRight (gap);
    hearButton.setBounds (area.removeFromRight (hearW));
    area.removeFromRight (rightGap);

    menuButton.setBounds (area.removeFromLeft (menuW));
    area.removeFromLeft (bigGap);
    waveformButton.setBounds (area.removeFromLeft (modeW));
    spectralButton.setBounds (area.removeFromLeft (modeW));
    area.removeFromLeft (bigGap);
    safeButton.setBounds (area.removeFromLeft (safeW));
    area.removeFromLeft (gap);
    readoutArea = area;
}

} // namespace fd2
