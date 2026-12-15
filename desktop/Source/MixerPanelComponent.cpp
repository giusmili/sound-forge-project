#include "MixerPanelComponent.h"

#include "EffectsEditorComponent.h"

namespace
{
constexpr auto panelColour = 0xff15191f;
constexpr auto stripColour = 0xff222831;
constexpr auto masterColour = 0xff20252d;
constexpr auto textColour = 0xffe8edf3;
constexpr auto audioAccentColour = 0xff5aa9ff;
constexpr auto midiAccentColour = 0xffb58cff;
constexpr auto meterBackColour = 0xff0d1014;
constexpr auto meterColour = 0xff69c17d;
constexpr auto meterHotColour = 0xffe7b34d;
constexpr auto meterClipColour = 0xffd65454;
constexpr auto muteColour = 0xffd65454;
constexpr auto soloColour = 0xffd4a62a;
constexpr int stripWidth = 124;
constexpr int stripGap = 6;

void drawMeter(
    juce::Graphics& graphics,
    juce::Rectangle<int> bounds,
    const float rawLevel
)
{
    graphics.setColour(juce::Colour(meterBackColour));
    graphics.fillRoundedRectangle(bounds.toFloat(), 2.0f);

    const auto level =
        juce::jlimit(0.0f, 1.0f, rawLevel);

    auto fill = bounds.reduced(2);
    const auto filledHeight =
        juce::roundToInt(
            level
            * static_cast<float>(fill.getHeight())
        );

    fill.removeFromTop(
        juce::jmax(
            0,
            fill.getHeight() - filledHeight
        )
    );

    auto colour = juce::Colour(meterColour);

    if (level >= 0.96f)
        colour = juce::Colour(meterClipColour);
    else if (level >= 0.78f)
        colour = juce::Colour(meterHotColour);

    graphics.setColour(colour);
    graphics.fillRoundedRectangle(fill.toFloat(), 1.5f);
}

void showEffectsEditor(
    juce::Component& anchor,
    TrackEffects& effects,
    const juce::String& trackName,
    std::function<void()> changed,
    juce::Component::SafePointer<juce::CallOutBox>& openBox
)
{
    if (openBox != nullptr)
    {
        openBox->dismiss();
        openBox = nullptr;
        return;
    }

    auto editor = std::make_unique<EffectsEditorComponent>(
        effects,
        trackName,
        std::move(changed)
    );

    openBox = &juce::CallOutBox::launchAsynchronously(
        std::move(editor),
        anchor.getScreenBounds(),
        nullptr
    );
}

void refreshEffectsButton(
    juce::TextButton& button,
    const bool hasActiveEffect
)
{
    button.setColour(
        juce::TextButton::buttonColourId,
        hasActiveEffect
            ? juce::Colour(audioAccentColour)
            : juce::Colour(stripColour).brighter(0.16f)
    );
}


void refreshVstButton(
    juce::TextButton& button,
    const bool active
)
{
    button.setColour(
        juce::TextButton::buttonColourId,
        active
            ? juce::Colour(0xff69c17d)
            : juce::Colour(stripColour).brighter(0.16f)
    );
}

// One popup for everything VST3: pick an instrument/insert, open its editor,
// bypass or remove it, rescan the machine.
void showPluginMenu(
    juce::Component& anchor,
    PluginHost& host,
    PluginSlot* instrument,
    PluginSlot& insert,
    const juce::String& trackName,
    std::function<void()> changed
)
{
    enum : int
    {
        scanId = 1,
        instrumentBase = 1000,
        instrumentEdit = 900,
        instrumentBypass = 901,
        instrumentRemove = 902,
        insertBase = 3000,
        insertEdit = 910,
        insertBypass = 911,
        insertRemove = 912
    };

    const auto instruments = host.getInstruments();
    const auto effects = host.getEffects();

    juce::PopupMenu menu;

    const auto addSlotMenu = [&](
        const juce::String& title,
        PluginSlot& slot,
        const juce::Array<juce::PluginDescription>& choices,
        const int base,
        const int editId,
        const int bypassId,
        const int removeId
    )
    {
        juce::PopupMenu sub;

        if (slot.isLoaded())
        {
            sub.addItem(editId, "Ouvrir l'editeur : " + slot.getDisplayName());
            sub.addItem(bypassId, "Contourner (bypass)", true, slot.isBypassed());
            sub.addItem(removeId, "Retirer");
            sub.addSeparator();
        }

        if (choices.isEmpty())
            sub.addItem(-1, "Aucun plugin detecte - scannez d'abord", false);

        for (int index = 0; index < choices.size(); ++index)
        {
            const auto& description = choices.getReference(index);
            sub.addItem(
                base + index,
                description.name + "  (" + description.manufacturerName + ")",
                true,
                slot.getIdentifier() == description.createIdentifierString()
            );
        }

        menu.addSubMenu(
            title + (slot.isLoaded() ? " : " + slot.getDisplayName() : juce::String()),
            sub
        );
    };

    if (instrument != nullptr)
    {
        addSlotMenu(
            "Instrument VST3",
            *instrument,
            instruments,
            instrumentBase,
            instrumentEdit,
            instrumentBypass,
            instrumentRemove
        );
    }

    addSlotMenu(
        "Insert VST3 (effet)",
        insert,
        effects,
        insertBase,
        insertEdit,
        insertBypass,
        insertRemove
    );

    menu.addSeparator();
    menu.addItem(
        scanId,
        host.isScanning()
            ? juce::String("Scan en cours...")
            : "Scanner les plugins VST3 (" + juce::String(host.getPluginCount()) + " connus)",
        ! host.isScanning()
    );

    juce::Component::SafePointer<juce::Component> safeAnchor(&anchor);

    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(&anchor),
        [safeAnchor, &host, instrument, &insert, trackName,
         changed = std::move(changed), instruments, effects](const int result)
        {
            if (result == 0 || safeAnchor == nullptr)
                return;

            const auto report = [](const juce::Result& outcome)
            {
                if (outcome.failed())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::MessageBoxIconType::WarningIcon,
                        "Plugin VST3",
                        outcome.getErrorMessage()
                    );
                }
            };

