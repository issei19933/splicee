cmake_minimum_required(VERSION 3.22)

project(RyvenwaySamples VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RYV_BUILD_TESTS "Tests en ligne de commande" OFF)

# JUCE est cloné dans le dossier ./JUCE (voir README)
add_subdirectory(JUCE)

# Les sources peuvent être dans ./Source ou directement à la racine du dépôt
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/Main.cpp")
    set(RYV_SRC "${CMAKE_CURRENT_SOURCE_DIR}/Source")
else()
    set(RYV_SRC "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# Le fichier de tests peut être dans ./tests ou à la racine
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/Tests.cpp")
    set(RYV_TESTS_FILE "${CMAKE_CURRENT_SOURCE_DIR}/tests/Tests.cpp")
elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Tests.cpp")
    set(RYV_TESTS_FILE "${CMAKE_CURRENT_SOURCE_DIR}/Tests.cpp")
endif()

if (NOT EXISTS "${RYV_SRC}/Main.cpp")
    message(FATAL_ERROR "Main.cpp introuvable : envoie les fichiers du dossier Source (dans Source/ ou à la racine du dépôt).")
endif()

set(RYV_APP_SOURCES
    ${RYV_SRC}/SampleIndex.cpp
    ${RYV_SRC}/FreesoundClient.cpp
    ${RYV_SRC}/PreviewPlayer.cpp
    ${RYV_SRC}/Panels.cpp
    ${RYV_SRC}/MainComponent.cpp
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

target_sources(RyvenwaySamples PRIVATE ${RYV_SRC}/Main.cpp ${RYV_APP_SOURCES})
target_include_directories(RyvenwaySamples PRIVATE ${RYV_SRC})
target_compile_definitions(RyvenwaySamples PRIVATE ${RYV_DEFINITIONS})
target_link_libraries(RyvenwaySamples
    PRIVATE ${RYV_MODULES}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(RyvenwaySamples PRIVATE /utf-8)
endif()

#==============================================================================
if (RYV_BUILD_TESTS AND RYV_TESTS_FILE)
    juce_add_console_app(RyvenwaySamplesTests PRODUCT_NAME "RyvenwaySamplesTests")
    target_sources(RyvenwaySamplesTests PRIVATE ${RYV_TESTS_FILE} ${RYV_APP_SOURCES})
    target_include_directories(RyvenwaySamplesTests PRIVATE ${RYV_SRC})
    target_compile_definitions(RyvenwaySamplesTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(RyvenwaySamplesTests PRIVATE ${RYV_MODULES} juce::juce_recommended_config_flags)
    if (MSVC)
        target_compile_options(RyvenwaySamplesTests PRIVATE /utf-8)
    endif()
endif()
