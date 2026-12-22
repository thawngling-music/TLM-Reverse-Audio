#pragma once
#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/Views.h"

// Fixed 960 x 486 layout; the editor scales it
class MainView : public juce::Component, public juce::FileDragAndDropTarget,
                 private juce::ChangeListener, private juce::Timer
{
public:
    explicit MainView (TLMProcessor&);
    ~MainView() override;
    void paint (juce::Graphics&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return ! drag.isDragging(); }
    void filesDropped (const juce::StringArray& f, int, int) override { processor.loadFile (juce::File (f[0])); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void applySettings();
    void browse();
    void exportFile();

    TLMProcessor& processor;
    std::shared_ptr<const Document> doc;
    WaveView original { false }, reversed { true };
    RoundButton playA { RoundButton::play, juce::Colour (0xff414750), juce::Colour (0xff2e333b) },
                playB { RoundButton::play, Theme::greenTop, Theme::greenBottom },
                flip { RoundButton::arrow, Theme::blueTop, Theme::blueBottom };
    juce::TextButton audioTab { "AUDIO" }, midiTab { "MIDI" }, loop { "LOOP" },
                     normalize { "NORMALIZE" }, trim { "TRIM" }, exportButton { "EXPORT WAV" },
                     captureButton { "CAPTURE" }, lengthButton { "2.0 s" }, stopButton { "STOP" };
    juce::Slider fade, speed, mix;
    double captureSeconds = 2.0;
    DragHandle drag;
    std::unique_ptr<juce::FileChooser> chooser;
};

class TLMEditor : public juce::AudioProcessorEditor
{
public:
    explicit TLMEditor (TLMProcessor&);
    ~TLMEditor() override { setLookAndFeel (nullptr); }
    void resized() override;

private:
    Theme::Look look;
    MainView view;
};
