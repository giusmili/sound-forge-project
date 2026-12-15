cmake_minimum_required(VERSION 3.22)

project(SonoForgeStudio VERSION 0.10.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.2
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(SonoForge
    PRODUCT_NAME "SonoForge Studio"
    COMPANY_NAME "SonoForge"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    VERSION ${PROJECT_VERSION}
)

target_sources(SonoForge
    PRIVATE
        Source/Main.cpp
        Source/AppServices.cpp
        Source/AppServices.h
        Source/MainComponent.cpp
        Source/MainComponent.h
        Source/WindowDragHandle.h
        Source/AudioEngine.cpp
        Source/AudioEngine.h
        Source/AudioTrack.cpp
        Source/AudioTrack.h
        Source/PluginHost.cpp
        Source/PluginHost.h
        Source/MidiClip.cpp
        Source/MidiClip.h
        Source/TrackEffects.cpp
        Source/TrackEffects.h
        Source/MixdownRenderer.cpp
        Source/MixdownRenderer.h
        Source/EffectsEditorComponent.cpp
        Source/EffectsEditorComponent.h
        Source/MidiInstrumentTrack.cpp
        Source/MidiInstrumentTrack.h
        Source/MidiTrackRowComponent.cpp
        Source/MidiTrackRowComponent.h
        Source/MixerPanelComponent.cpp
        Source/MixerPanelComponent.h
        Source/TrackRowComponent.cpp
        Source/TrackRowComponent.h
        Source/TimelineRulerComponent.cpp
        Source/TimelineRulerComponent.h
)

target_compile_definitions(SonoForge
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
)

target_link_libraries(SonoForge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

include(CTest)
if(BUILD_TESTING)
    juce_add_console_app(SonoForgeTests PRODUCT_NAME "SonoForge Tests")
    get_target_property(sonoforge_sources SonoForge SOURCES)
    list(FILTER sonoforge_sources EXCLUDE REGEX "Source/Main\\.cpp$")
    target_sources(SonoForgeTests PRIVATE ${sonoforge_sources} Tests/MidiLifetimeTests.cpp)
    target_compile_definitions(SonoForgeTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(SonoForgeTests PRIVATE
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_gui_extra
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME MidiLifetime COMMAND SonoForgeTests)

    # DSP-only tests: no audio device, no GUI, runs in well under a second.
    juce_add_console_app(SonoForgeEffectsTests PRODUCT_NAME "SonoForge Effects Tests")
    target_sources(SonoForgeEffectsTests PRIVATE
        Source/TrackEffects.cpp
        Source/TrackEffects.h
        Tests/EffectsTests.cpp)
    target_compile_definitions(SonoForgeEffectsTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(SonoForgeEffectsTests PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME EffectsDsp COMMAND SonoForgeEffectsTests)

    # Offline mixdown against real files; no audio device or GUI needed.
    juce_add_console_app(SonoForgeMixdownTests PRODUCT_NAME "SonoForge Mixdown Tests")
    target_sources(SonoForgeMixdownTests PRIVATE
        Source/MixdownRenderer.cpp
        Source/MixdownRenderer.h
        Source/TrackEffects.cpp
        Source/TrackEffects.h
        Source/AudioTrack.cpp
        Source/AudioTrack.h
        Source/PluginHost.cpp
        Source/PluginHost.h
        Source/MidiClip.cpp
        Source/MidiClip.h
        Source/MidiInstrumentTrack.cpp
        Source/MidiInstrumentTrack.h
        Source/AppServices.cpp
        Source/AppServices.h
        Tests/MixdownTests.cpp)
    target_compile_definitions(SonoForgeMixdownTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(SonoForgeMixdownTests PRIVATE
        juce::juce_audio_utils juce::juce_audio_formats
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME MixdownRender COMMAND SonoForgeMixdownTests)

    # VST3 hosting: synthetic checks plus whatever real plugins are installed.
    juce_add_console_app(SonoForgePluginTests PRODUCT_NAME "SonoForge Plugin Tests")
    target_sources(SonoForgePluginTests PRIVATE
        Source/PluginHost.cpp
        Source/PluginHost.h
        Source/AppServices.cpp
        Source/AppServices.h
        Tests/PluginTests.cpp)
    target_include_directories(SonoForgePluginTests PRIVATE Source)
    target_compile_definitions(SonoForgePluginTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(SonoForgePluginTests PRIVATE
        juce::juce_audio_utils juce::juce_gui_extra
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME PluginHosting COMMAND SonoForgePluginTests)

    # MIDI import (tempo map, channel split, project round trip) and playback.
    juce_add_console_app(SonoForgeMidiTests PRODUCT_NAME "SonoForge MIDI Tests")
    target_sources(SonoForgeMidiTests PRIVATE
        Source/MidiClip.cpp
        Source/MidiClip.h
        Source/MidiInstrumentTrack.cpp
        Source/MidiInstrumentTrack.h
        Source/PluginHost.cpp
        Source/PluginHost.h
        Source/TrackEffects.cpp
        Source/TrackEffects.h
        Source/AppServices.cpp
        Source/AppServices.h
        Tests/MidiClipTests.cpp)
    target_include_directories(SonoForgeMidiTests PRIVATE Source)
    target_compile_definitions(SonoForgeMidiTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(SonoForgeMidiTests PRIVATE
        juce::juce_audio_utils juce::juce_gui_extra
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME MidiImportPlayback COMMAND SonoForgeMidiTests)
endif()
