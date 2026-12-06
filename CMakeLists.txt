cmake_minimum_required(VERSION 3.22)

project(RyvenwaySamples VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RYV_BUILD_TESTS "Tests en ligne de commande" OFF)

# JUCE est cloné dans le dossier ./JUCE (voir README)
add_subdirectory(JUCE)

set(RYV_APP_SOURCES
    Source/SampleIndex.cpp
    Source/FreesoundClient.cpp
    Source/PreviewPlayer.cpp
    Source/Panels.cpp
    Source/MainComponent.cpp
)

set(RYV_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_MP3AUDIOFORMAT=1      # aperçus Freesound en MP3
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:RyvenwaySamples,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:RyvenwaySamples,JUCE_VERSION>"
)

set(RYV_MODULES
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_audio_devices
    juce::juce_cryptography
    juce::juce_gui_extra
)

juce_add_gui_app(RyvenwaySamples
    PRODUCT_NAME  "Ryvenway Samples"
    COMPANY_NAME  "Ryvenway"
    BUNDLE_ID     com.ryvenway.samples
)

target_sources(RyvenwaySamples PRIVATE Source/Main.cpp ${RYV_APP_SOURCES})
target_compile_definitions(RyvenwaySamples PRIVATE ${RYV_DEFINITIONS})
target_link_libraries(RyvenwaySamples
    PRIVATE ${RYV_MODULES}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(RyvenwaySamples PRIVATE /utf-8)
endif()

#==============================================================================
if (RYV_BUILD_TESTS)
    juce_add_console_app(RyvenwaySamplesTests PRODUCT_NAME "RyvenwaySamplesTests")
    target_sources(RyvenwaySamplesTests PRIVATE tests/Tests.cpp ${RYV_APP_SOURCES})
    target_include_directories(RyvenwaySamplesTests PRIVATE Source)
    target_compile_definitions(RyvenwaySamplesTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(RyvenwaySamplesTests PRIVATE ${RYV_MODULES} juce::juce_recommended_config_flags)
    if (MSVC)
        target_compile_options(RyvenwaySamplesTests PRIVATE /utf-8)
    endif()
endif()
