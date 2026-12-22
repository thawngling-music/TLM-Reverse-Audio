#include "AudioEngine.h"

std::shared_ptr<AudioData> AudioEngine::load (const juce::File& file, juce::String& error,
                                              const std::function<bool (float)>& progress)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();   // WAV, AIFF, FLAC; MP3 through CoreAudio on macOS
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0 || reader->sampleRate <= 0)
    {
        error = "Cannot read this file. It may be unsupported or corrupted.";
        return {};
    }
    if (reader->lengthInSamples * (juce::int64) reader->numChannels > 180000000)
    {
        error = "File is too long (limit is about 30 minutes of 48 kHz stereo).";
        return {};
    }

    auto data = std::make_shared<AudioData>();
    const int channels = (int) reader->numChannels;
    const int length = (int) reader->lengthInSamples;
    const bool mp3 = file.hasFileExtension ("mp3");
    data->sampleRate = reader->sampleRate;
    data->bits = mp3 ? 24 : (int) reader->bitsPerSample;
    data->isFloat = ! mp3 && reader->usesFloatingPointData;
    data->samples.setSize (channels, length);

    std::vector<float*> pointers ((size_t) channels);
    for (int pos = 0; pos < length;)
    {
        const int count = juce::jmin (65536, length - pos);
        for (int c = 0; c < channels; ++c)
            pointers[(size_t) c] = data->samples.getWritePointer (c, pos);

        if (! reader->read (pointers.data(), channels, pos, count))
        {
            error = "Reading failed. The file may be damaged.";
            return {};
        }
        pos += count;
        if (! progress ((float) pos / (float) length))
            return {};
    }
    buildPeaks (*data);
    return data;
}

std::shared_ptr<AudioData> AudioEngine::reverse (const AudioData& in, const Settings& s)
{
    const int channels = in.samples.getNumChannels();
    int first = 0, last = in.samples.getNumSamples();

    if (s.trim)
    {
        const float threshold = juce::Decibels::decibelsToGain (-60.0f);
        auto silent = [&] (int i)
        {
            for (int c = 0; c < channels; ++c)
                if (std::abs (in.samples.getSample (c, i)) > threshold)
                    return false;
            return true;
        };
        while (first < last && silent (first)) ++first;
        while (last > first && silent (last - 1)) --last;
        if (first == last) { first = 0; last = in.samples.getNumSamples(); }
    }

    auto out = std::make_shared<AudioData>();
    out->sampleRate = in.sampleRate;
    out->bits = in.bits;
    out->isFloat = in.isFloat;
    const int length = last - first;
    out->samples.setSize (channels, length);

    for (int c = 0; c < channels; ++c)
    {
        const float* src = in.samples.getReadPointer (c);
        float* dst = out->samples.getWritePointer (c);
        for (int i = 0; i < length; ++i)
            dst[i] = src[last - 1 - i];
    }

    if (s.normalize)
    {
        const float peak = out->samples.getMagnitude (0, length);
        if (peak > 0.0f)
            out->samples.applyGain (juce::Decibels::decibelsToGain (-0.1f) / peak);
    }

    const int fade = juce::jmin (length / 2, juce::roundToInt (s.fadeMs * 0.001 * in.sampleRate));
    if (fade > 0)
    {
        out->samples.applyGainRamp (0, fade, 0.0f, 1.0f);
        out->samples.applyGainRamp (length - fade, fade, 1.0f, 0.0f);
    }
    buildPeaks (*out);
    return out;
}

void AudioEngine::buildPeaks (AudioData& d)
{
    const int length = d.samples.getNumSamples();
    const int columns = juce::jmin (800, length);
    d.peaks.clear();

    for (int x = 0; x < columns; ++x)
    {
        const int a = (int) ((juce::int64) x * length / columns);
        const int b = (int) ((juce::int64) (x + 1) * length / columns);
        auto range = d.samples.findMinMax (0, a, b - a);
        for (int c = 1; c < d.samples.getNumChannels(); ++c)
            range = range.getUnionWith (d.samples.findMinMax (c, a, b - a));
        d.peaks.push_back (range);
    }
}
