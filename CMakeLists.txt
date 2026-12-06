cmake_minimum_required(VERSION 3.22)

project(MaterialPercussion VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Link the C++ runtime statically so the plugin and app run on PCs without the
# Visual C++ Redistributable installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE is fetched at configure time - no separate install needed.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MaterialPercussion
    COMPANY_NAME                "MaterialPercussion"
    PRODUCT_NAME                "Material Percussion"
    PLUGIN_MANUFACTURER_CODE    Mtpc
    PLUGIN_CODE                 Mprc
    FORMATS                     VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Drum)

target_sources(MaterialPercussion PRIVATE
    Source/PluginProcessor.cpp
    Source/Kits.cpp
    Source/ui/EngineStrip.cpp
    Source/PluginEditor.cpp
    Source/dsp/ModeModels.cpp
    Source/dsp/Capture.cpp
    Source/dsp/Exciter.cpp
    Source/dsp/Waveguide.cpp
    Source/dsp/Voice.cpp
    Source/ui/ObjectView.cpp
    Source/ui/ModeDisplay.cpp)

target_include_directories(MaterialPercussion PRIVATE Source)

target_compile_definitions(MaterialPercussion PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MaterialPercussion
    PRIVATE
        juce::juce_audio_utils
        juce::juce_data_structures
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