            const auto notify = [&changed]
            {
                if (changed)
                    changed();
            };

            if (result == scanId)
            {
                host.startScan();
                return;
            }

            if (instrument != nullptr)
            {
                if (result == instrumentEdit)
                    instrument->showEditor(trackName + " - " + instrument->getDisplayName());
                else if (result == instrumentBypass)
                    instrument->setBypassed(! instrument->isBypassed());
                else if (result == instrumentRemove)
                    instrument->clear();
                else if (result >= instrumentBase
                         && result < instrumentBase + instruments.size())
                    report(instrument->load(host, instruments.getReference(result - instrumentBase)));
            }

            if (result == insertEdit)
                insert.showEditor(trackName + " - " + insert.getDisplayName());
            else if (result == insertBypass)
                insert.setBypassed(! insert.isBypassed());
            else if (result == insertRemove)
                insert.clear();
            else if (result >= insertBase && result < insertBase + effects.size())
                report(insert.load(host, effects.getReference(result - insertBase)));

            notify();
        }
    );
}

class AudioMixerStrip final
    : public juce::Component,
      private juce::Timer
{
public:
    AudioMixerStrip(
        AudioTrack& trackToControl,
        AudioEngine& engineToControl,
        std::function<void()> changedCallback
    )
        : track(trackToControl),
          engine(engineToControl),
          changed(std::move(changedCallback))
    {
        nameLabel.setText(track.getName(), juce::dontSendNotification);
        nameLabel.setJustificationType(juce::Justification::centred);
        nameLabel.setColour(juce::Label::textColourId, juce::Colour(textColour));
        nameLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(nameLabel);

        typeLabel.setText("AUDIO", juce::dontSendNotification);
        typeLabel.setJustificationType(juce::Justification::centred);
        typeLabel.setColour(juce::Label::textColourId, juce::Colour(audioAccentColour));
        typeLabel.setFont(juce::FontOptions(10.0f));
        addAndMakeVisible(typeLabel);

        gainSlider.setRange(0.0, 1.5, 0.01);
        gainSlider.setValue(track.getGain());
        gainSlider.setSliderStyle(juce::Slider::LinearVertical);
        gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 18);
        gainSlider.setColour(juce::Slider::trackColourId, juce::Colour(audioAccentColour));
        gainSlider.onValueChange = [this]
        {
            track.setGain(static_cast<float>(gainSlider.getValue()));
            notifyChanged();
        };
        addAndMakeVisible(gainSlider);

        panSlider.setRange(-1.0, 1.0, 0.01);
        panSlider.setValue(track.getPan());
        panSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        panSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 16);
        panSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(audioAccentColour));
        panSlider.onValueChange = [this]
        {
            track.setPan(static_cast<float>(panSlider.getValue()));
            notifyChanged();
        };
        addAndMakeVisible(panSlider);

        muteButton.onClick = [this]
        {
            track.setMuted(! track.isMuted());
            refreshButtons();
            notifyChanged();
        };
        addAndMakeVisible(muteButton);

        soloButton.onClick = [this]
        {
            track.setSolo(! track.isSolo());
            engine.refreshSoloState();
            refreshButtons();
            notifyChanged();
        };
        addAndMakeVisible(soloButton);

        fxButton.setTooltip("Effets : reverb, delay, echo, chorus...");
        fxButton.onClick = [this]
        {
            showEffectsEditor(
                fxButton,
                track.getEffects(),
                track.getName(),
                changed,
                effectsBox
            );
        };
        addAndMakeVisible(fxButton);

        vstButton.setTooltip("Plugin VST3 en insert sur cette piste");
        vstButton.onClick = [this]
        {
            showPluginMenu(
                vstButton,
                engine.getPluginHost(),
                nullptr,
                track.getInsertPlugin(),
                track.getName(),
                changed
            );
        };
        addAndMakeVisible(vstButton);

        refreshButtons();
        startTimerHz(30);
    }

    ~AudioMixerStrip() override
    {
        stopTimer();

        // The editor references this track's effects.
        if (effectsBox != nullptr)
            effectsBox->dismiss();
    }

    void paint(juce::Graphics& graphics) override
    {
        graphics.setColour(juce::Colour(stripColour));
        graphics.fillRoundedRectangle(
            getLocalBounds().reduced(2).toFloat(),
            5.0f
        );
        drawMeter(graphics, meterBounds, track.getPeakLevel());
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(7, 6);
        nameLabel.setBounds(area.removeFromTop(20));
        typeLabel.setBounds(area.removeFromTop(14));

        auto buttons = area.removeFromBottom(27);
        muteButton.setBounds(
            buttons.removeFromLeft(buttons.getWidth() / 2).reduced(2)
        );
        soloButton.setBounds(buttons.reduced(2));

        fxButton.setBounds(area.removeFromBottom(27).reduced(2));
        vstButton.setBounds(area.removeFromBottom(27).reduced(2));

        auto panArea = area.removeFromBottom(62);
        panSlider.setBounds(panArea.withSizeKeepingCentre(58, 58));

        meterBounds = area.removeFromRight(14).reduced(2, 7);
        gainSlider.setBounds(area.reduced(3, 0));
    }

