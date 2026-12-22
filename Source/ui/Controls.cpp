#include "Controls.h"

void RoundButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    auto a = top, b = bottom;
    if (over) { a = a.brighter (0.15f); b = b.brighter (0.15f); }
    if (down) std::swap (a, b);
    g.setGradientFill (juce::ColourGradient::vertical (a, r.getY(), b, r.getBottom()));
    g.fillEllipse (r);
    g.setColour (juce::Colours::white.withAlpha (isEnabled() ? 1.0f : 0.35f));

    const auto in = r.reduced (r.getWidth() * 0.3f);
    juce::Path p;
    if (icon == arrow)
    {
        p.addArrow ({ in.getX(), in.getCentreY(), in.getRight(), in.getCentreY() },
                    in.getWidth() * 0.2f, in.getWidth() * 0.6f, in.getWidth() * 0.45f);
        g.fillPath (p);
    }
    else if (playing)
    {
        g.fillRect (in.withWidth (in.getWidth() * 0.3f));
        g.fillRect (in.withTrimmedLeft (in.getWidth() * 0.7f));
    }
    else
    {
        p.addTriangle (in.getX() + 1.0f, in.getY(), in.getX() + 1.0f, in.getBottom(), in.getRight() + 1.0f, in.getCentreY());
        g.fillPath (p);
    }
}

void DragHandle::paint (juce::Graphics& g)
{
    juce::Path outline, dashed;
    outline.addRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f);
    const float dashes[] = { 5.0f, 4.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (Theme::accent.withAlpha (isEnabled() ? 1.0f : 0.35f));
    g.fillPath (dashed);
    g.setFont (Theme::font (13.0f, juce::Font::bold));
    g.drawText ("DRAG TO DAW", getLocalBounds(), juce::Justification::centred);
}

void DragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || ! isEnabled() || e.getDistanceFromDragStart() < 5 || getFile == nullptr) return;
    const auto file = getFile();
    if (! file.existsAsFile()) return;

    dragging = true;
    juce::Component::SafePointer<DragHandle> safe (this);
    const bool started = juce::DragAndDropContainer::performExternalDragDropOfFiles (
        { file.getFullPathName() }, false, this, [safe] { if (safe != nullptr) safe->dragging = false; });
    if (! started) dragging = false;
}
