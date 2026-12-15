// MIDI import and sequenced playback: file -> clips -> project round trip ->
// audio out of the built-in synth, driven like the engine drives it.
#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <cstdio>

#include "AppServices.h"
#include "MidiClip.h"
#include "MidiInstrumentTrack.h"

namespace
{
int failures = 0;

void check(const bool condition, const char* name)
{
    std::printf("%s: %s\n", condition ? "PASS" : "FAIL", name);

    if (! condition)
        ++failures;
}

// Format 1: tempo track (120 bpm, then 60 bpm after 4 beats) + two parts.
juce::File writeTestFile()
{
    constexpr int ppq = 480;
    juce::MidiFile file;
    file.setTicksPerQuarterNote(ppq);

    juce::MidiMessageSequence tempo;
    tempo.addEvent(juce::MidiMessage::tempoMetaEvent(500000), 0);
    tempo.addEvent(juce::MidiMessage::tempoMetaEvent(1000000), 4 * ppq);
    file.addTrack(tempo);

    juce::MidiMessageSequence lead;
    lead.addEvent(juce::MidiMessage::textMetaEvent(3, "Lead"), 0);
    // Beat 0: C4, one beat long -> 0.0s..0.5s at 120 bpm.
    lead.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
    lead.addEvent(juce::MidiMessage::noteOff(1, 60), ppq);
    // Beat 4 (2.0s): E4, one beat long at 60 bpm -> 2.0s..3.0s.
    lead.addEvent(juce::MidiMessage::noteOn(1, 64, 0.8f), 4 * ppq);
    lead.addEvent(juce::MidiMessage::noteOff(1, 64), 5 * ppq);
    lead.updateMatchedPairs();
    file.addTrack(lead);

    juce::MidiMessageSequence mixed; // two channels in one track
    mixed.addEvent(juce::MidiMessage::noteOn(1, 40, 0.7f), 0);
    mixed.addEvent(juce::MidiMessage::noteOff(1, 40), ppq);
    mixed.addEvent(juce::MidiMessage::noteOn(10, 36, 0.9f), 0);
    mixed.addEvent(juce::MidiMessage::noteOff(10, 36), ppq / 2);
    mixed.updateMatchedPairs();
    file.addTrack(mixed);

    const auto target = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile("sonoforge-midi-test.mid");
    target.deleteFile();
    juce::FileOutputStream stream(target);
    file.writeTo(stream);
    return target;
}

float renderPeak(MidiInstrumentTrack& track, const double position, const bool playing, const int blocks)
{
    juce::AudioBuffer<float> buffer(2, 512);
    float peak = 0.0f;

    for (int block = 0; block < blocks; ++block)
    {
        track.syncToProjectPosition(position + block * 512.0 / 44100.0, playing);
        buffer.clear();
        juce::AudioSourceChannelInfo info(&buffer, 0, 512);
        track.getNextAudioBlock(info);
        peak = juce::jmax(peak, buffer.getMagnitude(0, 512));
    }

    return peak;
}
} // namespace

int main()
{
    const juce::ScopedJuceInitialiser_GUI juce;
    AppServices::initialise(
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("sonoforge-midi-tests")
    );

    const auto path = writeTestFile();
    std::vector<std::shared_ptr<const MidiClip>> clips;
    const auto result = MidiClip::importFile(path, clips, 1.5);

    check(result.wasOk(), "file imports");
    check(clips.size() == 3, "three parts: lead + two channels");

    if (clips.size() == 3)
    {
        const auto& lead = *clips[0];
        check(lead.name == "Lead", "track name kept");
        check(lead.noteCount == 2, "lead has two notes");
        check(lead.offsetSeconds == 1.5, "clip starts at playhead");
        check(std::abs(lead.lengthSeconds - 3.0) < 0.01, "tempo change baked into seconds (3.0 s)");

        const auto* secondOn = lead.sequence.getEventPointer(lead.sequence.getNextIndexAtTime(1.9));
        check(std::abs(secondOn->message.getTimeStamp() - 2.0) < 0.01, "second note at 2.0 s");

        check(clips[1]->noteCount == 1 && clips[2]->noteCount == 1, "channels split");

        // Project round trip.
        const auto restored = MidiClip::fromBase64(lead.toBase64(), lead.name, lead.offsetSeconds);
        check(restored != nullptr && restored->noteCount == 2, "base64 round trip");
        check(restored != nullptr && std::abs(restored->lengthSeconds - lead.lengthSeconds) < 0.001,
              "round trip keeps timing");
        check(MidiClip::fromBase64("not base64 !!", "x", 0.0) == nullptr, "garbage rejected");

        // Playback through the built-in synth.
        MidiInstrumentTrack track("test");
        track.prepareToPlay(512, 44100.0);
        track.setClip(clips[0]);
        check(std::abs(track.getProjectEndSeconds() - 4.5) < 0.01, "project end = offset + length");

        check(renderPeak(track, 0.0, true, 40) == 0.0f, "silent before the clip starts");
        check(renderPeak(track, 1.5, true, 40) > 0.01f, "first note sounds at clip start");
        check(renderPeak(track, 1.5, false, 20) < 1.0f, "stopped transport");
        // After the transport stops, notes are released and the tail dies out.
        check(renderPeak(track, 1.5, false, 400) < 0.001f, "silence once stopped");
        check(renderPeak(track, 3.45, true, 40) > 0.01f, "seek just before second note: it sounds");

        track.setClip(nullptr);
        renderPeak(track, 3.45, true, 400); // let the released note die out
        check(renderPeak(track, 3.45, true, 100) < 0.001f, "removing the clip silences the track");
    }

    std::printf(failures == 0 ? "ALL MIDI TESTS PASSED\n" : "%d MIDI TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