private:
    void timerCallback() override
    {
        gainSlider.setValue(track.getGain(), juce::dontSendNotification);
        panSlider.setValue(track.getPan(), juce::dontSendNotification);
        refreshButtons();
        repaint(meterBounds);
    }

    void refreshButtons()
    {
        refreshEffectsButton(
            fxButton,
            track.getEffects().hasActiveEffect()
        );
        refreshVstButton(vstButton, track.getInsertPlugin().isActive());

        muteButton.setColour(
            juce::TextButton::buttonColourId,
            track.isMuted()
                ? juce::Colour(muteColour)
                : juce::Colour(stripColour).brighter(0.16f)
        );
        soloButton.setColour(
            juce::TextButton::buttonColourId,
            track.isSolo()
                ? juce::Colour(soloColour)
                : juce::Colour(stripColour).brighter(0.16f)
        );
    }

    void notifyChanged()
    {
        if (changed)
            changed();
    }

    AudioTrack& track;
    AudioEngine& engine;
    std::function<void()> changed;
    juce::Label nameLabel;
    juce::Label typeLabel;
    juce::Slider gainSlider;
    juce::Slider panSlider;
    juce::TextButton muteButton { "M" };
    juce::TextButton soloButton { "S" };
    juce::TextButton fxButton { "FX" };
    juce::TextButton vstButton { "VST" };
    juce::Component::SafePointer<juce::CallOutBox> effectsBox;
    juce::Rectangle<int> meterBounds;
};

