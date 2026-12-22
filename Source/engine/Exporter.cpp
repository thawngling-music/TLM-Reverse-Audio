#include "Exporter.h"
#include <juce_audio_basics/juce_audio_basics.h>

bool Exporter::writeWav (const AudioData& d, const juce::File& file)
{
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr) return false;

    const int bits = d.bits <= 8 ? 8 : d.bits <= 16 ? 16 : d.bits <= 24 ? 24 : 32;
    const int channels = d.samples.getNumChannels();
    using Format = juce::AudioFormatWriterOptions::SampleFormat;

    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                   .withSampleRate (d.sampleRate)
                                                   .withNumChannels (channels)
                                                   .withBitsPerSample (bits)
                                                   .withSampleFormat (d.isFloat ? Format::floatingPoint
                                                                                : Format::integral));
    if (writer == nullptr) return false;

    const int length = d.samples.getNumSamples();
    if (d.isFloat)
        return writer->writeFromAudioSampleBuffer (d.samples, 0, length);

    // Exact inverse of JUCE's int-to-float read, so 16/24-bit data stays bit-exact
    constexpr int block = 8192;
    std::vector<std::vector<int>> ints ((size_t) channels, std::vector<int> (block));
    std::vector<const int*> pointers ((size_t) channels + 1, nullptr);

    for (int pos = 0; pos < length; pos += block)
    {
        const int count = juce::jmin (block, length - pos);
        for (int c = 0; c < channels; ++c)
        {
            const float* src = d.samples.getReadPointer (c, pos);
            for (int i = 0; i < count; ++i)
                ints[(size_t) c][(size_t) i] = (int) juce::jlimit (-2147483648.0, 2147483647.0,
                                                                    std::round (src[i] * 2147483648.0));
            pointers[(size_t) c] = ints[(size_t) c].data();
        }
        if (! writer->write (pointers.data(), count)) return false;
    }
    return true;
}

bool Exporter::writeMidi (const juce::MidiFile& midi, const juce::File& file)
{
    juce::FileOutputStream stream (file);
    return stream.openedOk() && midi.writeTo (stream);
}

juce::File Exporter::makeTempFile (const juce::String& name)
{
    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                      .getChildFile ("TLMReverse").getChildFile (juce::Uuid().toString());
    folder.createDirectory();
    return folder.getChildFile (name);
}

juce::File Exporter::keepCopy (const juce::File& source)
{
    auto folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("TLM Reverse");
    if (folder.createDirectory().failed()) return source;

    auto target = folder.getChildFile (source.getFileName());
    if (target.existsAsFile() && ! target.hasIdenticalContentTo (source))
        target = target.getNonexistentSibling (false);

    return target.existsAsFile() || source.copyFileTo (target) ? target : source;
}
