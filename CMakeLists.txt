cmake_minimum_required(VERSION 3.22)

# macOS : binaire universel (Apple Silicon + Intel), compatible 10.13+
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

project(ddimensionss VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE : meme version que le reste de la suite (8.0.12)
set(JUCE_PATH "" CACHE PATH "Dossier JUCE local (optionnel)")
if(NOT JUCE_PATH AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE-8.0.12/CMakeLists.txt")
    set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE-8.0.12")
endif()
if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.12.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Module de l'ecosysteme (skin editable depuis le hub), copie de rushalaprod-cyber/ecosysteme
juce_add_module(modules/eco_skin)

# Codes provisoires : a figer avant la premiere sortie publique (ne plus jamais les changer ensuite)
juce_add_plugin(ddimensionss
    COMPANY_NAME "ddimensionss"
    BUNDLE_ID "com.ddimensionss.ddimensionss"
    PLUGIN_MANUFACTURER_CODE Ddmn
    PLUGIN_CODE Ddms
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "ddimensionss"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Delay
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ddimensionssAssets SOURCES assets/aldine.otf)

set(DDIM_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/Points.cpp
    Source/FactoryPresets.cpp
    Source/ui/Venom.cpp
    Source/ui/Views.cpp
    Source/ui/PointsUI.cpp
    Source/ui/PresetBrowser.cpp
    Source/dsp/GrainEngine.cpp)

target_sources(ddimensionss PRIVATE ${DDIM_SOURCES})

target_compile_definitions(ddimensionss PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(ddimensionss PRIVATE /utf-8)
endif()

target_link_libraries(ddimensionss
    PRIVATE
        ddimensionssAssets
        eco_skin
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Programme de test hors DAW (DSP + ouverture de l'editeur)
option(DDIM_TESTS "Construire le test DSP" ON)
if(DDIM_TESTS)
    juce_add_console_app(ddimensionssTest PRODUCT_NAME "ddimensionssTest")
    target_sources(ddimensionssTest PRIVATE Tests/DspTest.cpp ${DDIM_SOURCES})
    target_compile_definitions(ddimensionssTest PRIVATE
        JucePlugin_Name="ddimensionss" JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    if(MSVC)
        target_compile_options(ddimensionssTest PRIVATE /utf-8)
        # Le test crée ~40 processeurs (~80 Ko chacun) comme variables locales de main ;
        # MSVC les place tous dans la même pile (1 Mo par défaut) -> dépassement de pile
        # (0xC00000FD) avant même le premier affichage. 64 Mo (8 Mo ne suffisent plus depuis les tests des points, 0.3.0).
        target_link_options(ddimensionssTest PRIVATE /STACK:67108864)
    endif()
    target_link_libraries(ddimensionssTest PRIVATE
        ddimensionssAssets eco_skin
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