class MidiMixerStrip final
    : public juce::Component,
      private juce::Timer
{
public:
    MidiMixerStrip(
        MidiInstrumentTrack& trackToControl,
        PluginHost& hostToUse,
        std::function<void()> changedCallback
    )
        : track(trackToControl),
          pluginHost(hostToUse),
          changed(std::move(changedCallback))
    {
        nameLabel.setText(track.getName(), juce::dontSendNotification);
        nameLabel.setJustificationType(juce::Justification::centred);
        nameLabel.setColour(juce::Label::textColourId, juce::Colour(textColour));
        nameLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(nameLabel);

        typeLabel.setText("MIDI / SYNTH", juce::dontSendNotification);
        typeLabel.setJustificationType(juce::Justification::centred);
        typeLabel.setColour(juce::Label::textColourId, juce::Colour(midiAccentColour));
        typeLabel.setFont(juce::FontOptions(10.0f));
        addAndMakeVisible(typeLabel);

        instrumentLabel.setText("Basic Synth", juce::dontSendNotification);
        instrumentLabel.setJustificationType(juce::Justification::centred);
        instrumentLabel.setColour(
            juce::Label::textColourId,
            juce::Colour(textColour).withAlpha(0.7f)
        );
        instrumentLabel.setFont(juce::FontOptions(10.0f));
        addAndMakeVisible(instrumentLabel);

        gainSlider.setRange(0.0, 1.5, 0.01);
        gainSlider.setValue(track.getGain());
        gainSlider.setSliderStyle(juce::Slider::LinearVertical);
        gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 18);
        gainSlider.setColour(juce::Slider::trackColourId, juce::Colour(midiAccentColour));
        gainSlider.onValueChange = [this]
        {
            track.setGain(static_cast<float>(gainSlider.getValue()));
            notifyChanged();
        };
        addAndMakeVisible(gainSlider);

        muteButton.onClick = [this]
        {
            track.setMuted(! track.isMuted());
            refreshMuteButton();
            notifyChanged();
        };
        addAndMakeVisible(muteButton);

        fxButton.setTooltip("Effets : reverb, delay, echo, chorus...");
        fxButton.onClick = [this]
        {
            showEffectsEditor(
                fxButton,
                track.getEffects(),
                track.getName(),
                changed,
                effectsBox
            );
        };
        addAndMakeVisible(fxButton);

        vstButton.setTooltip("Instrument et insert VST3 de cette piste");
        vstButton.onClick = [this]
        {
            showPluginMenu(
                vstButton,
                pluginHost,
                &track.getInstrumentPlugin(),
                track.getInsertPlugin(),
                track.getName(),
                changed
            );
        };
        addAndMakeVisible(vstButton);

        refreshMuteButton();
        startTimerHz(30);
    }

    ~MidiMixerStrip() override
    {
        stopTimer();

        // The editor references this track's effects.
        if (effectsBox != nullptr)
            effectsBox->dismiss();
    }

    void paint(juce::Graphics& graphics) override
    {
        graphics.setColour(juce::Colour(stripColour));
        graphics.fillRoundedRectangle(
            getLocalBounds().reduced(2).toFloat(),
            5.0f
        );
        drawMeter(graphics, meterBounds, track.getPeakLevel());
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(7, 6);
        nameLabel.setBounds(area.removeFromTop(20));
        typeLabel.setBounds(area.removeFromTop(14));
        instrumentLabel.setBounds(area.removeFromBottom(18));
        muteButton.setBounds(area.removeFromBottom(28).reduced(2));
        fxButton.setBounds(area.removeFromBottom(27).reduced(2));
        vstButton.setBounds(area.removeFromBottom(27).reduced(2));

        meterBounds = area.removeFromRight(14).reduced(2, 7);
        gainSlider.setBounds(area.reduced(3, 0));
    }

