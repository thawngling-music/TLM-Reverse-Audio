cmake_minimum_required(VERSION 3.22)

# Universal binary settings must come before project()
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

# ---- Change the name / version here only ----
set(TLM_PRODUCT_NAME "TLM Reverse")
set(TLM_VERSION "0.1.0")
set(TLM_COMPANY "TLM")
set(TLM_BUNDLE_ID "com.tlm.tlmreverse")

project(TLMReverse VERSION ${TLM_VERSION} LANGUAGES C CXX OBJC OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TLMReverse
    PRODUCT_NAME                "${TLM_PRODUCT_NAME}"
    COMPANY_NAME                "${TLM_COMPANY}"
    BUNDLE_ID                   "${TLM_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE    Tlmx
    PLUGIN_CODE                 Trev
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE                kAudioUnitType_Effect
    VST3_CATEGORIES             Fx Tools
    COPY_PLUGIN_AFTER_BUILD     FALSE)

target_sources(TLMReverse PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/engine/AudioEngine.cpp
    Source/engine/MidiEngine.cpp
    Source/engine/Exporter.cpp
    Source/ui/Views.cpp
    Source/ui/Controls.cpp)

target_include_directories(TLMReverse PRIVATE Source)

target_compile_definitions(TLMReverse PUBLIC
    TLM_PRODUCT_NAME="${TLM_PRODUCT_NAME}"
    TLM_VERSION_STRING="${TLM_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TLMReverse
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        # LTO intentionally OFF for v0.1: universal (arm64+x86_64) builds
        # are much faster without it; re-enable near public release.
        juce::juce_recommended_warning_flags)
