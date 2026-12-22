#include "Views.h"

void WaveView::setData (std::shared_ptr<const AudioData> d, const juce::String& footerText)
{
    data = std::move (d);
    footer = footerText;
    repaint();
}

void WaveView::setPlayhead (double p)
{
    if (p != playhead) { playhead = p; repaint(); }
}

void WaveView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (reversed ? Theme::panelRev : Theme::panel);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (reversed ? Theme::borderRev : Theme::border);
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    g.setColour (reversed ? Theme::accent : Theme::dim);
    g.setFont (Theme::font (12.0f, juce::Font::bold));
    g.drawText (reversed ? "REVERSED" : "ORIGINAL", 14, 10, 150, 20, juce::Justification::centredLeft);

    const auto area = plot();
    if (data == nullptr)
    {
        g.setColour (Theme::dim);
        g.setFont (Theme::font (15.0f));
        g.drawText (reversed ? "Reversed result appears here" : "Drop an audio or MIDI file here",
                    area, juce::Justification::centred);
    }
    else
    {
        g.setGradientFill (reversed ? juce::ColourGradient::vertical (Theme::waveRev, area.getY(),
                                                                      Theme::blueBottom, area.getBottom())
                                    : juce::ColourGradient::vertical (Theme::wave, area.getY(),
                                                                      Theme::wave, area.getBottom()));
        if (! data->notes.empty())
        {
            int low = 127, high = 0;
            for (const auto& n : data->notes) { low = juce::jmin (low, n.pitch); high = juce::jmax (high, n.pitch); }
            const float row = juce::jmin (8.0f, area.getHeight() / (float) (high - low + 1));
            const double scale = area.getWidth() / juce::jmax (0.001, data->seconds());
            for (const auto& n : data->notes)
                g.fillRect (area.getX() + (float) (n.start * scale),
                            area.getBottom() - (float) (n.pitch - low + 1) * row,
                            juce::jmax (1.5f, (float) ((n.end - n.start) * scale) - 1.0f),
                            juce::jmax (1.5f, row - 1.0f));
        }
        else
        {
            const float column = area.getWidth() / (float) juce::jmax (size_t (1), data->peaks.size());
            for (size_t i = 0; i < data->peaks.size(); ++i)
            {
                const float top = area.getCentreY() - juce::jlimit (-1.0f, 1.0f, data->peaks[i].getEnd()) * area.getHeight() * 0.5f;
                const float bottom = area.getCentreY() - juce::jlimit (-1.0f, 1.0f, data->peaks[i].getStart()) * area.getHeight() * 0.5f;
                g.fillRect (area.getX() + (float) i * column, top, column, juce::jmax (1.0f, bottom - top));
            }
        }
        if (playhead >= 0.0)
        {
            g.setColour (juce::Colours::white);
            g.fillRect (area.getX() + (float) playhead * area.getWidth(), area.getY(), 1.5f, area.getHeight());
        }
    }
    g.setColour (Theme::dim);
    g.setFont (Theme::font (12.0f));
    g.drawText (footer, getLocalBounds().removeFromBottom (32).reduced (14, 0), juce::Justification::centred);
}

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    if (! reversed && (data == nullptr || e.y > getHeight() - 36))
    {
        if (onBrowse) onBrowse();
    }
    else if (data != nullptr && plot().contains (e.position) && onSeek)
        onSeek ((e.position.x - plot().getX()) / plot().getWidth());
}
