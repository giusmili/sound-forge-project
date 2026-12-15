#include "PluginHost.h"

#include "AppServices.h"

// ---------------------------------------------------------------------------
// PluginState
// ---------------------------------------------------------------------------

juce::var PluginState::toVar() const
{
    auto* object = new juce::DynamicObject();
    object->setProperty("description", descriptionXml);
    object->setProperty("state", stateBase64);
    object->setProperty("bypassed", bypassed);
    return juce::var(object);
}

PluginState PluginState::fromVar(const juce::var& data)
{
    PluginState state;

    if (const auto* object = data.getDynamicObject())
    {
        state.descriptionXml = object->getProperty("description").toString();
        state.stateBase64 = object->getProperty("state").toString();
        state.bypassed = static_cast<bool>(object->getProperty("bypassed"));
    }

    return state;
}

juce::String PluginState::fingerprint() const
{
    if (isEmpty())
        return "none";

    return juce::String(descriptionXml.hashCode64())
        + ":" + juce::String(stateBase64.hashCode64())
        + ":" + (bypassed ? "b" : "a");
}

// ---------------------------------------------------------------------------
// Editor window
// ---------------------------------------------------------------------------

class PluginSlot::EditorWindow final : public juce::DocumentWindow
{
public:
    EditorWindow(
        PluginSlot& owningSlot,
        juce::AudioProcessor& processor,
        const juce::String& title
    )
        : juce::DocumentWindow(
              title,
              juce::Colour(0xff15191f),
              juce::DocumentWindow::closeButton
                  | juce::DocumentWindow::minimiseButton
          ),
          slot(owningSlot)
    {
        setUsingNativeTitleBar(true);

        juce::AudioProcessorEditor* editor = nullptr;

        if (processor.hasEditor())
            editor = processor.createEditorAndMakeActive();

        if (editor == nullptr)
            editor = new juce::GenericAudioProcessorEditor(processor);

        setContentOwned(editor, true);
        setResizable(editor->isResizable(), false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        slot.closeEditor();
    }

private:
    PluginSlot& slot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorWindow)
};

// ---------------------------------------------------------------------------
// PluginSlot
// ---------------------------------------------------------------------------

PluginSlot::PluginSlot(const Role slotRole)
    : role(slotRole)
{
    midiCollector.reset(sampleRate);
    midiScratch.ensureSize(4096);
}

PluginSlot::~PluginSlot()
{
    closeEditor();

    std::unique_ptr<juce::AudioPluginInstance> old;

    {
        const juce::SpinLock::ScopedLockType scoped(lock);
        loaded.store(false);
        old = std::move(plugin);
    }
}

void PluginSlot::prepare(const double newSampleRate, const int maxBlockSize)
{
    if (newSampleRate <= 0.0 || maxBlockSize <= 0)
        return;

    const juce::SpinLock::ScopedLockType scoped(lock);

    sampleRate = newSampleRate;
    maxBlock = maxBlockSize;
    midiCollector.reset(newSampleRate);

    if (plugin != nullptr)
    {
        plugin->releaseResources();
        plugin->setRateAndBufferSizeDetails(sampleRate, maxBlock);
        plugin->prepareToPlay(sampleRate, maxBlock);

        scratch.setSize(
            juce::jmax(
                2,
                plugin->getTotalNumInputChannels(),
                plugin->getTotalNumOutputChannels()
            ),
            maxBlock,
            false,
            true,
            false
        );
    }
}

