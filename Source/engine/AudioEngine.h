#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>
#include <memory>
#include <vector>

struct Note { double start, end; int pitch; };

// Immutable once published to the UI / audio thread.
struct AudioData
{
    juce::AudioBuffer<float> samples;
    double sampleRate = 44100.0;
    int bits = 24;
    bool isFloat = false;
    std::vector<juce::Range<float>> peaks;   // audio mode display
    std::vector<Note> notes;                 // MIDI mode display (seconds)
    double seconds() const { return samples.getNumSamples() / sampleRate; }
};

struct Settings { float fadeMs = 5.0f; bool normalize = false, trim = false; };

namespace AudioEngine
{
    // progress returns false to cancel
    std::shared_ptr<AudioData> load (const juce::File&, juce::String& error,
                                     const std::function<bool (float)>& progress);
    std::shared_ptr<AudioData> reverse (const AudioData&, const Settings&);
    void buildPeaks (AudioData&);
}
