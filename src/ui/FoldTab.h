#pragma once

#include "ui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fd2
{

/**
    Folds a panel away to save height. Open, it is a thin strip down the panel's left edge with a
    fold arrow. Folded, it is a slim bar with the panel's name (and what's in it). Click either to toggle.
*/
class FoldTab : public juce::Component,
                public juce::SettableTooltipClient
{
public:
    static constexpr int kStripWidth = 16, kFoldedHeight = 22;
    static int stripWidth() { return juce::jlimit (14, 24, theme::scaled (kStripWidth)); }
    static int foldedHeight() { return theme::scaled (kFoldedHeight); }

    FoldTab (juce::String panelTitle, juce::String panelSummary)
        : title (std::move (panelTitle)), summary (std::move (panelSummary))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        updateTooltip();
    }

    void setFolded (bool shouldBeFolded)
    {
        if (folded == shouldBeFolded)
            return;
        folded = shouldBeFolded;
        updateTooltip();
        repaint();
    }

    bool isFolded() const noexcept { return folded; }

    /** Called when clicked: the owner flips the state and lays out again. */
    std::function<void()> onToggle;

    void paint (juce::Graphics& g) override
    {
        const auto hot = isMouseOver();
        g.fillAll (hot ? theme::panelRaised.brighter (0.06f) : theme::panel);
        g.setColour (theme::outline);

        if (folded)
        {
            g.drawHorizontalLine (0, 0.0f, (float) getWidth());
            auto row = getLocalBounds().reduced (10, 0);
            theme::drawDisclosure (g, row.removeFromLeft (theme::scaled (12)).toFloat(), false, hot ? theme::text : theme::textDim);
            row.removeFromLeft (theme::scaled (3));
            const int titleWidth = juce::jmin (row.getWidth(), theme::sectionTitleWidth (title, false) + theme::scaled (12));
            theme::drawSectionTitle (g, row.removeFromLeft (titleWidth), title, {}, false);
            g.setColour (theme::textFaint);
            g.setFont (theme::font (10.5f));
            g.drawText (summary, row, juce::Justification::centredLeft, true);
        }
        else
        {
            g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());
            g.drawHorizontalLine (0, 0.0f, (float) getWidth());
            theme::drawDisclosure (g, getLocalBounds().removeFromTop (foldedHeight()).toFloat(), true, hot ? theme::text : theme::textFaint);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && contains (e.getPosition()) && onToggle)
            onToggle();
    }

private:
    void updateTooltip()
    {
        setTooltip (folded ? "Show " + title.toLowerCase() : "Hide " + title.toLowerCase());
    }

    juce::String title, summary;
    bool folded = false;
};

} // namespace fd2
