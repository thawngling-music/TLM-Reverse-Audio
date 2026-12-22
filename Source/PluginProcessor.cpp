#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "engine/Exporter.h"
#include "engine/MidiEngine.h"

TLMProcessor::TLMProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

TLMProcessor::~TLMProcessor()
{
    ++generation[0];
    ++generation[1];
    pool.removeAllJobs (true, 30000);
}

void TLMProcessor::loadFile (const juce::File& file)
{
    const bool isMidi = file.hasFileExtension ("mid;midi");
    if (! isMidi && ! file.hasFileExtension ("wav;aif;aiff;flac;mp3"))
    {
        { const juce::ScopedLock sl (stateLock); error = "Unsupported file type. Use WAV, AIFF, FLAC, MP3 or MIDI."; }
        sendChangeMessage();
        return;
    }
    const int slot = isMidi ? midi : audio;
    mode = slot;
    { const juce::ScopedLock sl (stateLock); files[slot] = file; }
    rebuild (slot);
}

void TLMProcessor::rebuild (int slot)
{
    juce::File file;
    Settings s;
    {
        const juce::ScopedLock sl (stateLock);
        file = files[slot];
        s = settings;
        if (file != juce::File()) error.clear();
    }
    if (file == juce::File()) return;

    const int ticket = ++generation[slot];
    ++pending;
    progress = 0.0f;
    sendChangeMessage();

    pool.addJob ([this, slot, file, s, ticket]
    {
        auto current = [this, slot, ticket] { return generation[slot].load() == ticket; };
        juce::String problem;
        auto doc = std::make_shared<Document>();
        doc->source = file;

        try
        {
            if (current() && ! file.existsAsFile())
                problem = "File not found: " + file.getFileName();
            else if (current() && slot == midi)
            {
                juce::MidiFile input;
                if (MidiEngine::load (file, input, problem))
                {
                    const auto reversed = MidiEngine::reverse (input);
                    doc->original = MidiEngine::preview (input);
                    doc->reversed = MidiEngine::preview (reversed);
                    doc->output = Exporter::makeTempFile (file.getFileNameWithoutExtension() + "_reverse.mid");
                    if (! Exporter::writeMidi (reversed, doc->output)) problem = "Could not write the MIDI file.";
                }
            }
            else if (current())
            {
                const auto old = getSlot (audio);
                if (old != nullptr && old->source == file)
                    doc->original = old->original;
                else
                    doc->original = AudioEngine::load (file, problem, [this, &current] (float p)
                    {
                        progress = p;
                        return current();
                    });

                if (doc->original != nullptr && current())
                {
                    doc->reversed = AudioEngine::reverse (*doc->original, s);
                    doc->output = Exporter::makeTempFile (file.getFileNameWithoutExtension() + "_reverse.wav");
                    if (! Exporter::writeWav (*doc->reversed, doc->output)) problem = "Could not write the WAV file.";
                }
            }
        }
        catch (const std::bad_alloc&) { problem = "Not enough memory for this file."; }

        if (current())
        {
            if (problem.isNotEmpty())
            {
                const juce::ScopedLock sl (stateLock);
                error = problem;
            }
            else if (doc->reversed != nullptr)
                publish (slot, doc);
        }
        --pending;
        sendChangeMessage();
    });
}

void TLMProcessor::publish (int slot, std::shared_ptr<const Document> next)
{
    {
        const juce::SpinLock::ScopedLockType sl (docLock);
        docs[slot].swap (next);
        playing = 0;
        position = 0.0;
    }
    // "next" now holds the old document and is freed here, never on the audio thread
}

std::shared_ptr<const Document> TLMProcessor::getSlot (int slot) const
{
    const juce::SpinLock::ScopedLockType sl (docLock);
    return docs[slot];
}

std::shared_ptr<const Document> TLMProcessor::getDocument() const { return getSlot (mode.load()); }
juce::String TLMProcessor::getError() const { const juce::ScopedLock sl (stateLock); return error; }
Settings TLMProcessor::getSettings() const  { const juce::ScopedLock sl (stateLock); return settings; }

