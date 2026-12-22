#pragma once
#include "AudioEngine.h"

namespace Exporter
{
    bool writeWav (const AudioData&, const juce::File&);
    bool writeMidi (const juce::MidiFile&, const juce::File&);
    // Fresh temporary path: <temp>/TLMReverse/<uuid>/<name>
    juce::File makeTempFile (const juce::String& name);
    // Copy to ~/Music/TLM Reverse so a DAW that only references the file keeps it
    juce::File keepCopy (const juce::File&);
}