void PluginSlot::process(
    juce::AudioBuffer<float>& buffer,
    const int startSample,
    const int numSamples,
    const juce::MidiBuffer* extraMidi
) noexcept
{
    if (! loaded.load() || bypassed.load())
        return;

    const juce::SpinLock::ScopedTryLockType tryLock(lock);

    if (! tryLock.isLocked() || plugin == nullptr)
        return;

    const juce::ScopedNoDenormals noDenormals;

    const auto bufferChannels = buffer.getNumChannels();
    const auto scratchChannels = scratch.getNumChannels();
    const auto outputChannels = plugin->getTotalNumOutputChannels();

    if (bufferChannels <= 0 || scratchChannels <= 0)
        return;

    int done = 0;

    while (done < numSamples)
    {
        const auto count = juce::jmin(maxBlock, numSamples - done);

        juce::AudioBuffer<float> view(
            scratch.getArrayOfWritePointers(),
            scratchChannels,
            0,
            count
        );

        if (role == Role::effect)
        {
            for (int channel = 0; channel < scratchChannels; ++channel)
            {
                view.copyFrom(
                    channel,
                    0,
                    buffer,
                    juce::jmin(channel, bufferChannels - 1),
                    startSample + done,
                    count
                );
            }
        }
        else
        {
            view.clear();
        }

        midiScratch.clear();

        if (role == Role::instrument)
            midiCollector.removeNextBlockOfMessages(midiScratch, count);

        if (role == Role::instrument && extraMidi != nullptr)
            midiScratch.addEvents(*extraMidi, done, count, -done);

        plugin->processBlock(view, midiScratch);

        if (outputChannels > 0)
        {
            for (int channel = 0; channel < bufferChannels; ++channel)
            {
                buffer.copyFrom(
                    channel,
                    startSample + done,
                    view,
                    juce::jmin(channel, outputChannels - 1),
                    0,
                    count
                );
            }
        }

        done += count;
    }
}

void PluginSlot::noteOn(const int midiNote, const float velocity) noexcept
{
    if (! loaded.load())
        return;

    midiCollector.addMessageToQueue(
        juce::MidiMessage::noteOn(
            1,
            juce::jlimit(0, 127, midiNote),
            juce::jlimit(0.0f, 1.0f, velocity)
        ).withTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001)
    );
}

void PluginSlot::noteOff(const int midiNote) noexcept
{
    if (! loaded.load())
        return;

    midiCollector.addMessageToQueue(
        juce::MidiMessage::noteOff(1, juce::jlimit(0, 127, midiNote))
            .withTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001)
    );
}

void PluginSlot::allNotesOff() noexcept
{
    if (! loaded.load())
        return;

    midiCollector.addMessageToQueue(
        juce::MidiMessage::allNotesOff(1)
            .withTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001)
    );
}

bool PluginSlot::isLoaded() const noexcept
{
    return loaded.load();
}

bool PluginSlot::isActive() const noexcept
{
    return loaded.load() && ! bypassed.load();
}

bool PluginSlot::isBypassed() const noexcept
{
    return bypassed.load();
}

void PluginSlot::setBypassed(const bool shouldBypass)
{
    bypassed.store(shouldBypass);
    lastKnownState.bypassed = shouldBypass;

    if (shouldBypass)
        allNotesOff();
}

juce::String PluginSlot::getDisplayName() const
{
    if (lastKnownState.isEmpty())
        return {};

    if (const auto xml = juce::parseXML(lastKnownState.descriptionXml))
    {
        juce::PluginDescription description;

        if (description.loadFromXml(*xml))
            return description.name;
    }

    return "Plugin";
}

juce::String PluginSlot::getIdentifier() const
{
    if (lastKnownState.isEmpty())
        return {};

    if (const auto xml = juce::parseXML(lastKnownState.descriptionXml))
    {
        juce::PluginDescription description;

        if (description.loadFromXml(*xml))
            return description.createIdentifierString();
    }

    return {};
}

void PluginSlot::configureLayout(juce::AudioPluginInstance& instance) const
{
    const auto stereo = juce::AudioChannelSet::stereo();
    auto layout = instance.getBusesLayout();

    const auto trySet = [&](const bool isInput)
    {
        if (instance.getBusCount(isInput) <= 0)
            return;

        auto* bus = instance.getBus(isInput, 0);

        if (bus != nullptr && bus->isLayoutSupported(stereo))
        {
            (isInput ? layout.inputBuses : layout.outputBuses)
                .getReference(0) = stereo;
        }
    };

    trySet(true);
    trySet(false);

    if (layout != instance.getBusesLayout())
        instance.setBusesLayout(layout);
}

void PluginSlot::install(std::unique_ptr<juce::AudioPluginInstance> instance)
{
    closeEditor();

    double rate;
    int block;

    {
        const juce::SpinLock::ScopedLockType scoped(lock);
        rate = sampleRate;
        block = maxBlock;
    }

    configureLayout(*instance);
    instance->setRateAndBufferSizeDetails(rate, block);
    instance->prepareToPlay(rate, block);

    juce::AudioBuffer<float> newScratch(
        juce::jmax(
            2,
            instance->getTotalNumInputChannels(),
            instance->getTotalNumOutputChannels()
        ),
        block
    );
    newScratch.clear();

    std::unique_ptr<juce::AudioPluginInstance> old;

    {
        const juce::SpinLock::ScopedLockType scoped(lock);
        old = std::move(plugin);
        plugin = std::move(instance);
        scratch = std::move(newScratch);
        loaded.store(true);
    }

    if (old != nullptr)
    {
        old->releaseResources();
        old.reset();
    }
}

