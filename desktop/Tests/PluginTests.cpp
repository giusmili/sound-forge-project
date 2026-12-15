// VST3 hosting tests. The synthetic part always runs; the part that loads
// real plugins runs against whatever VST3 is installed and is skipped if none.
#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <cstdio>

#include "AppServices.h"
#include "PluginHost.h"

namespace
{
int failures = 0;

void check(const bool condition, const char* name)
{
    std::printf("%s: %s\n", condition ? "PASS" : "FAIL", name);

    if (! condition)
        ++failures;
}

float peakOf(const juce::AudioBuffer<float>& buffer)
{
    return buffer.getMagnitude(0, buffer.getNumSamples());
}

void testState()
{
    PluginState state;
    check(state.isEmpty(), "empty state");

    state.descriptionXml = "<PLUGIN name=\"x\"/>";
    state.stateBase64 = "abc";
    state.bypassed = true;

    const auto copy = PluginState::fromVar(state.toVar());
    check(copy.descriptionXml == state.descriptionXml
              && copy.stateBase64 == state.stateBase64
              && copy.bypassed,
          "state var round trip");
    check(PluginState::fromVar(juce::var()).isEmpty(), "missing state is empty");
    check(state.fingerprint() != PluginState().fingerprint(), "fingerprint differs");
}

void testEmptySlots()
{
    PluginSlot effect(PluginSlot::Role::effect);
    effect.prepare(44100.0, 512);

    juce::AudioBuffer<float> buffer(2, 256);

    for (int i = 0; i < 256; ++i)
    {
        buffer.setSample(0, i, 0.25f);
        buffer.setSample(1, i, -0.25f);
    }

    effect.process(buffer, 0, 256);
    check(buffer.getSample(0, 10) == 0.25f && buffer.getSample(1, 10) == -0.25f,
          "empty effect slot is transparent");

    PluginSlot instrument(PluginSlot::Role::instrument);
    instrument.prepare(44100.0, 512);
    instrument.noteOn(60, 1.0f);
    check(! instrument.isLoaded() && ! instrument.isActive(), "empty instrument inactive");
}

void testRealPlugins()
{
    PluginHost host;
    host.setAudioConfig(44100.0, 512);
    host.startScan();

    while (host.isScanning())
        juce::Thread::sleep(100);

    std::printf("INFO: %d plugin(s) found\n", host.getPluginCount());

    const auto instruments = host.getInstruments();
    const auto effects = host.getEffects();

    if (effects.isEmpty() && instruments.isEmpty())
    {
        std::printf("SKIP: no VST3 installed\n");
        return;
    }

    if (! instruments.isEmpty())
    {
        const auto& description = instruments.getReference(0);
        std::printf("INFO: instrument %s\n", description.name.toRawUTF8());

        PluginSlot slot(PluginSlot::Role::instrument);
        slot.prepare(44100.0, 512);
        const auto result = slot.load(host, description);
        check(result.wasOk(), "instrument loads");

        if (result.wasOk())
        {
            check(slot.isActive(), "instrument active after load");

            slot.noteOn(60, 1.0f);
            float peak = 0.0f;

            for (int block = 0; block < 200; ++block)
            {
                juce::AudioBuffer<float> buffer(2, 512);
                buffer.clear();
                slot.process(buffer, 0, 512);
                peak = juce::jmax(peak, peakOf(buffer));
                juce::Thread::sleep(2);
            }

            std::printf("INFO: instrument peak %.4f\n", peak);
            check(std::isfinite(peak), "instrument output finite");

            const auto saved = slot.captureState();
            check(! saved.isEmpty() && saved.stateBase64.isNotEmpty(), "instrument state captured");

            PluginSlot second(PluginSlot::Role::instrument);
            second.prepare(44100.0, 512);
            check(second.restore(host, saved).wasOk(), "instrument state restores");
            check(second.getIdentifier() == slot.getIdentifier(), "restored identity matches");

            PluginSlot third(PluginSlot::Role::instrument);
            third.adoptFrom(second);
            check(third.isLoaded() && ! second.isLoaded(), "adoptFrom moves the instance");

            slot.clear();
            check(! slot.isLoaded(), "clear unloads");
        }
    }

    if (! effects.isEmpty())
    {
        const auto& description = effects.getReference(0);
        std::printf("INFO: effect %s\n", description.name.toRawUTF8());

        PluginSlot slot(PluginSlot::Role::effect);
        slot.prepare(44100.0, 512);
        const auto result = slot.load(host, description);
        check(result.wasOk(), "effect loads");

        if (result.wasOk())
        {
            juce::AudioBuffer<float> buffer(2, 512);
            bool finite = true;

            for (int block = 0; block < 50; ++block)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const auto sample = 0.3f * std::sin(0.05f * static_cast<float>(i + block * 512));
                    buffer.setSample(0, i, sample);
                    buffer.setSample(1, i, sample);
                }

                slot.process(buffer, 0, 512);
                finite = finite && std::isfinite(peakOf(buffer));
            }

            check(finite, "effect output finite");
            slot.setBypassed(true);
            check(! slot.isActive(), "bypass deactivates");
        }
    }
}
} // namespace

int main()
{
    const juce::ScopedJuceInitialiser_GUI juce;
    AppServices::initialise(
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("sonoforge-plugin-tests")
    );

    testState();
    testEmptySlots();
    testRealPlugins();

    std::printf(failures == 0 ? "ALL PLUGIN TESTS PASSED\n" : "%d PLUGIN TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
