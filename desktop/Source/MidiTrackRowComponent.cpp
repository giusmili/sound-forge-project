#include "MidiTrackRowComponent.h"
#include "TimelineRulerComponent.h"

namespace
{
constexpr auto rowColour = 0xff28223a;
constexpr auto timelineColour = 0xff171421;
constexpr auto textColour = 0xffe8edf3;
constexpr auto midiColour = 0xffb58cff;
constexpr auto muteColour = 0xffd65454;
constexpr int controlsWidth = TimelineRulerComponent::controlsWidth;
}

MidiTrackRowComponent::MidiTrackRowComponent(
    MidiInstrumentTrack& trackToControl
)
    : track(trackToControl)
{
    nameLabel.setText(
        track.getName(),
        juce::dontSendNotification
    );
    nameLabel.setColour(
        juce::Label::textColourId,
        juce::Colour(textColour)
    );
    nameLabel.setFont(
        juce::FontOptions(16.0f, juce::Font::bold)
    );
    addAndMakeVisible(nameLabel);

    typeLabel.setColour(
        juce::Label::textColourId,
        juce::Colour(midiColour)
    );
    addAndMakeVisible(typeLabel);
    refreshClipLabel();

    instrumentLabel.setText(
        "Instrument : Basic Synth",
        juce::dontSendNotification
    );
    instrumentLabel.setColour(
        juce::Label::textColourId,
        juce::Colour(textColour).withAlpha(0.75f)
    );
    addAndMakeVisible(instrumentLabel);

    volumeLabel.setText(
        "Vol",
        juce::dontSendNotification
    );
    volumeLabel.setColour(
        juce::Label::textColourId,
        juce::Colour(textColour).withAlpha(0.75f)
    );
    addAndMakeVisible(volumeLabel);

    muteButton.onClick = [this]
    {
        track.setMuted(! track.isMuted());
        refreshMuteButton();

        if (onChanged)
            onChanged();
    };
    addAndMakeVisible(muteButton);

    testButton.onClick = [this]
    {
        track.noteOn(60, 0.8f);
        startTimer(450);
    };
    addAndMakeVisible(testButton);

    deleteButton.onClick = [this]
    {
        if (onDeleteRequested)
            onDeleteRequested(this);
    };
    addAndMakeVisible(deleteButton);

    volumeSlider.setRange(0.0, 1.5, 0.01);
    volumeSlider.setValue(track.getGain());
    volumeSlider.setSliderStyle(
        juce::Slider::LinearHorizontal
    );
    volumeSlider.setTextBoxStyle(
        juce::Slider::TextBoxRight,
        false,
        52,
        22
    );
    volumeSlider.onValueChange = [this]
    {
        track.setGain(
            static_cast<float>(
                volumeSlider.getValue()
            )
        );

        if (onChanged)
            onChanged();
    };
    addAndMakeVisible(volumeSlider);

    refreshMuteButton();
}

MidiTrackRowComponent::~MidiTrackRowComponent()
{
    stopTimer();
    track.allNotesOff();
}

