cmake_minimum_required(VERSION 3.22)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif ()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
file(STRINGS ../VERSION RUNR_VERSION LIMIT_COUNT 1)
project(Runr VERSION ${RUNR_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is fetched the first time, at the version it was made with. To use a copy you have: -DFETCHCONTENT_SOURCE_DIR_JUCE=<folder>
include(FetchContent)
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/620b879ef7aaba832c5a36d9040ac54ed29025c1.tar.gz)
FetchContent_MakeAvailable(JUCE)

option(RUNR_LOG "Write runr-log.txt on the Desktop, for play tests. Never in a release" OFF)

set(FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND FORMATS AU)
endif ()
juce_add_plugin(Runr
    PRODUCT_NAME "Gloop Firmware RUNR"
    COMPANY_NAME "Rumination Lab"
    BUNDLE_ID com.ruminationlab.gloopfirmwarerunr
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE Runr
    FORMATS ${FORMATS}
    NEEDS_MIDI_INPUT TRUE
    NEEDS_CURL TRUE # only Linux uses it
    ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/../packaging/icon.png
    AU_MAIN_TYPE kAudioUnitType_MusicEffect # an effect that hears MIDI. In Logic: AU MIDI-controlled Effects
    VST3_CATEGORIES Fx Delay
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "To record with"
    COPY_PLUGIN_AFTER_BUILD TRUE)
juce_add_console_app(PluginCheck PRODUCT_NAME PluginCheck NEEDS_CURL TRUE)
target_sources(PluginCheck PRIVATE check/Main.cpp)

set(ART front.json front.jpg module_knob_strip.png module_pot_strip.png module_light_strip.png module_push_red_strip.png
    module_push_white_strip.png module_jack_strip.png BarlowSemiCondensed-Medium.ttf)
list(TRANSFORM ART PREPEND art/)
juce_add_binary_data(Art NAMESPACE art HEADER_NAME Art.h SOURCES ${ART})
set_target_properties(Art PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

foreach (target Runr PluginCheck)
    if (UNIX AND NOT APPLE) # found when it is first wanted, so Runr opens on a machine without it
        target_compile_definitions(${target} PRIVATE JUCE_JACK=1 JUCE_LOAD_CURL_SYMBOLS_LAZILY=1)
    endif ()
    target_sources(${target} PRIVATE Processor.cpp Editor.cpp ../runr/File.cpp)
    target_include_directories(${target} PRIVATE ../firmware/forehead) # the firmware it starts with
    target_compile_definitions(${target} PRIVATE RUNR_BUILT_IN=1 JUCE_WEB_BROWSER=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(${target} PRIVATE Art juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
endforeach ()
set_target_properties(PluginCheck PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN TRUE) # as a plugin is
if (RUNR_LOG)
    target_compile_definitions(Runr PRIVATE RUNR_LOG=1)
endif ()

# The standalone app on Linux starts at 48000 Hz and 512 samples. JUCE's own starts at 8000 and 16 there.
if (UNIX AND NOT APPLE)
    target_sources(Runr_Standalone PRIVATE StandaloneApp.cpp)
    target_compile_definitions(Runr_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
endif ()
