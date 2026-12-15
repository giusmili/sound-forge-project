#include "MidiClip.h"
#include <cmath>
#include <map>

#include <juce_audio_basics/juce_audio_basics.h>

namespace
{
// 9600 ticks per quarter at 120 bpm: 19200 ticks per second (0.05 ms).
constexpr int ticksPerQuarter = 9600;
constexpr double ticksPerSecond = 19200.0;

bool isPlayable(const juce::MidiMessage& message)
{
    return message.isNoteOnOrOff()
        || message.isController()
        || message.isPitchWheel()
        || message.isProgramChange()
        || message.isChannelPressure()
        || message.isAftertouch();
}

// Plain note/control events of one channel, forced to channel 1 so that the
// synth and plugins (which listen on channel 1) always receive them.
void addPlayable(
    juce::MidiMessageSequence& target,
    const juce::MidiMessage& message
)
{
    auto copy = message;
    copy.setChannel(1);
    target.addEvent(copy);
}
} // namespace

void MidiClip::finalise()
{
    sequence.sort();
    sequence.updateMatchedPairs();

    noteCount = 0;
    lowestNote = 127;
    highestNote = 0;
    double end = 0.0;

    for (int index = 0; index < sequence.getNumEvents(); ++index)
    {
        const auto& message = sequence.getEventPointer(index)->message;
        end = juce::jmax(end, message.getTimeStamp());

        if (message.isNoteOn())
        {
            ++noteCount;
            lowestNote = juce::jmin(lowestNote, message.getNoteNumber());
            highestNote = juce::jmax(highestNote, message.getNoteNumber());
        }
    }

    if (noteCount == 0)
    {
        lowestNote = 60;
        highestNote = 60;
    }

    lengthSeconds = end;
}

juce::String MidiClip::toBase64() const
{
    juce::MidiMessageSequence track;
    track.addEvent(juce::MidiMessage::tempoMetaEvent(500000));

    for (int index = 0; index < sequence.getNumEvents(); ++index)
    {
        auto message = sequence.getEventPointer(index)->message;
        message.setTimeStamp(std::round(message.getTimeStamp() * ticksPerSecond));
        track.addEvent(message);
    }

    track.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote(ticksPerQuarter);
    file.addTrack(track);

    juce::MemoryOutputStream stream;
    file.writeTo(stream);

    return stream.getMemoryBlock().toBase64Encoding();
}

std::shared_ptr<const MidiClip> MidiClip::fromBase64(
    const juce::String& data,
    const juce::String& clipName,
    const double clipOffsetSeconds
)
{
    juce::MemoryBlock block;

    if (! block.fromBase64Encoding(data))
        return nullptr;

    juce::MemoryInputStream stream(block, false);
    juce::MidiFile file;

    if (! file.readFrom(stream) || file.getNumTracks() < 1)
        return nullptr;

    file.convertTimestampTicksToSeconds();

    auto clip = std::make_shared<MidiClip>();
    clip->name = clipName;
    clip->offsetSeconds = juce::jmax(0.0, clipOffsetSeconds);

    for (int track = 0; track < file.getNumTracks(); ++track)
    {
        const auto* source = file.getTrack(track);

        for (int index = 0; index < source->getNumEvents(); ++index)
        {
            const auto& message = source->getEventPointer(index)->message;

            if (isPlayable(message))
                clip->sequence.addEvent(message);
        }
    }

    clip->finalise();
    return clip;
}

juce::Result MidiClip::importFile(
    const juce::File& file,
    std::vector<std::shared_ptr<const MidiClip>>& clips,
    const double offsetSeconds
)
{
    clips.clear();

    juce::FileInputStream stream(file);

    if (! stream.openedOk())
        return juce::Result::fail("Impossible d'ouvrir le fichier MIDI.");

    juce::MidiFile midi;

    if (! midi.readFrom(stream) || midi.getNumTracks() < 1)
        return juce::Result::fail("Fichier MIDI invalide ou vide.");

    if (midi.getTimeFormat() <= 0)
    {
        return juce::Result::fail(
            "Les fichiers MIDI en temps SMPTE ne sont pas pris en charge."
        );
    }

    // Uses the tempo map found in the tracks to turn ticks into seconds.
    midi.convertTimestampTicksToSeconds();

    const auto baseName = file.getFileNameWithoutExtension();

    for (int trackIndex = 0; trackIndex < midi.getNumTracks(); ++trackIndex)
    {
        const auto* track = midi.getTrack(trackIndex);

        juce::String trackName;
        std::map<int, juce::MidiMessageSequence> byChannel;

        for (int index = 0; index < track->getNumEvents(); ++index)
        {
            const auto& message = track->getEventPointer(index)->message;

            if (message.isTrackNameEvent() && trackName.isEmpty())
                trackName = message.getTextFromTextMetaEvent().trim();

            if (! isPlayable(message))
                continue;

            addPlayable(byChannel[message.getChannel()], message);
        }

        // Notes decide whether a part is worth a track: a conductor track
        // with only controllers is dropped.
        std::vector<std::pair<int, juce::MidiMessageSequence*>> parts;

        for (auto& entry : byChannel)
        {
            bool hasNotes = false;

            for (int index = 0; index < entry.second.getNumEvents(); ++index)
                hasNotes = hasNotes || entry.second.getEventPointer(index)->message.isNoteOn();

            if (hasNotes)
                parts.emplace_back(entry.first, &entry.second);
        }

        for (const auto& [channel, sequence] : parts)
        {
            auto clip = std::make_shared<MidiClip>();
            clip->offsetSeconds = juce::jmax(0.0, offsetSeconds);
            clip->sequence = *sequence;

            juce::String name = trackName.isNotEmpty() ? trackName : baseName;

            if (parts.size() > 1)
                name << " (canal " << channel << ")";

            clip->name = name;
            clip->finalise();
            clips.push_back(std::move(clip));
        }
    }

    if (clips.empty())
        return juce::Result::fail("Ce fichier MIDI ne contient aucune note.");

    return juce::Result::ok();
}
