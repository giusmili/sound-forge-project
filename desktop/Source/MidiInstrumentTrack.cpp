#include "MidiInstrumentTrack.h"

#include <cmath>

MidiInstrumentTrack::MidiInstrumentTrack(
    juce::String trackName
)
    : name(std::move(trackName))
{
    for (int index = 0; index < 8; ++index)
        synthesiser.addVoice(new BasicSynthVoice());

    synthesiser.addSound(new BasicSynthSound());
}

void MidiInstrumentTrack::prepareToPlay(
    const int samplesPerBlockExpected,
    const double sampleRate
)
{
    const auto blockSize = juce::jmax(512, samplesPerBlockExpected);
    instrumentPlugin.prepare(sampleRate, blockSize);
    insertPlugin.prepare(sampleRate, blockSize);

    synthesiser.setCurrentPlaybackSampleRate(
        sampleRate
    );
    effects.prepare(sampleRate);
}

void MidiInstrumentTrack::releaseResources()
{
    allNotesOff();
}

void MidiInstrumentTrack::getNextAudioBlock(
    const juce::AudioSourceChannelInfo& bufferToFill
)
{
    if (bufferToFill.buffer == nullptr)
        return;

    // Synthesiser adds samples, but MixerAudioSource expects each input to
    // replace its buffer. Clear it to avoid replaying another track's samples.
    bufferToFill.clearActiveBufferRegion();

    if (muted.load())
    {
        peakLevel.store(0.0f);

        if (! effectsSilenced)
        {
            effects.reset();
            effectsSilenced = true;
        }

        return;
    }

    effectsSilenced = false;

    if (instrumentPlugin.isActive())
    {
        instrumentPlugin.process(
            *bufferToFill.buffer,
            bufferToFill.startSample,
            bufferToFill.numSamples
        );
    }
    else
    {
        synthesiser.renderNextBlock(
            *bufferToFill.buffer,
            emptyMidiBuffer,
            bufferToFill.startSample,
            bufferToFill.numSamples
        );
    }

    // Inserts run before the fader, on the synth output.
    effects.process(
        *bufferToFill.buffer,
        bufferToFill.startSample,
        bufferToFill.numSamples
    );

    insertPlugin.process(
        *bufferToFill.buffer,
        bufferToFill.startSample,
        bufferToFill.numSamples
    );

    bufferToFill.buffer->applyGain(
        bufferToFill.startSample,
        bufferToFill.numSamples,
        juce::jlimit(0.0f, 1.5f, gain.load())
    );

    float peak = 0.0f;

    for (int channel = 0;
         channel < bufferToFill.buffer->getNumChannels();
         ++channel)
    {
        peak = juce::jmax(
            peak,
            bufferToFill.buffer->getMagnitude(
                channel,
                bufferToFill.startSample,
                bufferToFill.numSamples
            )
        );
    }

    peakLevel.store(
        juce::jlimit(0.0f, 1.5f, peak)
    );
}

void MidiInstrumentTrack::noteOn(
    const int midiNote,
    const float velocity
)
{
    instrumentPlugin.noteOn(midiNote, velocity);

    synthesiser.noteOn(
        1,
        juce::jlimit(0, 127, midiNote),
        juce::jlimit(0.0f, 1.0f, velocity)
    );
}

void MidiInstrumentTrack::noteOff(
    const int midiNote
)
{
    instrumentPlugin.noteOff(midiNote);

    synthesiser.noteOff(
        1,
        juce::jlimit(0, 127, midiNote),
        0.0f,
        true
    );
}

void MidiInstrumentTrack::allNotesOff()
{
    instrumentPlugin.allNotesOff();

    synthesiser.allNotesOff(
        1,
        true
    );
}

void MidiInstrumentTrack::setGain(
    const float newGain
)
{
    gain.store(
        juce::jlimit(0.0f, 1.5f, newGain)
    );
}

void MidiInstrumentTrack::setMuted(
    const bool shouldBeMuted
)
{
    muted.store(shouldBeMuted);

    if (shouldBeMuted)
        allNotesOff();
}

float MidiInstrumentTrack::getGain() const noexcept
{
    return gain.load();
}

float MidiInstrumentTrack::getPeakLevel() const noexcept
{
    return peakLevel.load();
}

bool MidiInstrumentTrack::isMuted() const noexcept
{
    return muted.load();
}

const juce::String&
MidiInstrumentTrack::getName() const noexcept
{
    return name;
}

int MidiInstrumentTrack::getInstrumentId() const noexcept
{
    return 1;
}

TrackEffects& MidiInstrumentTrack::getEffects() noexcept
{
    return effects;
}

const TrackEffects& MidiInstrumentTrack::getEffects() const noexcept
{
    return effects;
}

PluginSlot& MidiInstrumentTrack::getInstrumentPlugin() noexcept
{
    return instrumentPlugin;
}

PluginSlot& MidiInstrumentTrack::getInsertPlugin() noexcept
{
    return insertPlugin;
}

bool MidiInstrumentTrack::BasicSynthVoice::canPlaySound(
    juce::SynthesiserSound* sound
)
{
    return dynamic_cast<BasicSynthSound*>(sound)
        != nullptr;
}

void MidiInstrumentTrack::BasicSynthVoice::startNote(
    const int midiNoteNumber,
    const float velocity,
    juce::SynthesiserSound*,
    const int
)
{
    currentAngle = 0.0;
    level = velocity * 0.18f;
    tailOff = 0.0f;

    const auto cyclesPerSecond =
        juce::MidiMessage::getMidiNoteInHertz(
            midiNoteNumber
        );

    const auto cyclesPerSample =
        cyclesPerSecond / getSampleRate();

    angleDelta =
        cyclesPerSample
        * juce::MathConstants<double>::twoPi;
}

void MidiInstrumentTrack::BasicSynthVoice::stopNote(
    const float,
    const bool allowTailOff
)
{
    if (allowTailOff)
    {
        if (tailOff == 0.0f)
            tailOff = 1.0f;
    }
    else
    {
        clearCurrentNote();
        angleDelta = 0.0;
    }
}

void MidiInstrumentTrack::BasicSynthVoice::renderNextBlock(
    juce::AudioBuffer<float>& outputBuffer,
    int startSample,
    int numSamples
)
{
    if (angleDelta == 0.0)
        return;

    while (--numSamples >= 0)
    {
        auto currentSample =
            static_cast<float>(
                std::sin(currentAngle)
            )
            * level;

        if (tailOff > 0.0f)
            currentSample *= tailOff;

        for (int channel = 0;
             channel < outputBuffer.getNumChannels();
             ++channel)
        {
            outputBuffer.addSample(
                channel,
                startSample,
                currentSample
            );
        }

        currentAngle += angleDelta;
        ++startSample;

        if (tailOff > 0.0f)
        {
            tailOff *= 0.99f;

            if (tailOff <= 0.005f)
            {
                clearCurrentNote();
                angleDelta = 0.0;
                break;
            }
        }
    }
}