juce::Result PluginSlot::load(
    PluginHost& host,
    const juce::PluginDescription& description
)
{
    juce::String error;
    auto instance = host.createInstance(
        description,
        host.getSampleRate(),
        host.getBlockSize(),
        error
    );

    if (instance == nullptr)
    {
        return juce::Result::fail(
            error.isNotEmpty() ? error : "Chargement du plugin impossible."
        );
    }

    install(std::move(instance));

    lastKnownState = {};
    lastKnownState.descriptionXml =
        description.createXml()->toString(juce::XmlElement::TextFormat().singleLine());
    bypassed.store(false);

    return juce::Result::ok();
}

juce::Result PluginSlot::restore(PluginHost& host, const PluginState& state)
{
    // Keep what the project says even if loading fails below, so that saving
    // again does not silently drop a plugin that is temporarily unavailable.
    lastKnownState = state;
    bypassed.store(state.bypassed);

    if (state.isEmpty())
    {
        clear();
        return juce::Result::ok();
    }

    const auto xml = juce::parseXML(state.descriptionXml);
    juce::PluginDescription description;

    if (xml == nullptr || ! description.loadFromXml(*xml))
        return juce::Result::fail("Description de plugin invalide.");

    juce::String error;
    auto instance = host.createInstance(
        description,
        host.getSampleRate(),
        host.getBlockSize(),
        error
    );

    if (instance == nullptr)
    {
        return juce::Result::fail(
            description.name + " : "
            + (error.isNotEmpty() ? error : "plugin introuvable.")
        );
    }

    juce::MemoryBlock block;

    if (state.stateBase64.isNotEmpty()
        && block.fromBase64Encoding(state.stateBase64))
    {
        instance->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    }

    install(std::move(instance));
    lastKnownState = state;
    return juce::Result::ok();
}

void PluginSlot::clear()
{
    closeEditor();

    std::unique_ptr<juce::AudioPluginInstance> old;

    {
        const juce::SpinLock::ScopedLockType scoped(lock);
        loaded.store(false);
        old = std::move(plugin);
    }

    if (old != nullptr)
        old->releaseResources();

    lastKnownState = {};
    bypassed.store(false);
}

void PluginSlot::adoptFrom(PluginSlot& other)
{
    if (&other == this)
        return;

    closeEditor();
    other.closeEditor();

    std::unique_ptr<juce::AudioPluginInstance> taken;

    {
        const juce::SpinLock::ScopedLockType scoped(other.lock);
        other.loaded.store(false);
        taken = std::move(other.plugin);
    }

    if (taken == nullptr)
        return;

    lastKnownState = other.lastKnownState;
    bypassed.store(other.bypassed.load());
    other.lastKnownState = {};

    install(std::move(taken));
}

PluginState PluginSlot::captureState() const
{
    auto state = lastKnownState;
    state.bypassed = bypassed.load();

    if (! loaded.load())
        return state;

    const juce::SpinLock::ScopedLockType scoped(lock);

    if (plugin == nullptr)
        return state;

    juce::MemoryBlock block;
    plugin->getStateInformation(block);
    state.stateBase64 = block.toBase64Encoding();

    if (state.descriptionXml.isEmpty())
    {
        state.descriptionXml =
            plugin->getPluginDescription().createXml()->toString(
                juce::XmlElement::TextFormat().singleLine()
            );
    }

    return state;
}

void PluginSlot::showEditor(const juce::String& windowTitle)
{
    if (editorWindow != nullptr)
    {
        editorWindow->toFront(true);
        return;
    }

    if (! loaded.load())
        return;

    juce::AudioProcessor* processor = nullptr;

    {
        const juce::SpinLock::ScopedLockType scoped(lock);
        processor = plugin.get();
    }

    if (processor == nullptr)
        return;

    editorWindow = std::make_unique<EditorWindow>(
        *this,
        *processor,
        windowTitle
    );
}

