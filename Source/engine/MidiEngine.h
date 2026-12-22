#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "AudioEngine.h"

namespace MidiEngine
{
    bool load (const juce::File&, juce::MidiFile&, juce::String& error);
    juce::MidiFile reverse (const juce::MidiFile&);
    // Notes for the piano roll, plus a simple sine render for preview
    std::shared_ptr<AudioData> preview (const juce::MidiFile&);
}