private:
    void timerCallback() override
    {
        gainSlider.setValue(track.getGain(), juce::dontSendNotification);
        refreshMuteButton();
        repaint(meterBounds);
    }

    void refreshMuteButton()
    {
        refreshEffectsButton(
            fxButton,
            track.getEffects().hasActiveEffect()
        );
        refreshVstButton(
            vstButton,
            track.getInstrumentPlugin().isActive()
                || track.getInsertPlugin().isActive()
        );

        instrumentLabel.setText(
            track.getInstrumentPlugin().isLoaded()
                ? track.getInstrumentPlugin().getDisplayName()
                : juce::String("Basic Synth"),
            juce::dontSendNotification
        );

        muteButton.setColour(
            juce::TextButton::buttonColourId,
            track.isMuted()
                ? juce::Colour(muteColour)
                : juce::Colour(stripColour).brighter(0.16f)
        );
    }

    void notifyChanged()
    {
        if (changed)
            changed();
    }

    MidiInstrumentTrack& track;
    PluginHost& pluginHost;
    std::function<void()> changed;
    juce::Label nameLabel;
    juce::Label typeLabel;
    juce::Label instrumentLabel;
    juce::Slider gainSlider;
    juce::TextButton muteButton { "M" };
    juce::TextButton fxButton { "FX" };
    juce::TextButton vstButton { "VST" };
    juce::Component::SafePointer<juce::CallOutBox> effectsBox;
    juce::Rectangle<int> meterBounds;
};

class MasterMixerStrip final
    : public juce::Component,
      private juce::Timer
{
public:
    MasterMixerStrip(
        AudioEngine& engineToControl,
        std::function<void()> changedCallback
    )
        : engine(engineToControl),
          changed(std::move(changedCallback))
    {
        nameLabel.setText("MASTER", juce::dontSendNotification);
        nameLabel.setJustificationType(juce::Justification::centred);
        nameLabel.setColour(juce::Label::textColourId, juce::Colour(textColour));
        nameLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(nameLabel);

        typeLabel.setText("OUTPUT", juce::dontSendNotification);
        typeLabel.setJustificationType(juce::Justification::centred);
        typeLabel.setColour(juce::Label::textColourId, juce::Colour(meterColour));
        typeLabel.setFont(juce::FontOptions(10.0f));
        addAndMakeVisible(typeLabel);

        gainSlider.setRange(0.0, 1.0, 0.01);
        gainSlider.setValue(engine.getMasterGain());
        gainSlider.setSliderStyle(juce::Slider::LinearVertical);
        gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 18);
        gainSlider.setColour(juce::Slider::trackColourId, juce::Colour(meterColour));
        gainSlider.onValueChange = [this]
        {
            engine.setMasterGain(static_cast<float>(gainSlider.getValue()));
            if (changed)
                changed();
        };
        addAndMakeVisible(gainSlider);

        startTimerHz(30);
    }

    ~MasterMixerStrip() override
    {
        stopTimer();
    }

    void paint(juce::Graphics& graphics) override
    {
        graphics.setColour(juce::Colour(masterColour));
        graphics.fillRoundedRectangle(
            getLocalBounds().reduced(2).toFloat(),
            5.0f
        );
        drawMeter(graphics, meterBounds, engine.getMasterPeakLevel());
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(7, 6);
        nameLabel.setBounds(area.removeFromTop(20));
        typeLabel.setBounds(area.removeFromTop(14));
        area.removeFromBottom(28);
        meterBounds = area.removeFromRight(14).reduced(2, 7);
        gainSlider.setBounds(area.reduced(3, 0));
    }

