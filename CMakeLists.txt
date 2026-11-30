cmake_minimum_required(VERSION 3.22)

project(GoldaClip
    VERSION 1.0.0
    DESCRIPTION "Golda Clip VST3 Clipper by Kal Sound (Author: Kobiljohn)"
    LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(GoldaClip
    COMPANY_NAME "Kal Sound"
    COMPANY_COPYRIGHT "Copyright (c) Kal Sound - Author: Kobiljohn"
    BUNDLE_ID "com.kalsound.goldaclip"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE KalS
    PLUGIN_CODE GClp
    FORMATS VST3 Standalone
    PRODUCT_NAME "Golda Clip"
    VST3_CATEGORIES "Fx" "Dynamics" "Distortion"
)

target_sources(GoldaClip
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/ClipperEngine.h
        Source/Presets/PresetManager.cpp
        Source/Presets/PresetManager.h
        Source/UI/GoldaLookAndFeel.h
        Source/UI/LevelGraphComponent.h
        Source/UI/ModelKnobComponent.h
        Source/UI/MeterFaderComponent.h
        Source/UI/PresetBarComponent.h
)

target_include_directories(GoldaClip
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_definitions(GoldaClip
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        DONT_SET_USING_JUCE_NAMESPACE=1
)

target_link_libraries(GoldaClip
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
