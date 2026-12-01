#include "Theme.h"

namespace fd2::theme
{

juce::Colour forCategory (Category c)
{
    switch (c)
    {
        case Category::Oscillator: return juce::Colour (0xfff5b942);
        case Category::Shaper:     return juce::Colour (0xfffb7c5b);
        case Category::Combiner:   return juce::Colour (0xfff472b6);
        case Category::Motion:     return juce::Colour (0xffa3e635);
        case Category::Phase:      return juce::Colour (0xff22d3ee);
        case Category::Spectral:   return juce::Colour (0xffa78bfa);
        case Category::Layer:      return juce::Colour (0xffe879f9);
        case Category::Effect:     return juce::Colour (0xff2dd4bf);
        case Category::Math:       return juce::Colour (0xffc084fc);
        case Category::Logic:      return juce::Colour (0xff5eead4);
        case Category::Operator:   return juce::Colour (0xffaab1bd);
        case Category::Variable:   return juce::Colour (0xff60a5fa);
        case Category::Constant:   return juce::Colour (0xff7dd3fc);
    }
    return text;
}

juce::Colour forNode (const Node& n)
{
    const auto& lib = Library::instance();

    switch (n.kind)
    {
        case NodeKind::Number:   return juce::Colour (0xffd1d5db);
        case NodeKind::Param:    return juce::Colour (0xff34d399);
        case NodeKind::Empty:    return juce::Colour (0xff6b7280);
        case NodeKind::Variable:
            if (auto* v = lib.variable (n.name))
                return forCategory (v->category);
            return forCategory (Category::Variable);
        case NodeKind::Operator:
            if (auto* o = lib.operatorFor (n))
                return forCategory (o->category);
            return forCategory (Category::Operator);
        case NodeKind::Call:
            if (auto* f = lib.function (n.name))
                return forCategory (f->category);
            return forCategory (Category::Math);
    }
    return text;
}

juce::Font font (float height, bool bold)
{
    auto options = juce::FontOptions (height);
    if (bold)
        options = options.withStyle ("Bold");
    return juce::Font (options);
}

juce::Font mono (float height)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
}

float monoCharWidth (const juce::Font& f)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, "MMMMMMMMMMMMMMMMMMMM", 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth() / 20.0f;
}

void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const float* data, int count, float scale,
               juce::Colour colour, float thickness)
{
    if (data == nullptr || count < 2 || scale <= 0.0f)
        return;

    juce::Path p;
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;

    for (int i = 0; i <= count; ++i)
    {
        const float v = data[i % count];
        const float x = area.getX() + area.getWidth() * (float) i / (float) count;
        const float y = midY - juce::jlimit (-1.2f, 1.2f, v / scale) * halfH;

        if (i == 0)
            p.startNewSubPath (x, y);
        else
            p.lineTo (x, y);
    }

    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    g.setColour (textDim);
    g.setFont (font (11.0f, true));
    g.drawText (title.toUpperCase(), area, juce::Justification::centredLeft, true);
}

