cmake_minimum_required(VERSION 3.22)
# numero de compilacion (el de la descarga, v0.2.N): se ve abajo a la izquierda en el plugin
set(INSANE_BUILD "0" CACHE STRING "numero de compilacion")
project(LastBarFX VERSION 0.2.${INSANE_BUILD})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS minimo")

# JUCE: usa una copia local (-DLASTWORD_JUCE_DIR=/ruta/a/JUCE) o la descarga sola.
set(LASTWORD_JUCE_DIR "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
if(LASTWORD_JUCE_DIR)
    add_subdirectory(${LASTWORD_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(LASTWORD_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND LASTWORD_FORMATS AU)
endif()

juce_add_plugin(LastBarFX
    COMPANY_NAME "INSANE"
    BUNDLE_ID "com.lastbarfx.plugin"
    PLUGIN_MANUFACTURER_CODE Lwau
    PLUGIN_CODE Lwd1
    FORMATS ${LASTWORD_FORMATS}
    PRODUCT_NAME "INSANE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Delay Reverb
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Arte de la carcasa (sale de tools/art/build_art.py) y tipografia Barlow (SIL Open Font License)
file(GLOB INSANE_ART CONFIGURE_DEPENDS Resources/insane/*.png Resources/insane/*.jpg)
juce_add_binary_data(LastBarFXFonts SOURCES
    Resources/fonts/BarlowSemiCondensed-Medium.ttf
    Resources/fonts/BarlowSemiCondensed-SemiBold.ttf
    Resources/fonts/ProtestRevolution-Caps.ttf
    ${INSANE_ART})

set(INSANE_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Presets.cpp
    Source/PresetManager.cpp
    Source/PhraseDetector.cpp
    Source/TailEngine.cpp
    Source/Timeline.cpp
    Source/FxRender.cpp Source/FxEngines.cpp Source/PitchTime.cpp
    Source/Macros.cpp Source/Randomizer.cpp Source/History.cpp Source/Zones.cpp Source/KeyMap.cpp
    Source/TempoTools.cpp Source/Recorder.cpp Source/Exporter.cpp Source/ChainPresets.cpp
    Source/InsaneArt.cpp
    Source/HeatWave.cpp
    Source/StudioViews.cpp
    Source/Library.cpp
    Source/StudioEditor.cpp)

target_sources(LastBarFX PRIVATE ${INSANE_SOURCES})

target_compile_definitions(LastBarFX
    PUBLIC INSANE_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LastBarFX
    PRIVATE juce::juce_audio_utils juce::juce_dsp LastBarFXFonts
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- Pruebas automaticas (no forman parte del plugin) ----
option (LASTBARFX_TESTS "Compilar las pruebas" ON)
if (LASTBARFX_TESTS)
    juce_add_console_app (LastBarFXTests PRODUCT_NAME "LastBarFXTests")
    target_sources (LastBarFXTests PRIVATE
        Tests/RunTests.cpp
        ${INSANE_SOURCES})
    target_compile_definitions (LastBarFXTests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="INSANE" INSANE_VERSION="${PROJECT_VERSION}")
    target_link_libraries (LastBarFXTests PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats LastBarFXFonts
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# Host minimo que carga el VST3 compilado (como un DAW) y comprueba que el audio pasa
if (LASTBARFX_TESTS)
    juce_add_console_app (LastBarFXHostCheck PRODUCT_NAME "LastBarFXHostCheck")
    target_sources (LastBarFXHostCheck PRIVATE Tests/host/HostCheck.cpp)
    target_compile_definitions (LastBarFXHostCheck PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries (LastBarFXHostCheck PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags)
endif()
