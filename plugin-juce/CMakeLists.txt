cmake_minimum_required(VERSION 3.22)
project(AetherPsyche VERSION 6.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# JUCE is fetched at configure time (needs git + internet once).
# Pin a known-good 8.0.x tag; bump deliberately, not accidentally.
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.12
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ---- Formats: Windows is the release target (VST3 + Standalone).
# AU is added automatically on Apple platforms for development builds.
# AAX is opt-in: it needs Avid's AAX SDK (free from the Avid developer
# portal, manual download) — point AETHER_AAX_SDK_PATH (or the
# AAX_SDK_PATH environment variable) at the extracted SDK and configure
# with -DAETHER_ENABLE_AAX=ON. Without the SDK the build stays VST3-only
# and the installer simply omits the AAX component.
set(AETHER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND AETHER_FORMATS AU)
endif()
option(AETHER_ENABLE_AAX "Build AAX format (requires the Avid AAX SDK)" OFF)
if(AETHER_ENABLE_AAX)
    set(_aax_sdk_path "")
    if(DEFINED ENV{AAX_SDK_PATH})
        set(_aax_sdk_path "$ENV{AAX_SDK_PATH}")
    elseif(DEFINED AETHER_AAX_SDK_PATH)
        set(_aax_sdk_path "${AETHER_AAX_SDK_PATH}")
    endif()
    if(_aax_sdk_path)
        juce_set_aax_sdk_path("${_aax_sdk_path}")
        if(TARGET juce_aax_sdk)
            list(APPEND AETHER_FORMATS AAX)
            message(STATUS "Aether: AAX enabled (SDK at ${_aax_sdk_path})")
        else()
            message(WARNING "Aether: AAX SDK path given but juce_aax_sdk target missing — building without AAX")
        endif()
    else()
        message(WARNING "Aether: -DAETHER_ENABLE_AAX=ON but no SDK path (set AAX_SDK_PATH env or -DAETHER_AAX_SDK_PATH=...) — building without AAX")
    endif()
endif()

juce_add_plugin(AetherPsyche
    COMPANY_NAME              "Aether"
    PLUGIN_MANUFACTURER_CODE  Aeth
    PLUGIN_CODE               Psy5
    PRODUCT_NAME              "Aether Psychedelic Visualiser"
    FORMATS                   ${AETHER_FORMATS}
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES           "Analyzer" "Soft FX"
    AU_MAIN_TYPE              "kAudioUnitTypeEffect"
    # FALSE: deployment is the Inno Setup installer (packaging/). Copying into
    # Program Files at build time needs elevation and breaks non-admin builds.
    COPY_PLUGIN_AFTER_BUILD   FALSE
    LAST_LOCATION             "${CMAKE_CURRENT_BINARY_DIR}/last_run_location.txt")

# Generates JuceHeader.h into the build dir and puts it on the include path
# (CMake builds don't get the Projucer-generated header automatically).
juce_generate_juce_header(AetherPsyche)

target_sources(AetherPsyche PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(AetherPsyche PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(AetherPsyche PRIVATE
    juce::juce_audio_utils
    juce::juce_opengl
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
