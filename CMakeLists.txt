cmake_minimum_required(VERSION 3.22)

# macOS: Apple Silicon (M1-M4) native + Intel in one universal binary
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

project(PRAG VERSION 1.2.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PRAG_JUCE_PATH "" CACHE PATH "Optional local JUCE checkout (otherwise JUCE is downloaded)")
set(PRAG_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to download")

if(PRAG_JUCE_PATH)
    add_subdirectory(${PRAG_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ${PRAG_JUCE_TAG}
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(PRAG_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PRAG_FORMATS AU)
elseif(UNIX)
    list(APPEND PRAG_FORMATS LV2)
endif()

juce_add_plugin(PRAG
    PRODUCT_NAME "PRAG"
    COMPANY_NAME "PRAG Audio"
    BUNDLE_ID com.pragaudio.prag
    PLUGIN_MANUFACTURER_CODE Prag
    PLUGIN_CODE Prg1
    FORMATS ${PRAG_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "https://pragaudio.com/plugins/prag")

target_sources(PRAG PRIVATE
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/PresetManager.cpp)

target_include_directories(PRAG PRIVATE Source/engine Source/plugin)

target_compile_definitions(PRAG PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(PRAG
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline engine test (no JUCE needed): renders all 40 presets and checks levels
add_executable(prag_render_test tests/render_test.cpp)
target_include_directories(prag_render_test PRIVATE Source/engine)

# Full plugin integration test (drives the processor like a DAW, renders GUI snapshots)
option(PRAG_BUILD_PLUGIN_TEST "Build the plugin integration test" OFF)
if(PRAG_BUILD_PLUGIN_TEST)
    add_executable(prag_plugin_test tests/plugin_test.cpp)
    target_include_directories(prag_plugin_test PRIVATE $<TARGET_PROPERTY:PRAG,INCLUDE_DIRECTORIES>)
    target_compile_definitions(prag_plugin_test PRIVATE $<TARGET_PROPERTY:PRAG,COMPILE_DEFINITIONS>)
    target_compile_features(prag_plugin_test PRIVATE cxx_std_17)
    target_link_libraries(prag_plugin_test PRIVATE PRAG)
endif()

# Audio demo tools (no JUCE needed): per-preset demos and the multi-track demo song "Industrija"
option(PRAG_BUILD_DEMOS "Build the offline audio demo renderers" OFF)
if(PRAG_BUILD_DEMOS)
    foreach(demo demo_render song_render)
        add_executable(prag_${demo} tests/${demo}.cpp)
        target_include_directories(prag_${demo} PRIVATE Source/engine)
        target_compile_features(prag_${demo} PRIVATE cxx_std_17)
    endforeach()
endif()
