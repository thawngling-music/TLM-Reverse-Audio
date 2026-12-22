#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/AudioEngine.h"

struct Document
{
    juce::File source, output;
    std::shared_ptr<const AudioData> original, reversed;
};

class TLMProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    enum Mode { audio = 0, midi = 1 };

    TLMProcessor();
    ~TLMProcessor() override;

    void loadFile (const juce::File&);
    void setSettings (const Settings&);
    Settings getSettings() const;
    std::shared_ptr<const Document> getDocument() const;
    juce::String getError() const;

    // Live capture: record the track input, then loop it back reversed
    void startCapture (double seconds);
    void stopLive();
    void setLiveSpeed (float speed);          // 0.25 .. 2.0, baked into the reversed copy
    bool captureFinished() const { return captureReady.load(); }
    void finalizeCapture();                   // message thread only
    std::atomic<bool> capturing { false }, livePlaying { false };
    std::atomic<float> liveSpeed { 1.0f }, liveMix { 1.0f };

    void togglePlay (int which);              // 1 = original, 2 = reversed
    void seek (int which, double proportion);
    int getPlaying() const            { return playing.load(); }
    double getPlayhead (int which) const;     // 0..1, or -1

    std::atomic<int> mode { audio }, pending { 0 };
    std::atomic<bool> loop { false };
    std::atomic<float> progress { 0.0f };

    void prepareToPlay (double rate, int) override  { hostRate = rate; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                  { return true; }
    const juce::String getName() const override      { return TLM_PRODUCT_NAME; }
    bool acceptsMidi() const override                { return false; }
    bool producesMidi() const override               { return false; }
    double getTailLengthSeconds() const override     { return 0.0; }
    int getNumPrograms() override                    { return 1; }
    int getCurrentProgram() override                 { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    void bakeLive();
    void rebuild (int slot);
    void publish (int slot, std::shared_ptr<const Document>);
    std::shared_ptr<const Document> getSlot (int slot) const;

    mutable juce::SpinLock docLock;
    std::shared_ptr<const Document> docs[2];
    mutable juce::CriticalSection stateLock;
    Settings settings;
    juce::File files[2];
    juce::String error;
    std::atomic<int> generation[2] { 0, 0 }, playing { 0 };
    std::atomic<double> position { 0.0 };
    double hostRate = 44100.0;
    juce::AudioBuffer<float> captureBuffer;
    int captureWrite = 0, captureTarget = 0;
    std::atomic<bool> captureReady { false };
    std::atomic<double> livePosition { 0.0 };
    std::shared_ptr<AudioData> capturedOriginal;   // message thread only
    juce::ThreadPool pool { 1 };
};