void PluginSlot::closeEditor()
{
    if (editorWindow == nullptr)
        return;

    // closeEditor may be called from the window's own close handler.
    auto window = std::move(editorWindow);
    window->setVisible(false);
    window.reset();
}

// ---------------------------------------------------------------------------
// PluginHost
// ---------------------------------------------------------------------------

class PluginHost::ScanThread final : public juce::Thread
{
public:
    explicit ScanThread(PluginHost& owner)
        : juce::Thread("SonoForge Plugin Scan"),
          host(owner)
    {
    }

    void run() override
    {
        juce::VST3PluginFormat format;

        const auto pedal = host.getDeadMansPedalFile();
        pedal.getParentDirectory().createDirectory();

        // A plugin that crashed the previous scan is blacklisted.
        juce::PluginDirectoryScanner::applyBlacklistingsFromDeadMansPedal(
            host.knownPlugins,
            pedal
        );

        juce::PluginDirectoryScanner scanner(
            host.knownPlugins,
            format,
            format.getDefaultLocationsToSearch(),
            true,
            pedal
        );

        juce::String scanned;

        while (! threadShouldExit() && scanner.scanNextFile(true, scanned))
        {
        }

        host.saveList();

        const auto aliveFlag = host.alive;
        auto* hostPointer = &host;

        juce::MessageManager::callAsync(
            [aliveFlag, hostPointer]
            {
                if (*aliveFlag && hostPointer->onScanFinished)
                    hostPointer->onScanFinished();
            }
        );
    }

private:
    PluginHost& host;
};

PluginHost::PluginHost()
{
    formatManager.addFormat(std::make_unique<juce::VST3PluginFormat>());
    loadList();
}

PluginHost::~PluginHost()
{
    *alive = false;

    if (scanThread != nullptr)
        scanThread->stopThread(10000);
}

juce::File PluginHost::getListFile() const
{
    return AppServices::getDataDirectory()
        .getChildFile("plugins")
        .getChildFile("known-plugins.xml");
}

juce::File PluginHost::getDeadMansPedalFile() const
{
    return AppServices::getDataDirectory()
        .getChildFile("plugins")
        .getChildFile("scan-in-progress.txt");
}

void PluginHost::loadList()
{
    if (const auto xml = juce::parseXML(getListFile()))
        knownPlugins.recreateFromXml(*xml);
}

void PluginHost::saveList() const
{
    if (const auto xml = knownPlugins.createXml())
    {
        getListFile().getParentDirectory().createDirectory();
        xml->writeTo(getListFile());
    }
}

void PluginHost::startScan()
{
    if (isScanning())
        return;

    scanThread = std::make_unique<ScanThread>(*this);
    scanThread->startThread();
}

bool PluginHost::isScanning() const noexcept
{
    return scanThread != nullptr && scanThread->isThreadRunning();
}

juce::Array<juce::PluginDescription> PluginHost::getInstruments() const
{
    juce::Array<juce::PluginDescription> result;

    for (const auto& description : knownPlugins.getTypes())
        if (description.isInstrument)
            result.add(description);

    return result;
}

juce::Array<juce::PluginDescription> PluginHost::getEffects() const
{
    juce::Array<juce::PluginDescription> result;

    for (const auto& description : knownPlugins.getTypes())
        if (! description.isInstrument)
            result.add(description);

    return result;
}

int PluginHost::getPluginCount() const
{
    return knownPlugins.getNumTypes();
}

bool PluginHost::findDescription(
    const PluginState& state,
    juce::PluginDescription& description
) const
{
    if (const auto xml = juce::parseXML(state.descriptionXml))
        return description.loadFromXml(*xml);

    return false;
}

std::unique_ptr<juce::AudioPluginInstance> PluginHost::createInstance(
    const juce::PluginDescription& description,
    const double rate,
    const int block,
    juce::String& error
)
{
    return formatManager.createPluginInstance(description, rate, block, error);
}

void PluginHost::setAudioConfig(const double newSampleRate, const int newBlockSize) noexcept
{
    if (newSampleRate > 0.0)
        sampleRate.store(newSampleRate);

    if (newBlockSize > 0)
        blockSize.store(newBlockSize);
}

double PluginHost::getSampleRate() const noexcept
{
    return sampleRate.load();
}

int PluginHost::getBlockSize() const noexcept
{
    return blockSize.load();
}
