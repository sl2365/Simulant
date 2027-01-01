cmake_minimum_required(VERSION 3.25)
project(Simulant VERSION 1.37.1 LANGUAGES C CXX)

set(JUCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../_Tools/JUCE/_9.0.4")
if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE 9.0.4 not found at: ${JUCE_DIR}")
endif()
add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")

juce_add_plugin(Simulant
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "sl23"
    BUNDLE_ID "com.sl23.simulant"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST FALSE
    PLUGIN_MANUFACTURER_CODE sl23
    PLUGIN_CODE sim1
    FORMATS VST3
    VST3_CATEGORIES Fx
    PRODUCT_NAME "Simulant")

set(ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/logo.png")
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.png")
    list(APPEND ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.png")
    target_compile_definitions(Simulant PRIVATE DCA_HAS_BACKGROUND_PNG=1)
elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.jpg")
    list(APPEND ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.jpg")
    target_compile_definitions(Simulant PRIVATE DCA_HAS_BACKGROUND_JPG=1)
endif()
juce_add_binary_data(SimulantResources SOURCES ${ARTWORK_SOURCES})

juce_generate_juce_header(Simulant)
target_sources(Simulant PRIVATE
    PluginProcessor.cpp PluginProcessor.h SimulantModules.h SimulantRouting.h SimulantSidechain.h SimulantFoundation.h SimulantTape.h SimulantVinyl.h SimulantVhs.h SimulantMediaCommon.h SimulantMediaDisplay.h SimulantMotion.h SimulantWear.h SimulantNoise.h SimulantDigital.h SimulantTone.h SimulantDynamics.h SimulantCreative.h SimulantDelayLine.h SimulantSpace.h SimulantEcho.h
    PluginEditor.cpp PluginEditor.h MidiLearnIcon.h InterfaceStateLogic.h ComponentThemeEditor.h ThemePalette.h ThemeBackdrop.h SharedThemeStore.h PresetStateCompatibility.h SequencerTargetOwnership.h
    SimulantSequencer.h SequencerTrigger.h TemplateEnvelope.h CentreDetent.h CentreDetentedSlider.h SmoothKnobTravel.h CompactRadioStyle.h SortedChoiceAttachment.h SimulantStopPerformance.h SimulantTransport.h SimulantTransportGate.h SimulantTransportCurves.h SimulantTransportTiming.h SimulantTransport.cpp
    SimulantTransportPanel.h SimulantTransportPanel.cpp)
target_compile_features(Simulant PRIVATE cxx_std_17)
target_compile_definitions(Simulant PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Simulant PRIVATE juce::juce_audio_utils SimulantResources
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags
           juce::juce_recommended_lto_flags)
