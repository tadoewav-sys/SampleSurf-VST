cmake_minimum_required(VERSION 3.28)
project(SampleSurf VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "SampleSurf requires a 64-bit Windows target. Select x64 in Visual Studio, "
        "or open an x64 Developer PowerShell and rerun your configure preset with --fresh."
    )
endif()

include(CTest)
include(FetchContent)
option(SAMPLESURF_BUILD_PLUGIN "Build the JUCE VST3 and standalone application" ON)
option(SAMPLESURF_BUILD_BROWSER "Build the sandboxed CEF development helper" OFF)

add_library(SampleSurfCore STATIC
    source/Audio/PreviewEngine.cpp
)
target_include_directories(SampleSurfCore PUBLIC source)
set_target_properties(SampleSurfCore PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(SAMPLESURF_BUILD_PLUGIN)
    find_package(Threads REQUIRED)
    set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(JUCE
        URL https://codeload.github.com/juce-framework/JUCE/tar.gz/e929d107f59a7d14d826236bbe66fcc4ee46fdc8
        URL_HASH SHA256=80de37d536220c7aefa9fc511d4a506dcf2bafc621ee7c0d7410ddd3ac7998db
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    )
    FetchContent_MakeAvailable(JUCE)

    juce_add_plugin(SampleSurf
        COMPANY_NAME SampleSurf
        BUNDLE_ID com.samplesurf.workstation
        PLUGIN_MANUFACTURER_CODE SmSf
        PLUGIN_CODE Srf1
        PRODUCT_NAME SampleSurf
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        VST3_CATEGORIES Instrument Sampler
        FORMATS VST3 Standalone
        COPY_PLUGIN_AFTER_BUILD FALSE
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )
    target_sources(SampleSurf PRIVATE
        source/Editor/SampleEditor.cpp
        source/Export/WaveExport.cpp
        source/Plugin/PluginProcessor.cpp
        source/Recording/RecordingSession.cpp
        source/UI/PluginEditor.cpp
    )
    target_compile_definitions(SampleSurf PUBLIC
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_CURL=0
        JUCE_WEB_BROWSER=0
    )
    target_link_libraries(SampleSurf
        PRIVATE SampleSurfCore Threads::Threads juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags
    )
endif()

if(SAMPLESURF_BUILD_BROWSER)
    add_subdirectory(source/Browser)
endif()

if(BUILD_TESTING)
    find_package(Threads REQUIRED)
    add_executable(SampleSurfCoreTests tests/Unit/CoreTests.cpp)
    target_link_libraries(SampleSurfCoreTests PRIVATE SampleSurfCore Threads::Threads)
    add_test(NAME SampleSurf.Core COMMAND SampleSurfCoreTests)

    if(SAMPLESURF_BUILD_PLUGIN)
        add_executable(SampleSurfAudioTests tests/Integration/AudioTests.cpp)
        target_include_directories(SampleSurfAudioTests PRIVATE $<TARGET_PROPERTY:SampleSurf,INCLUDE_DIRECTORIES>)
        target_compile_definitions(SampleSurfAudioTests PRIVATE $<TARGET_PROPERTY:SampleSurf,COMPILE_DEFINITIONS>)
        target_link_libraries(SampleSurfAudioTests PRIVATE SampleSurf SampleSurfCore)
        add_test(NAME SampleSurf.Audio COMMAND SampleSurfAudioTests)
    endif()
endif()