private:
    void timerCallback() override
    {
        gainSlider.setValue(engine.getMasterGain(), juce::dontSendNotification);
        repaint(meterBounds);
    }

    AudioEngine& engine;
    std::function<void()> changed;
    juce::Label nameLabel;
    juce::Label typeLabel;
    juce::Slider gainSlider;
    juce::Rectangle<int> meterBounds;
};
}

MixerPanelComponent::MixerPanelComponent(
    AudioEngine& engineToControl
)
    : engine(engineToControl)
{
    setOpaque(true);

    viewport.setViewedComponent(&stripContainer, false);
    viewport.setScrollBarsShown(false, true);
    addAndMakeVisible(viewport);

    syncWithEngine();
}

void MixerPanelComponent::paint(
    juce::Graphics& graphics
)
{
    graphics.fillAll(juce::Colour(panelColour));

    graphics.setColour(
        juce::Colour(textColour).withAlpha(0.8f)
    );
    graphics.setFont(
        juce::FontOptions(13.0f, juce::Font::bold)
    );
    graphics.drawText(
        "MIXER",
        10,
        4,
        80,
        20,
        juce::Justification::centredLeft
    );
}

void MixerPanelComponent::resized()
{
    auto area = getLocalBounds().reduced(6);
    area.removeFromTop(22);
    viewport.setBounds(area);
    layoutStrips();
}

void MixerPanelComponent::clearTrackStrips()
{
    strips.clear(true);
    cachedAudioTracks.clear();
    cachedMidiTracks.clear();
}

void MixerPanelComponent::syncWithEngine()
{
    auto audioTracks = engine.getTrackPointers();
    auto midiTracks = engine.getMidiTrackPointers();

    if (audioTracks == cachedAudioTracks
        && midiTracks == cachedMidiTracks
        && ! strips.isEmpty())
    {
        return;
    }

    cachedAudioTracks = audioTracks;
    cachedMidiTracks = midiTracks;
    strips.clear(true);

    auto changedCallback = [this]
    {
        if (onChanged)
            onChanged();
    };

    for (auto* track : audioTracks)
    {
        if (track == nullptr)
            continue;

        auto* strip = strips.add(
            new AudioMixerStrip(*track, engine, changedCallback)
        );
        stripContainer.addAndMakeVisible(strip);
    }

    for (auto* track : midiTracks)
    {
        if (track == nullptr)
            continue;

        auto* strip = strips.add(
            new MidiMixerStrip(*track, engine.getPluginHost(), changedCallback)
        );
        stripContainer.addAndMakeVisible(strip);
    }

    auto* masterStrip = strips.add(
        new MasterMixerStrip(engine, changedCallback)
    );
    stripContainer.addAndMakeVisible(masterStrip);

    layoutStrips();
}

void MixerPanelComponent::layoutStrips()
{
    const auto visibleWidth =
        juce::jmax(1, viewport.getWidth());

    const auto contentWidth =
        juce::jmax(
            visibleWidth,
            stripGap
                + strips.size()
                    * (stripWidth + stripGap)
        );

    const auto contentHeight =
        juce::jmax(120, viewport.getHeight());

    stripContainer.setSize(contentWidth, contentHeight);

    int x = stripGap;

    for (auto* strip : strips)
    {
        strip->setBounds(
            x,
            0,
            stripWidth,
            contentHeight
        );
        x += stripWidth + stripGap;
    }
}
