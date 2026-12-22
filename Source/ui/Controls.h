#pragma once
#include "Theme.h"

class RoundButton : public juce::Button
{
public:
    enum Icon { play, arrow };
    RoundButton (Icon i, juce::Colour t, juce::Colour b) : juce::Button ({}), icon (i), top (t), bottom (b) {}
    void setPlaying (bool p) { if (p != playing) { playing = p; repaint(); } }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    const Icon icon;
    const juce::Colour top, bottom;
    bool playing = false;
};

class DragHandle : public juce::Component
{
public:
    std::function<juce::File()> getFile;
    bool isDragging() const { return dragging; }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    bool dragging = false;
};