void drawDisclosure (juce::Graphics& g, juce::Rectangle<float> box, bool open, juce::Colour colour)
{
    juce::Path p;
    const auto c = box.getCentre();
    if (open)
        p.addTriangle (c.x - 4.0f, c.y - 2.0f, c.x + 4.0f, c.y - 2.0f, c.x, c.y + 3.0f);
    else
        p.addTriangle (c.x - 2.0f, c.y - 4.0f, c.x - 2.0f, c.y + 4.0f, c.x + 3.0f, c.y);
    g.setColour (colour);
    g.fillPath (p);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    auto scheme = juce::LookAndFeel_V4::getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, background);
    scheme.setUIColour (ColourScheme::widgetBackground, panelRaised);
    scheme.setUIColour (ColourScheme::menuBackground, panelRaised);
    scheme.setUIColour (ColourScheme::outline, outline);
    scheme.setUIColour (ColourScheme::defaultText, text);
    scheme.setUIColour (ColourScheme::defaultFill, accent);
    scheme.setUIColour (ColourScheme::highlightedText, text);
    scheme.setUIColour (ColourScheme::highlightedFill, selection.withAlpha (0.5f));
    scheme.setUIColour (ColourScheme::menuText, text);
    setColourScheme (scheme);

    setColour (juce::TextButton::buttonColourId, panelRaised);
    setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.35f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, text);
    setColour (juce::ComboBox::backgroundColourId, panelRaised);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::outlineColourId, outline);
    setColour (juce::TextEditor::focusedOutlineColourId, accentBlue);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, textDim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, outline);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, outline);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::PopupMenu::backgroundColourId, panelRaised);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, selection.withAlpha (0.4f));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff23262e));
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, outline);
    setColour (juce::ScrollBar::thumbColourId, outline.brighter (0.2f));
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                    float startAngle, float endAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (2.0f, radius * 0.16f);
    const float arcRadius = radius - lineW * 0.5f;

    const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float zeroAngle = bipolar ? startAngle + (float) ((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum())) * (endAngle - startAngle)
                                    : startAngle;

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (outline);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (slider.isEnabled() && std::abs (angle - zeroAngle) > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (zeroAngle, angle), juce::jmax (zeroAngle, angle), true);
        g.setColour (fill);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto tip = centre.getPointOnCircumference (arcRadius * 0.62f, angle);
    g.setColour (slider.isEnabled() ? text : textFaint);
    g.drawLine (centre.x, centre.y, tip.x, tip.y, juce::jmax (1.5f, lineW * 0.6f));

    // A frame route on this knob: an inner ring from the knob's value to where frame 1 takes it,
    // and a dot where the frame position has it now (properties set by SynthPanel).
    const auto& props = slider.getProperties();
    if (props.contains ("frameMod"))
    {
        const float amount = (float) (double) props["frameMod"];
        const float now = props.contains ("frameNow") ? (float) (double) props["frameNow"] : -1.0f;
        const float modRadius = arcRadius - lineW * 1.25f;
        const float toPos = juce::jlimit (0.0f, 1.0f, sliderPos + amount);
        const float a0 = startAngle + sliderPos * (endAngle - startAngle);
        const float a1 = startAngle + toPos * (endAngle - startAngle);

        juce::Path mod;
        mod.addCentredArc (centre.x, centre.y, modRadius, modRadius, 0.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), true);
        g.setColour (accentBlue);
        g.strokePath (mod, juce::PathStrokeType (juce::jmax (1.5f, lineW * 0.55f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (now >= 0.0f)
        {
            const float nowPos = juce::jlimit (0.0f, 1.0f, sliderPos + amount * now);
            const auto dot = centre.getPointOnCircumference (arcRadius, startAngle + nowPos * (endAngle - startAngle));
            const float d = juce::jmax (4.0f, lineW * 1.5f);
            g.setColour (accentBlue.brighter (0.4f));
            g.fillEllipse (dot.x - d * 0.5f, dot.y - d * 0.5f, d, d);
        }
    }
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& bg,
                                        bool over, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    auto c = button.getToggleState() ? button.findColour (juce::TextButton::buttonOnColourId) : bg;

    if (down)
        c = c.brighter (0.15f);
    else if (over)
        c = c.brighter (0.07f);

    g.setColour (c);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (button.getToggleState() ? accent.withAlpha (0.8f) : outline);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return font (juce::jmin (14.0f, (float) buttonHeight * 0.5f));
}

juce::Font LookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}

juce::Font LookAndFeel::getPopupMenuFont()
{
    return font (14.0f);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return font (13.0f);
}

namespace
{
    juce::TextLayout layoutTooltip (const juce::String& tipText, float maxWidth)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::topLeft);
        s.append (tipText, font (13.0f), theme::text);
        juce::TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, maxWidth);
        return tl;
    }
} // namespace

juce::Rectangle<int> LookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                    juce::Rectangle<int> parentArea)
{
    const auto tl = layoutTooltip (tipText, 360.0f);
    const int w = (int) std::ceil (tl.getWidth()) + 18;
    const int h = (int) std::ceil (tl.getHeight()) + 12;

    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6,
                                 w, h)
        .constrainedWithin (parentArea);
}

void LookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& tipText, int width, int height)
{
    juce::Rectangle<int> bounds (width, height);
    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (bounds.toFloat(), 5.0f);
    g.setColour (findColour (juce::TooltipWindow::outlineColourId));
    g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 5.0f, 1.0f);

    const auto tl = layoutTooltip (tipText, (float) width - 18.0f);
    tl.draw (g, bounds.toFloat().reduced (9.0f, 6.0f));
}

} // namespace fd2::theme
