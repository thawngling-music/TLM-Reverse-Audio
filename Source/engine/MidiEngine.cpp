#include "MidiEngine.h"
#include <algorithm>
#include <map>

bool MidiEngine::load (const juce::File& file, juce::MidiFile& midi, juce::String& error)
{
    juce::FileInputStream stream (file);
    if (file.getSize() < 8 * 1024 * 1024 && stream.openedOk() && midi.readFrom (stream))
        for (int t = 0; t < midi.getNumTracks(); ++t)
            for (auto* e : *midi.getTrack (t))
                if (e->message.isNoteOn())
                    return true;

    error = "Not a readable MIDI file with notes.";
    return false;
}

juce::MidiFile MidiEngine::reverse (const juce::MidiFile& in)
{
    double total = 0.0;
    std::map<int, std::vector<std::pair<double, bool>>> pedal;   // channel -> (tick, down)
    std::map<int, std::vector<double>> onsets;                   // channel/pitch -> ticks

    for (int t = 0; t < in.getNumTracks(); ++t)
        for (auto* e : *in.getTrack (t))
        {
            const auto& m = e->message;
            total = juce::jmax (total, m.getTimeStamp());
            if (m.isController() && m.getControllerNumber() == 64)
                pedal[m.getChannel()].push_back ({ m.getTimeStamp(), m.getControllerValue() >= 64 });
            if (m.isNoteOn())
                onsets[m.getChannel() * 128 + m.getNoteNumber()].push_back (m.getTimeStamp());
        }

    for (auto& p : pedal)
        std::stable_sort (p.second.begin(), p.second.end(),
                          [] (const auto& a, const auto& b) { return a.first < b.first; });

    // A note released while the pedal is down rings until the pedal comes up
    auto sustainedEnd = [&] (int channel, int pitch, double start, double end)
    {
        bool down = false;
        double result = end;
        for (const auto& ev : pedal[channel])
        {
            if (ev.first <= end) { down = ev.second; continue; }
            if (! down) break;
            result = total;
            if (! ev.second) { result = ev.first; break; }
        }
        if (down && result == end) result = total;
        for (double next : onsets[channel * 128 + pitch])
            if (next > start && next >= end) result = juce::jmin (result, next);
        return result;
    };

    juce::MidiFile out (in);
    out.clear();   // keeps the time format

    for (int t = 0; t < in.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence track (*in.getTrack (t));
        track.updateMatchedPairs();

        struct Item { double time; int order; juce::MidiMessage message; };
        std::vector<Item> items;
        std::map<int, std::vector<juce::MidiMessage>> lanes;     // stepped values
        auto add = [&items] (double time, int order, juce::MidiMessage m)
        {
            m.setTimeStamp (time);
            items.push_back ({ time, order, m });
        };

        for (auto* e : track)
        {
            const auto& m = e->message;
            const double time = m.getTimeStamp();

            if (m.isNoteOn())
            {
                double end = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() : total;
                end = sustainedEnd (m.getChannel(), m.getNoteNumber(), time, end);
                if (end <= time) end = time + 1.0;
                const auto offVelocity = e->noteOffObject != nullptr ? e->noteOffObject->message.getVelocity()
                                                                     : (juce::uint8) 0;
                add (juce::jmax (0.0, total - end), 3,
                     juce::MidiMessage::noteOn (m.getChannel(), m.getNoteNumber(), m.getVelocity()));
                add (total - time, 0,
                     juce::MidiMessage::noteOff (m.getChannel(), m.getNoteNumber(), offVelocity));
            }
            else if (m.isNoteOff() || m.isEndOfTrackMetaEvent()) {}
            else if (m.isController())
            {
                const int cc = m.getControllerNumber();
                if (cc == 64) continue;
                if (cc == 0 || cc == 6 || cc == 32 || cc == 38 || (cc >= 96 && cc <= 101))
                    add (0.0, 1, m);            // bank / RPN setup must stay in order at the start
                else
                    lanes[1000 + m.getChannel() * 128 + cc].push_back (m);
            }
            else if (m.isPitchWheel())       lanes[4000 + m.getChannel()].push_back (m);
            else if (m.isChannelPressure())  lanes[5000 + m.getChannel()].push_back (m);
            else if (m.isAftertouch())       lanes[6000 + m.getChannel() * 128 + m.getNoteNumber()].push_back (m);
            else if (m.isTempoMetaEvent())   lanes[1].push_back (m);
            else if (m.isTimeSignatureMetaEvent()) lanes[2].push_back (m);
            else if (m.isKeySignatureMetaEvent())  lanes[3].push_back (m);
            else                             add (0.0, 1, m);   // program, names, sysex
        }

        // A value that held from t[i] to t[i+1] now starts at total - t[i+1]
        for (const auto& [key, lane] : lanes)
        {
            for (size_t i = 0; i < lane.size(); ++i)
            {
                const double next = i + 1 < lane.size() ? lane[i + 1].getTimeStamp() : total;
                add (total - next, 2, lane[i]);
            }
            const double firstTime = lane.front().getTimeStamp();
            if (firstTime > 0.0 && key >= 4000 && key < 5000)
                add (total - firstTime, 2, juce::MidiMessage::pitchWheel (lane.front().getChannel(), 8192));
            if (firstTime > 0.0 && key == 1)
                add (total - firstTime, 2, juce::MidiMessage::tempoMetaEvent (500000));
        }
        add (total, 4, juce::MidiMessage::endOfTrack());

        std::stable_sort (items.begin(), items.end(), [] (const Item& a, const Item& b)
        {
            return a.time != b.time ? a.time < b.time : a.order < b.order;
        });

        juce::MidiMessageSequence result;
        for (const auto& item : items)
            result.addEvent (item.message);
        result.updateMatchedPairs();
        out.addTrack (result);
    }
    return out;
}

std::shared_ptr<AudioData> MidiEngine::preview (const juce::MidiFile& source)
{
    juce::MidiFile midi (source);
    midi.convertTimestampTicksToSeconds();

    auto data = std::make_shared<AudioData>();
    data->sampleRate = 22050.0;
    double length = 0.1;

    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence track (*midi.getTrack (t));
        track.updateMatchedPairs();
        for (auto* e : track)
        {
            length = juce::jmax (length, e->message.getTimeStamp());
            if (e->message.isNoteOn() && e->noteOffObject != nullptr)
                data->notes.push_back ({ e->message.getTimeStamp(),
                                         e->noteOffObject->message.getTimeStamp(),
                                         e->message.getNoteNumber() });
        }
    }

    const double rate = data->sampleRate;
    const int samples = (int) (juce::jmin (length, 600.0) * rate) + 1;
    data->samples.setSize (1, samples);
    data->samples.clear();
    float* out = data->samples.getWritePointer (0);

    for (const auto& n : data->notes)
    {
        const int a = juce::jlimit (0, samples, (int) (n.start * rate));
        const int b = juce::jlimit (0, samples, (int) (n.end * rate));
        const double step = juce::MathConstants<double>::twoPi
                            * juce::MidiMessage::getMidiNoteInHertz (n.pitch) / rate;
        for (int i = a; i < b; ++i)
        {
            const float env = juce::jmin (1.0f, (float) juce::jmin (i - a, b - i) / 110.0f);
            out[i] += 0.12f * env * (float) std::sin (step * (i - a));
        }
    }
    for (int i = 0; i < samples; ++i)
        out[i] = juce::jlimit (-1.0f, 1.0f, out[i]);
    return data;
}
