#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include "AudioEngine.h"
#include "TimelineRulerComponent.h"
#include "TrackRowComponent.h"
#include "MidiTrackRowComponent.h"
#include "MixerPanelComponent.h"
#include "MixdownRenderer.h"
#include "WindowDragHandle.h"

class MainComponent final : public juce::Component,
                            public juce::MenuBarModel,
                            private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override = default;

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void startPlayback() { playButton.triggerClick(); }
    void importAudioFiles(const juce::Array<juce::File>& files);
    void importMidiFiles(const juce::Array<juce::File>& files);

    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex(
        int topLevelMenuIndex,
        const juce::String& menuName
    ) override;
    void menuItemSelected(
        int menuItemID,
        int topLevelMenuIndex
    ) override;

    void requestApplicationQuit(
        std::function<void()> quitCallback
    );

private:
    friend class MidiLifetimeTests;
    struct ProjectSnapshot
    {
        std::vector<AudioEngine::TrackState> tracks;
        std::vector<AudioEngine::MidiTrackState> midiTracks;
        double positionSeconds = 0.0;
        double bpm = 120.0;
        double masterGain = 0.8;
        double zoom = 1.0;
        double view = 0.0;
        int gridId = 1;
        bool snapEnabled = true;
    };

    void openAudioFiles();
    void openMidiFiles();
    void exportMix();
    void chooseExportFile(
        std::vector<AudioEngine::TrackState> tracks,
        std::vector<AudioEngine::MidiTrackState> midiTracks,
        MixdownOptions options
    );
    [[nodiscard]] juce::File getExportDirectory() const;
    void openProject();
    void openRecentProject(const juce::File& file);
    void saveProject();
    // Always asks for a file name, so a project can be copied or converted
    // to the .sfs extension.
    void saveProjectAs();
    void saveProjectWithCompletion(
        std::function<void(bool)> completion,
        bool alwaysAskForFile = false
    );
    void recoverAutosave();
    void confirmSaveBeforeAction(
        std::function<void()> continuation
    );
    bool writeProjectFile(const juce::File& file);
    bool loadProjectFile(
        const juce::File& file,
        bool setAsCurrentProject = true
    );
    bool writeSnapshotFile(
        const juce::File& file,
        const ProjectSnapshot& snapshot
    );
    void performAutosave();
    void updateRecoveryButton();
    [[nodiscard]] juce::File getAutosaveFile() const;
    [[nodiscard]] juce::File getBackupFile(
        const juce::File& projectFile
    ) const;
    [[nodiscard]] juce::var serialiseSnapshot(
        const ProjectSnapshot& snapshot,
        const juce::File& projectFile
    ) const;
    juce::Result deserialiseSnapshot(
        const juce::var& data,
        const juce::File& projectFile,
        ProjectSnapshot& snapshot,
        juce::StringArray& missingFiles
    ) const;
    void updateProjectTitle();
    [[nodiscard]] bool hasUnsavedChanges() const;
    [[nodiscard]] juce::String makeSnapshotFingerprint(
        const ProjectSnapshot& snapshot
    ) const;
    void addRecentProject(const juce::File& file);
    void loadRecentProjects();
    void saveRecentProjects() const;
    void refreshRecentProjectsCombo();
    [[nodiscard]] juce::File getRecentProjectsFile() const;

    TrackRowComponent* addTrackRow(AudioTrack& track);
    MidiTrackRowComponent* addMidiTrackRow(
        MidiInstrumentTrack& track
    );
    void addMidiInstrumentTrack();
    void deleteMidiTrackRow(
        MidiTrackRowComponent* row
    );
    void rebuildTrackRowsFromEngine();
    void layoutTracks();
    void updateTimeline(double position);
    void updateProjectState();
    void seekTo(double seconds);
    void clipMoved();
    void selectRow(TrackRowComponent* row);
    void duplicateSelectedClip();
    void splitSelectedClip();
    void splitClipAt(
        TrackRowComponent& row,
        double projectSeconds
    );
    void deleteSelectedClip();
    void toggleRecording();
    void startAudioRecording();
    void finishAudioRecording();
    [[nodiscard]] juce::File getRecordingDirectory() const;

    [[nodiscard]] ProjectSnapshot captureSnapshot() const;
    void pushUndoSnapshot(const ProjectSnapshot& snapshot);
    bool restoreSnapshot(const ProjectSnapshot& snapshot);
    void undo();
    void redo();
    void updateHistoryButtons();

    void updateGridSettings();
    void showAudioSettings();
    void timerCallback() override;

    [[nodiscard]] double getViewDuration(double projectLength) const;
    [[nodiscard]] double getViewStart(double projectLength, double viewDuration) const;
    [[nodiscard]] double getGridIntervalSeconds() const;
    [[nodiscard]] bool canSplitSelectedClip() const;

    static juce::String formatTime(double seconds);

    AudioEngine audioEngine;

    WindowDragHandle titleLabel;
    juce::Label projectLabel;
    juce::Label timeLabel;
    juce::Label masterLabel;
    juce::Label bpmLabel;
    juce::Label gridLabel;
    juce::Label zoomLabel;
    juce::Label viewLabel;

    juce::MenuBarComponent menuBar { this };

    juce::TextButton openProjectButton { "Ouvrir projet" };
    juce::TextButton saveProjectButton { "Enregistrer" };
    juce::TextButton recoverButton { "Recuperer" };
    juce::TextButton openButton { "+ Audio" };
    juce::TextButton midiTrackButton { "+ MIDI" };
    juce::TextButton quitButton { "Quitter" };
    juce::ComboBox recentProjectsCombo;
    juce::TextButton undoButton { "Annuler" };
    juce::TextButton redoButton { "Retablir" };
    juce::TextButton duplicateButton { "Dupliquer" };
    juce::TextButton splitButton { "Couper" };
    juce::TextButton deleteButton { "Supprimer" };
    juce::TextButton playButton { "Play" };
    juce::TextButton pauseButton { "Pause" };
    juce::TextButton stopButton { "Stop" };
    juce::TextButton recordButton { "Record" };
    juce::TextButton audioSettingsButton { "Audio" };
    juce::TextButton mixerButton { "Mixer" };
    juce::TextButton exportButton { "Exporter" };
    juce::TextButton snapButton { "Snap Grid" };

    juce::ComboBox gridCombo;

    juce::Slider masterSlider;
    juce::Slider bpmSlider;
    juce::Slider zoomSlider;
    juce::Slider viewSlider;

    TimelineRulerComponent timelineRuler;
    MixerPanelComponent mixerPanel { audioEngine };
    bool mixerVisible = false;
    juce::Component trackList;
    juce::Viewport trackViewport;
    juce::TooltipWindow tooltipWindow { this, 600 };
    juce::OwnedArray<TrackRowComponent> trackRows;
    juce::OwnedArray<MidiTrackRowComponent> midiTrackRows;
    TrackRowComponent* selectedRow = nullptr;

    std::vector<ProjectSnapshot> undoStack;
    std::vector<ProjectSnapshot> redoStack;

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<juce::FileChooser> projectFileChooser;
    std::unique_ptr<juce::FileChooser> exportFileChooser;
    juce::File currentProjectFile;
    juce::StringArray recentProjectPaths;

    juce::File activeRecordingFile;
    double activeRecordingStart = 0.0;
    std::unique_ptr<ProjectSnapshot> recordingUndoSnapshot;

    double lastAutosaveCheckMs = 0.0;
    juce::String lastAutosaveSerialisedState;
    juce::String lastSavedFingerprint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
