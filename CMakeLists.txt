cmake_minimum_required(VERSION 3.24)
project(Playbox VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
enable_testing()
add_executable(ModelTests Tests/ModelTests.cpp)
target_include_directories(ModelTests PRIVATE Source)
add_test(NAME PhysicalModel COMMAND ModelTests)
option(MODEL_ONLY "Build just the portable engine tests" OFF)
if(MODEL_ONLY)
    return()
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/8.0.12
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    URL_HASH SHA256=dec1a8baee5aaec4502b717a421b850e257ab7e9c2efd03766185ec1957cf102)
FetchContent_MakeAvailable(JUCE)
set(formats VST3)
if(APPLE)
    list(APPEND formats AU)
endif()
juce_add_plugin(Playbox
    COMPANY_NAME "Blocks Traveler"
    BUNDLE_ID com.blockstraveler.playbox
    PLUGIN_MANUFACTURER_CODE Blkt
    PLUGIN_CODE Plbx
    PRODUCT_NAME "Playbox"
    FORMATS ${formats}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Playbox PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(Playbox PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Playbox PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
