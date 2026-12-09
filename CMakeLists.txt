cmake_minimum_required(VERSION 3.22)
project(Evolune VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# JUCE is downloaded automatically. To use a local copy: -DJUCE_DIR_LOCAL=C:/path/to/JUCE
if(JUCE_DIR_LOCAL)
    add_subdirectory(${JUCE_DIR_LOCAL} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Evolune
    COMPANY_NAME "AuraAudio"
    PLUGIN_MANUFACTURER_CODE Aura
    PLUGIN_CODE Apad
    FORMATS VST3 Standalone
    PRODUCT_NAME "Evolune"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    VST3_CATEGORIES Fx Reverb
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(EvoluneAssets
    SOURCES
        Source/emb.png
        Source/init.dll)

target_sources(Evolune PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Evolune PUBLIC
    EVOLUNE_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(Evolune
    PRIVATE
        EvoluneAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(WIN32)
    target_compile_definitions(Evolune PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(Evolune PRIVATE bcrypt advapi32)
endif()

if(APPLE)
    target_link_libraries(Evolune PRIVATE
        "-framework CoreFoundation"
        "-framework IOKit"
        "-framework Security")
endif()