void TLMProcessor::setSettings (const Settings& s)
{
    { const juce::ScopedLock sl (stateLock); settings = s; }
    rebuild (audio);
}

void TLMProcessor::togglePlay (int which)
{
    if (playing.load() == which) { playing = 0; return; }
    if (getPlayhead (which) < 0.0 || getPlayhead (which) >= 0.999) position = 0.0;
    playing = which;
}

void TLMProcessor::seek (int which, double proportion)
{
    if (auto doc = getDocument())
    {
        const auto& d = which == 1 ? doc->original : doc->reversed;
        position = proportion * d->samples.getNumSamples();
        playing = which;
    }
}

double TLMProcessor::getPlayhead (int which) const
{
    const auto doc = getDocument();
    if (doc == nullptr || playing.load() != which) return -1.0;
    const auto& d = which == 1 ? doc->original : doc->reversed;
    return juce::jlimit (0.0, 1.0, position.load() / juce::jmax (1, d->samples.getNumSamples()));
}

bool TLMProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && (layouts.getMainInputChannelSet() == out || layouts.getMainInputChannelSet().isDisabled());
}

void TLMProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    const juce::SpinLock::ScopedTryLockType sl (docLock);
    const int which = playing.load();
    if (! sl.isLocked() || which == 0) return;

    const auto* doc = docs[mode.load()].get();   // raw pointer: no ownership here
    if (doc == nullptr) return;

    buffer.clear();   // preview replaces the track input, never mixes with it

    const auto& d = which == 1 ? *doc->original : *doc->reversed;
    const int length = d.samples.getNumSamples();
    const double step = d.sampleRate / hostRate;
    double pos = position.load();

    for (int i = 0; i < buffer.getNumSamples(); ++i, pos += step)
    {
        if (pos >= length)
        {
            if (! loop.load()) { playing = 0; pos = 0.0; break; }
            pos = std::fmod (pos, (double) length);
        }
        const int index = (int) pos;
        const int next = juce::jmin (index + 1, length - 1);
        const float frac = (float) (pos - index);

        for (int c = 0; c < buffer.getNumChannels(); ++c)
        {
            const float* src = d.samples.getReadPointer (juce::jmin (c, d.samples.getNumChannels() - 1));
            buffer.addSample (c, i, src[index] + frac * (src[next] - src[index]));
        }
    }
    position = pos;
}

void TLMProcessor::getStateInformation (juce::MemoryBlock& block)
{
    juce::XmlElement xml ("TLMREVERSE");
    {
        const juce::ScopedLock sl (stateLock);
        xml.setAttribute ("fade", (double) settings.fadeMs);
        xml.setAttribute ("normalize", settings.normalize);
        xml.setAttribute ("trim", settings.trim);
        xml.setAttribute ("audioFile", files[audio].getFullPathName());
        xml.setAttribute ("midiFile", files[midi].getFullPathName());
    }
    xml.setAttribute ("loop", loop.load());
    xml.setAttribute ("mode", mode.load());
    copyXmlToBinary (xml, block);
}

void TLMProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("TLMREVERSE")) return;
    {
        const juce::ScopedLock sl (stateLock);
        settings.fadeMs = (float) juce::jlimit (0.0, 50.0, xml->getDoubleAttribute ("fade", 5.0));
        settings.normalize = xml->getBoolAttribute ("normalize");
        settings.trim = xml->getBoolAttribute ("trim");
        const auto a = xml->getStringAttribute ("audioFile"), m = xml->getStringAttribute ("midiFile");
        files[audio] = a.isEmpty() ? juce::File() : juce::File (a);
        files[midi]  = m.isEmpty() ? juce::File() : juce::File (m);
    }
    loop = xml->getBoolAttribute ("loop");
    mode = juce::jlimit (0, 1, xml->getIntAttribute ("mode"));
    rebuild (audio);
    rebuild (midi);
    sendChangeMessage();
}

juce::AudioProcessorEditor* TLMProcessor::createEditor() { return new TLMEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TLMProcessor(); }
