#pragma once
#include "Theme.h"
#include "../engine/AudioEngine.h"

class WaveView : public juce::Component
{
public:
    explicit WaveView (bool isReversed) : reversed (isReversed) {}
    void setData (std::shared_ptr<const AudioData> d, const juce::String& footerText);
    void setPlayhead (double p);
    std::function<void (double)> onSeek;
    std::function<void()> onBrowse;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedTop (48).withTrimmedBottom (36).reduced (14, 0); }
    const bool reversed;
    std::shared_ptr<const AudioData> data;
    juce::String footer;
    double playhead = -1.0;
};
