cmake_minimum_required(VERSION 3.22)

project(AtmosPanner VERSION 1.7.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment target")

# Point this at a JUCE 9 checkout, or let the build fetch JUCE 9.0.7.
set(JUCE_SOURCE_DIR "" CACHE PATH "Path to the JUCE 9 source tree")

if(NOT JUCE_SOURCE_DIR)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        set(JUCE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/JUCE/CMakeLists.txt")
        set(JUCE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/JUCE")
    endif()
endif()

if(NOT JUCE_SOURCE_DIR)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
else()
    add_subdirectory("${JUCE_SOURCE_DIR}" JUCE)
endif()

set(ATMOS_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/FactoryPresets.cpp
    Source/ui/AtmosLookAndFeel.cpp
    Source/ui/PannerStage.cpp
    Source/ui/Cards.cpp
    Source/dsp/SpatialMath.cpp
    Source/dsp/VBAP.cpp
    Source/dsp/BinauralRenderer.cpp
    Source/dsp/MotionEngine.cpp)

juce_add_binary_data(OrbitraBrand HEADER_NAME OrbitraBrand.h NAMESPACE OrbitraBrand
    SOURCES Assets/WaveW.svg Assets/ORBITRA.svg Assets/Fonts/Archivo.ttf Assets/Fonts/JetBrainsMono.ttf)

juce_add_plugin(AtmosPanner
    VERSION 1.7.0
    COMPANY_NAME "Sawaki Studio"
    BUNDLE_ID "com.wishpool.atmospanner"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE WshP
    PLUGIN_CODE Atmp
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "ORBITRA"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Sawaki.png"
    DESCRIPTION "Atmos-style 3D object panner with binaural and 7.1.4 rendering, host-synced motion presets and a visual stage."
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES "Fx Spatial Surround"
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(AtmosPanner PRIVATE ${ATMOS_SOURCES})

target_include_directories(AtmosPanner PRIVATE Source)

target_compile_definitions(AtmosPanner
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(AtmosPanner
    PRIVATE
        OrbitraBrand
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

foreach(format AU VST3 Standalone)
    add_custom_command(TARGET AtmosPanner_${format} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Fonts/Archivo-OFL.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Fonts/JetBrainsMono-OFL.txt"
        "$<TARGET_BUNDLE_DIR:AtmosPanner_${format}>/Contents/Resources/")
endforeach()

option(ATMOS_BUILD_TESTS "Build the offline DSP and plugin integration tests" ON)

if(ATMOS_BUILD_TESTS)
    juce_add_console_app(AtmosPannerTests
        PRODUCT_NAME "AtmosPannerTests"
        COMPANY_NAME "Sawaki Studio")

    target_sources(AtmosPannerTests PRIVATE Tests/PluginTests.cpp)
    target_include_directories(AtmosPannerTests PRIVATE Source)
    target_compile_definitions(AtmosPannerTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=0)
    target_link_libraries(AtmosPannerTests
        PRIVATE
            AtmosPanner
            juce::juce_audio_utils
            juce::juce_gui_extra
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

option(ATMOS_BUILD_SNAPSHOTS "Build the in-process editor snapshot renderer" ON)

if(ATMOS_BUILD_SNAPSHOTS)
    juce_add_console_app(AtmosPannerSnapshots
        PRODUCT_NAME "AtmosPannerSnapshots"
        COMPANY_NAME "Sawaki Studio")

    target_sources(AtmosPannerSnapshots PRIVATE Tests/RenderSnapshots.cpp)
    target_include_directories(AtmosPannerSnapshots PRIVATE Source)
    target_compile_definitions(AtmosPannerSnapshots PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=0)
    target_link_libraries(AtmosPannerSnapshots
        PRIVATE
            AtmosPanner
            juce::juce_audio_utils
            juce::juce_gui_extra
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

option(ATMOS_BUILD_HOST_CHECK "Build the VST3 host-loading validation tool" ON)

if(ATMOS_BUILD_HOST_CHECK)
    juce_add_console_app(AtmosPannerHostCheck
        PRODUCT_NAME "AtmosPannerHostCheck"
        COMPANY_NAME "Sawaki Studio")

    target_sources(AtmosPannerHostCheck PRIVATE Tests/HostValidation.cpp)
    target_compile_definitions(AtmosPannerHostCheck PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_AU=1
        JUCE_MODAL_LOOPS_PERMITTED=0)
    target_link_libraries(AtmosPannerHostCheck
        PRIVATE
            juce::juce_audio_utils
            juce::juce_gui_extra
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    if(APPLE)
        add_executable(AtmosPannerAUHostCheck Tests/AUCoreAudioHost.cpp)
        target_link_libraries(AtmosPannerAUHostCheck
            PRIVATE
                "-framework AudioToolbox"
                "-framework CoreAudio"
                "-framework CoreFoundation")
    endif()
endif()
