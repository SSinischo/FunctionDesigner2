#pragma once

#include "ui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fd2
{

/** A thin draggable bar between two panels. Double-click resets the split. */
class Splitter : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    /** vertical = a vertical bar dragged left and right; otherwise a horizontal bar dragged up and down. */
    explicit Splitter (bool isVertical) : vertical (isVertical)
    {
        setMouseCursor (vertical ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag to resize. Double-click to reset.");
    }

    std::function<void()> onDragStart, onReset;
    std::function<void (int delta)> onDrag;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (over || dragging ? theme::accent.withAlpha (0.35f) : theme::outline.withAlpha (0.6f));

        if (vertical)
            g.fillRect (r.withSizeKeepingCentre (dragging ? 2.0f : 1.0f, r.getHeight()));
        else
            g.fillRect (r.withSizeKeepingCentre (r.getWidth(), dragging ? 2.0f : 1.0f));

        // Grip
        g.setColour (over || dragging ? theme::accent : theme::textFaint);
        const auto c = r.getCentre();
        for (int i = -1; i <= 1; ++i)
        {
            const auto p = vertical ? juce::Point<float> (c.x, c.y + (float) i * 5.0f) : juce::Point<float> (c.x + (float) i * 5.0f, c.y);
            g.fillEllipse (p.x - 1.2f, p.y - 1.2f, 2.4f, 2.4f);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }

    void mouseDown (const juce::MouseEvent&) override
    {
        dragging = true;
        if (onDragStart)
            onDragStart();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (onDrag)
            onDrag (vertical ? e.getDistanceFromDragStartX() : e.getDistanceFromDragStartY());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = false;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (onReset)
            onReset();
    }

private:
    bool vertical;
    bool over = false, dragging = false;
};

} // namespace fd2
