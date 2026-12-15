#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <functional>
#include <memory>

// Serialisable description + state of a hosted plugin. Kept even when the
// plugin cannot be loaded (missing file) so that saving the project again
// does not lose the user's choice.
struct PluginState
{
    juce::String descriptionXml;
    juce::String stateBase64;
    bool bypassed = false;

    [[nodiscard]] bool isEmpty() const noexcept
    {
        return descriptionXml.isEmpty();
    }

    [[nodiscard]] juce::var toVar() const;
    [[nodiscard]] static PluginState fromVar(const juce::var& data);
    // Identity + state hash, for the "unsaved changes" check.
    [[nodiscard]] juce::String fingerprint() const;
};

class PluginHost;

// One plugin position on a track: an instrument (receives MIDI, replaces the
// built-in synth) or an insert effect (processes the track audio).
//
// load/clear/capture/editor calls belong to the message thread. process() and
// the note methods are audio-thread safe: they never block (a contended lock
// simply skips the plugin for that block).
class PluginSlot final
{
public:
    enum class Role
    {
        instrument,
        effect
    };

    explicit PluginSlot(Role slotRole);
    ~PluginSlot();

    void prepare(double sampleRate, int maxBlockSize);

    // Instrument: replaces the buffer content. Effect: processes in place.
    // extraMidi (instrument only): events with positions relative to
    // startSample, e.g. a sequenced MIDI clip.
    void process(
        juce::AudioBuffer<float>& buffer,
        int startSample,
        int numSamples,
        const juce::MidiBuffer* extraMidi = nullptr
    ) noexcept;

    void noteOn(int midiNote, float velocity) noexcept;
    void noteOff(int midiNote) noexcept;
    void allNotesOff() noexcept;

    [[nodiscard]] bool isLoaded() const noexcept;
    // Loaded and not bypassed: the plugin currently shapes the sound.
    [[nodiscard]] bool isActive() const noexcept;
    [[nodiscard]] bool isBypassed() const noexcept;
    void setBypassed(bool shouldBypass);

    // Message thread only below.
    [[nodiscard]] juce::String getDisplayName() const;
    [[nodiscard]] juce::String getIdentifier() const;

    juce::Result load(
        PluginHost& host,
        const juce::PluginDescription& description
    );
    juce::Result restore(PluginHost& host, const PluginState& state);
    void clear();

    // Takes the live plugin (and its editor-less state) from another slot.
    void adoptFrom(PluginSlot& other);

    [[nodiscard]] PluginState captureState() const;

    void showEditor(const juce::String& windowTitle);
    void closeEditor();

private:
    class EditorWindow;

    void install(std::unique_ptr<juce::AudioPluginInstance> instance);
    void configureLayout(juce::AudioPluginInstance& instance) const;

    const Role role;

    mutable juce::SpinLock lock;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> scratch;
    juce::MidiBuffer midiScratch;
    juce::MidiMessageCollector midiCollector;
    double sampleRate = 44100.0;
    int maxBlock = 1024;

    std::atomic<bool> loaded { false };
    std::atomic<bool> bypassed { false };

    // Message thread only.
    PluginState lastKnownState;
    std::unique_ptr<EditorWindow> editorWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginSlot)
};

// Plugin format manager + the list of plugins found on this machine.
class PluginHost final
{
public:
    PluginHost();
    ~PluginHost();

    void startScan();
    [[nodiscard]] bool isScanning() const noexcept;

    // Called on the message thread when a scan completes.
    std::function<void()> onScanFinished;

    [[nodiscard]] juce::Array<juce::PluginDescription> getInstruments() const;
    [[nodiscard]] juce::Array<juce::PluginDescription> getEffects() const;
    [[nodiscard]] int getPluginCount() const;

    [[nodiscard]] bool findDescription(
        const PluginState& state,
        juce::PluginDescription& description
    ) const;

    // Message thread only.
    std::unique_ptr<juce::AudioPluginInstance> createInstance(
        const juce::PluginDescription& description,
        double sampleRate,
        int blockSize,
        juce::String& error
    );

    void setAudioConfig(double newSampleRate, int newBlockSize) noexcept;
    [[nodiscard]] double getSampleRate() const noexcept;
    [[nodiscard]] int getBlockSize() const noexcept;

private:
    class ScanThread;

    [[nodiscard]] juce::File getListFile() const;
    [[nodiscard]] juce::File getDeadMansPedalFile() const;
    void loadList();
    void saveList() const;

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    std::unique_ptr<ScanThread> scanThread;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);

    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<int> blockSize { 1024 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginHost)
};
