#include "ImportOverlay.h"

#include "ui/Theme.h"

namespace fd2
{

namespace
{
    ImportChoice choiceFor (ImportMode mode, int fixedSize = kTableSize, bool ask = false)
    {
        ImportChoice c;
        c.settings.mode = mode;
        c.settings.fixedSize = fixedSize;
        c.askFixedSize = ask;
        return c;
    }
} // namespace

std::vector<std::pair<juce::String, ImportChoice>> importMenuChoices()
{
    return {
        { "Pitch average",      choiceFor (ImportMode::PitchAverage) },
        { "Pitch follow",       choiceFor (ImportMode::PitchFollow) },
        { "Zero snap",          choiceFor (ImportMode::ZeroSnap) },
        { "Frequency estimate", choiceFor (ImportMode::FrequencyEstimate) },
        { "Fixed 2048",         choiceFor (ImportMode::Fixed) },
        { "Fixed...",           choiceFor (ImportMode::Fixed, kTableSize, true) },
        { "FFT 256",            choiceFor (ImportMode::Fft256) },
        { "FFT 512",            choiceFor (ImportMode::Fft512) },
        { "FFT 1024",           choiceFor (ImportMode::Fft1024) },
        { "FFT 2048",           choiceFor (ImportMode::Fft2048) },
        { "Single cycle",       choiceFor (ImportMode::SingleCycle) },
    };
}

int fixedSizeFromText (const juce::String& text, double sampleRate)
{
    const auto t = text.trim();
    if (t.isEmpty())
        return 0;

    if (t.containsOnly ("0123456789"))
    {
        const int v = t.getIntValue();
        return v >= 16 && v <= 16384 ? v : 0;
    }

    const double samples = samplesForNoteName (t.toStdString(), sampleRate);
    const int v = (int) std::lround (samples);
    return v >= 16 && v <= 16384 ? v : 0;
}

//==============================================================================
ImportOverlay::ImportOverlay()
{
    setInterceptsMouseClicks (false, false);
}

void ImportOverlay::begin (const juce::StringArray& files)
{
    rows.clear();
    hovered = -1;

    if (files.size() > 1)
    {
        title = "Import " + juce::String (files.size()) + " files";
        rows.push_back ({ "Single cycles", "One frame per file", { { "Formula", choiceFor (ImportMode::SingleCycle) } }, {} });
    }
    else
    {
        title = "Import " + juce::File (files[0]).getFileName();
        rows.push_back ({ "Pitch average", "Constant pitch", { { "Formula", choiceFor (ImportMode::PitchAverage) } }, {} });
        rows.push_back ({ "Pitch follow", "Varying pitch", { { "Formula", choiceFor (ImportMode::PitchFollow) } }, {} });
        rows.push_back ({ "Zero snap", "Varying pitch, simple waves", { { "Formula", choiceFor (ImportMode::ZeroSnap) } }, {} });
        rows.push_back ({ "Frequency estimate", "Harmonics only", { { "Formula", choiceFor (ImportMode::FrequencyEstimate) } }, {} });
        rows.push_back ({ "Fixed", "Samples per cycle", { { "2048", choiceFor (ImportMode::Fixed) },
                                                          { "Custom...", choiceFor (ImportMode::Fixed, kTableSize, true) } }, {} });
        rows.push_back ({ "FFT", "Spectral, by window size", { { "256", choiceFor (ImportMode::Fft256) },
                                                               { "512", choiceFor (ImportMode::Fft512) },
                                                               { "1024", choiceFor (ImportMode::Fft1024) },
                                                               { "2048", choiceFor (ImportMode::Fft2048) } }, {} });
        rows.push_back ({ "Single cycle", "Whole file = one cycle", { { "Formula", choiceFor (ImportMode::SingleCycle) } }, {} });
    }

    resized();
    setVisible (true);
    toFront (false);
    repaint();
}

void ImportOverlay::end()
{
    setVisible (false);
    hovered = -1;
}

void ImportOverlay::hover (juce::Point<int> position)
{
    const int z = zoneAt (position);
    if (z != hovered)
    {
        hovered = z;
        repaint();
    }
}

int ImportOverlay::zoneAt (juce::Point<int> position) const
{
    for (size_t i = 0; i < zones.size(); ++i)
        if (zones[i].bounds.contains (position))
            return (int) i;
    return -1;
}

std::optional<ImportChoice> ImportOverlay::choiceAt (juce::Point<int> position) const
{
    const int z = zoneAt (position);
    if (z < 0)
        return std::nullopt;
    return zones[(size_t) z].choice;
}

void ImportOverlay::resized()
{
    zones.clear();
    if (rows.empty())
        return;

    const int titleHeight = theme::scaled (40), rowGap = 6, cellGap = 6;
    const int width = juce::jmin (theme::scaled (820), getWidth() - 40);
    const int headerWidth = juce::jmin (width * 2 / 5, theme::scaled (200));
    const int minRowH = theme::scaled (40), maxRowH = theme::scaled (64);
    const int rowHeight = juce::jlimit (minRowH, juce::jmax (minRowH, maxRowH), (getHeight() - 80 - titleHeight) / (int) rows.size() - rowGap);
    const int height = juce::jmin (getHeight() - 20, titleHeight + (int) rows.size() * (rowHeight + rowGap) + 14);
    panelArea = getLocalBounds().withSizeKeepingCentre (width, height);

    auto area = panelArea.reduced (14, 0);
    area.removeFromTop (titleHeight);

    for (auto& row : rows)
    {
        auto r = area.removeFromTop (rowHeight);
        area.removeFromTop (rowGap);
        row.header = r.removeFromLeft (headerWidth);

        const int n = (int) row.choices.size();
        const int cellWidth = (r.getWidth() - cellGap * (n - 1)) / n;
        for (int i = 0; i < n; ++i)
        {
            auto cell = r.removeFromLeft (cellWidth);
            r.removeFromLeft (cellGap);

            // The cell's main area imports into the formula; its bottom strip into a new sketch.
            auto strip = cell.removeFromBottom (juce::jmax (theme::scaled (16), rowHeight / 3));
            auto choice = row.choices[(size_t) i].second;
            zones.push_back ({ cell, choice, row.choices[(size_t) i].first });
            choice.asSketch = true;
            zones.push_back ({ strip, choice, "Sketch" });
        }
    }
}

void ImportOverlay::paint (juce::Graphics& g)
{
    g.fillAll (theme::background.withAlpha (0.78f));

    g.setColour (theme::panel);
    theme::fillBox (g, panelArea.toFloat(), 8.0f);
    g.setColour (theme::accent.withAlpha (0.6f));
    theme::strokeBox (g, panelArea.toFloat().reduced (0.5f), 8.0f, 1.5f);

    g.setColour (theme::text);
    g.setFont (theme::font (16.0f, true));
    g.drawText (title, panelArea.reduced (16, 0).removeFromTop (theme::scaled (40)), juce::Justification::centredLeft, true);

    for (auto& row : rows)
    {
        g.setColour (theme::text);
        g.setFont (theme::font (14.0f, true));
        auto header = row.header.reduced (2, 4);
        g.drawText (row.name, header.removeFromTop (header.getHeight() / 2), juce::Justification::bottomLeft, true);
        g.setColour (theme::textDim);
        g.setFont (theme::font (12.0f));
        g.drawText (row.detail, header, juce::Justification::topLeft, true);
    }

    for (size_t i = 0; i < zones.size(); ++i)
    {
        const auto& z = zones[i];
        const bool sketch = z.choice.asSketch;
        const bool hot = (int) i == hovered;
        const auto base = sketch ? theme::accentBlue : theme::accent;
        const auto r = z.bounds.toFloat().reduced (0.5f);

        g.setColour (hot ? base.withAlpha (0.85f) : theme::panelRaised);
        theme::fillBox (g, r, sketch ? 3.0f : 4.0f);
        g.setColour (hot ? base : theme::outline);
        theme::strokeBox (g, r, sketch ? 3.0f : 4.0f, 1.0f);

        g.setColour (hot ? theme::onAccent : (sketch ? theme::textDim : theme::text));
        g.setFont (theme::font (sketch ? 11.0f : 13.5f, ! sketch));
        g.drawText (z.label, z.bounds, juce::Justification::centred, true);
    }
}

} // namespace fd2
