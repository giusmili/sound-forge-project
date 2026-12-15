#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "MidiClip.h"
#include "PluginHost.h"
#include "TrackEffects.h"

class MidiInstrumentTrack final : public juce::AudioSource
{
public:
    explicit MidiInstrumentTrack(juce::String trackName);
    ~MidiInstrumentTrack() override = default;

    void prepareToPlay(
        int samplesPerBlockExpected,
        double sampleRate
    ) override;

    void releaseResources() override;

    void getNextAudioBlock(
        const juce::AudioSourceChannelInfo& bufferToFill
    ) override;

    // Called by the engine before every block with the project transport.
    void syncToProjectPosition(double projectPositionSeconds, bool projectPlaying);

    // The MIDI clip played by this track (null when the track is empty).
    void setClip(std::shared_ptr<const MidiClip> newClip);
    [[nodiscard]] std::shared_ptr<const MidiClip> getClip() const;
    [[nodiscard]] double getProjectEndSeconds() const;

    void noteOn(int midiNote, float velocity);
    void noteOff(int midiNote);
    void allNotesOff();

    void setGain(float newGain);
    void setMuted(bool shouldBeMuted);

    [[nodiscard]] float getGain() const noexcept;
    [[nodiscard]] float getPeakLevel() const noexcept;
    [[nodiscard]] bool isMuted() const noexcept;
    [[nodiscard]] const juce::String& getName() const noexcept;
    [[nodiscard]] int getInstrumentId() const noexcept;

    [[nodiscard]] TrackEffects& getEffects() noexcept;
    [[nodiscard]] const TrackEffects& getEffects() const noexcept;

    // VST3 instrument (replaces the built-in synth) and VST3 insert effect.
    [[nodiscard]] PluginSlot& getInstrumentPlugin() noexcept;
    [[nodiscard]] PluginSlot& getInsertPlugin() noexcept;

private:
    class BasicSynthSound final
        : public juce::SynthesiserSound
    {
    public:
        bool appliesToNote(int) override
        {
            return true;
        }

        bool appliesToChannel(int) override
        {
            return true;
        }
    };

    class BasicSynthVoice final
        : public juce::SynthesiserVoice
    {
    public:
        bool canPlaySound(
            juce::SynthesiserSound* sound
        ) override;

        void startNote(
            int midiNoteNumber,
            float velocity,
            juce::SynthesiserSound*,
            int
        ) override;

        void stopNote(
            float velocity,
            bool allowTailOff
        ) override;

        void pitchWheelMoved(int) override {}
        void controllerMoved(int, int) override {}

        void renderNextBlock(
            juce::AudioBuffer<float>& outputBuffer,
            int startSample,
            int numSamples
        ) override;

    private:
        double currentAngle = 0.0;
        double angleDelta = 0.0;
        float level = 0.0f;
        float tailOff = 0.0f;
    };

    void collectSequenceEvents(int numSamples);
    void releaseSequenceNotes();

    juce::String name;
    juce::Synthesiser synthesiser;
    juce::MidiBuffer emptyMidiBuffer;

    mutable juce::SpinLock clipLock;
    std::shared_ptr<const MidiClip> clip;

    // Audio thread only.
    std::shared_ptr<const MidiClip> activeClip;
    juce::MidiBuffer sequenceMidi;
    juce::MidiBuffer synthMidi;
    int nextEvent = 0;
    double expectedPosition = -1.0;
    bool sequenceWasPlaying = false;
    double renderSampleRate = 44100.0;

    std::atomic<double> syncedPosition { 0.0 };
    std::atomic<bool> syncedPlaying { false };
    TrackEffects effects;
    PluginSlot instrumentPlugin { PluginSlot::Role::instrument };
    PluginSlot insertPlugin { PluginSlot::Role::effect };
    bool effectsSilenced = false;

    std::atomic<float> gain { 0.8f };
    std::atomic<float> peakLevel { 0.0f };
    std::atomic<bool> muted { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        MidiInstrumentTrack
    )
};