void MidiTrackRowComponent::paint(
    juce::Graphics& graphics
)
{
    const auto bounds =
        getLocalBounds().reduced(2);

    graphics.setColour(
        juce::Colour(rowColour)
    );
    graphics.fillRoundedRectangle(
        bounds.toFloat(),
        6.0f
    );

    auto timeline =
        getLocalBounds()
            .withTrimmedLeft(controlsWidth)
            .reduced(5, 8);

    graphics.setColour(
        juce::Colour(timelineColour)
    );
    graphics.fillRect(timeline);

    const auto clip = track.getClip();

    if (clip == nullptr || viewDuration <= 0.0)
    {
        graphics.setColour(
            juce::Colour(midiColour).withAlpha(0.18f)
        );
        graphics.fillRoundedRectangle(
            timeline.reduced(8, 12).toFloat(),
            4.0f
        );

        graphics.setColour(
            juce::Colour(midiColour)
        );
        graphics.setFont(14.0f);
        graphics.drawText(
            clip == nullptr
                ? "Piste instrument MIDI - Fichier > Importer un fichier MIDI..."
                : "Clip MIDI",
            timeline.reduced(16, 14),
            juce::Justification::centredLeft
        );
        return;
    }

    const auto toX = [&](const double seconds)
    {
        return static_cast<float>(timeline.getX())
            + static_cast<float>(
                (seconds - viewStart) / viewDuration
                * static_cast<double>(timeline.getWidth())
            );
    };

    const auto clipLeft = toX(clip->offsetSeconds);
    const auto clipRight = toX(clip->getEndSeconds());

    auto clipBounds = juce::Rectangle<float>(
        clipLeft,
        static_cast<float>(timeline.getY()) + 3.0f,
        juce::jmax(2.0f, clipRight - clipLeft),
        static_cast<float>(timeline.getHeight()) - 6.0f
    ).getIntersection(timeline.toFloat());

    graphics.setColour(juce::Colour(midiColour).withAlpha(0.18f));
    graphics.fillRoundedRectangle(clipBounds, 3.0f);
    graphics.setColour(juce::Colour(midiColour).withAlpha(0.55f));
    graphics.drawRoundedRectangle(clipBounds, 3.0f, 1.0f);

    // Mini piano roll: one bar per note, pitch on the vertical axis.
    const auto lowest = clip->lowestNote;
    const auto range = juce::jmax(11, clip->highestNote - lowest + 1);
    const auto lane = clipBounds.reduced(0.0f, 5.0f);
    const auto noteHeight = juce::jlimit(
        2.0f,
        8.0f,
        lane.getHeight() / static_cast<float>(range)
    );

    graphics.saveState();
    graphics.reduceClipRegion(clipBounds.toNearestInt());
    graphics.setColour(juce::Colour(midiColour));

    const auto& sequence = clip->sequence;

    for (int index = 0; index < sequence.getNumEvents(); ++index)
    {
        const auto* event = sequence.getEventPointer(index);

        if (! event->message.isNoteOn() || event->noteOffObject == nullptr)
            continue;

        const auto start = clip->offsetSeconds + event->message.getTimeStamp();
        const auto end = clip->offsetSeconds + event->noteOffObject->message.getTimeStamp();

        if (end < viewStart || start > viewStart + viewDuration)
            continue;

        const auto x = toX(start);
        const auto width = juce::jmax(1.5f, toX(end) - x);
        const auto y = lane.getBottom()
            - (static_cast<float>(event->message.getNoteNumber() - lowest) + 1.0f)
                * lane.getHeight() / static_cast<float>(range);

        graphics.fillRect(x, y, width, noteHeight);
    }

    graphics.restoreState();

    if (playheadPosition >= viewStart
        && playheadPosition <= viewStart + viewDuration)
    {
        const auto x = toX(playheadPosition);
        graphics.setColour(juce::Colours::white.withAlpha(0.85f));
        graphics.drawLine(
            x,
            static_cast<float>(timeline.getY()),
            x,
            static_cast<float>(timeline.getBottom()),
            1.5f
        );
    }
}

void MidiTrackRowComponent::setTimelineState(
    const double projectLengthSeconds,
    const double playheadSeconds,
    const double viewStartSeconds,
    const double viewDurationSeconds
)
{
    projectLength = juce::jmax(0.0, projectLengthSeconds);
    playheadPosition = juce::jlimit(0.0, projectLength, playheadSeconds);
    viewDuration = juce::jlimit(0.0, projectLength, viewDurationSeconds);
    viewStart = juce::jlimit(
        0.0,
        juce::jmax(0.0, projectLength - viewDuration),
        viewStartSeconds
    );

    repaint();
}

void MidiTrackRowComponent::refreshClipLabel()
{
    const auto clip = track.getClip();

    typeLabel.setText(
        clip != nullptr
            ? "MIDI - " + clip->name + " (" + juce::String(clip->noteCount) + " notes)"
            : juce::String("MIDI / Instrument"),
        juce::dontSendNotification
    );
}

void MidiTrackRowComponent::resized()
{
    auto controls =
        getLocalBounds()
            .withWidth(controlsWidth)
            .reduced(10, 7);

    nameLabel.setBounds(
        controls.removeFromTop(22)
    );

    typeLabel.setBounds(
        controls.removeFromTop(18)
    );

    instrumentLabel.setBounds(
        controls.removeFromTop(20)
    );

    auto actions =
        controls.removeFromTop(26);

    muteButton.setBounds(
        actions.removeFromLeft(38)
    );
    actions.removeFromLeft(5);

    testButton.setBounds(
        actions.removeFromLeft(82)
    );
    actions.removeFromLeft(5);

    deleteButton.setBounds(
        actions.removeFromLeft(90)
    );

    auto volume =
        controls.removeFromTop(26);

    volumeLabel.setBounds(
        volume.removeFromLeft(30)
    );
    volumeSlider.setBounds(volume);
}

MidiInstrumentTrack&
MidiTrackRowComponent::getTrack() noexcept
{
    return track;
}

void MidiTrackRowComponent::syncControlsFromTrack()
{
    volumeSlider.setValue(
        track.getGain(),
        juce::dontSendNotification
    );
    refreshMuteButton();
    refreshClipLabel();
}

void MidiTrackRowComponent::timerCallback()
{
    stopTimer();
    track.noteOff(60);
}

void MidiTrackRowComponent::refreshMuteButton()
{
    muteButton.setColour(
        juce::TextButton::buttonColourId,
        track.isMuted()
            ? juce::Colour(muteColour)
            : juce::Colour(rowColour).brighter(0.15f)
    );
}
