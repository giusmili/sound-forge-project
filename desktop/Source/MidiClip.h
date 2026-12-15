#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <map>
#include <memory>
#include <vector>

// A block of MIDI events on a MIDI track. Immutable once published: the audio
// thread reads it through a shared_ptr while the UI may replace it.
//
// Event times are in seconds from the start of the clip. Imported tempo maps
// are baked into seconds, so the clip keeps the timing of the original file
// whatever the project BPM is.
struct MidiClip
{
    juce::String name;
    double offsetSeconds = 0.0;
    double lengthSeconds = 0.0;
    juce::MidiMessageSequence sequence;
    int noteCount = 0;
    int lowestNote = 127;
    int highestNote = 0;

    // Sorts, pairs notes and computes the statistics above.
    void finalise();

    [[nodiscard]] double getEndSeconds() const noexcept
    {
        return offsetSeconds + lengthSeconds;
    }

    // Standard MIDI file bytes (fixed 120 bpm, high resolution) for project
    // files; fromBase64 is the exact counterpart.
    [[nodiscard]] juce::String toBase64() const;
    [[nodiscard]] static std::shared_ptr<const MidiClip> fromBase64(
        const juce::String& data,
        const juce::String& clipName,
        double clipOffsetSeconds
    );

    // Reads a .mid file. Returns one clip per musical part: one per file track
    // holding notes, or one per channel when a single track mixes channels.
    [[nodiscard]] static juce::Result importFile(
        const juce::File& file,
        std::vector<std::shared_ptr<const MidiClip>>& clips,
        double offsetSeconds
    );
};
