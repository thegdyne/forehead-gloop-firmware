cmake_minimum_required(VERSION 3.22)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif ()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(ForeHeadGloop VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is fetched the first time, at the version it was made with. To use a copy you have: -DFETCHCONTENT_SOURCE_DIR_JUCE=<folder>
include(FetchContent)
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/620b879ef7aaba832c5a36d9040ac54ed29025c1.tar.gz)
FetchContent_MakeAvailable(JUCE)

option(FOREHEAD_LOG "Write forehead-gloop-log.txt on the Desktop, for play tests. Never in a release" OFF)

set(FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND FORMATS AU)
endif ()
juce_add_plugin(ForeHeadGloop
    PRODUCT_NAME "ForeHead Gloop"
    COMPANY_NAME "Rumination Lab"
    BUNDLE_ID com.ruminationlab.foreheadgloop
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE FhGl
    FORMATS ${FORMATS}
    NEEDS_MIDI_INPUT TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicEffect # an effect that hears MIDI. In Logic: AU MIDI-controlled Effects
    VST3_CATEGORIES Fx Delay
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "To record the loop"
    COPY_PLUGIN_AFTER_BUILD TRUE)
juce_add_console_app(PluginCheck PRODUCT_NAME PluginCheck)
target_sources(PluginCheck PRIVATE check/Main.cpp)

foreach (target ForeHeadGloop PluginCheck)
    target_sources(${target} PRIVATE Processor.cpp Editor.cpp)
    target_compile_definitions(${target} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(${target} PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
endforeach ()
if (FOREHEAD_LOG)
    target_compile_definitions(ForeHeadGloop PRIVATE FOREHEAD_LOG=1)
endif ()

# The standalone app on Linux starts at 48000 Hz and 512 samples. JUCE's own starts at 8000 and 16 there.
if (UNIX AND NOT APPLE)
    target_sources(ForeHeadGloop_Standalone PRIVATE StandaloneApp.cpp)
    target_compile_definitions(ForeHeadGloop_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
endif ()
