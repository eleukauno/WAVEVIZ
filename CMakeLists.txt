cmake_minimum_required(VERSION 3.22)
project(WaveViz VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

set(WAVEVIZ_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND WAVEVIZ_FORMATS AU)
endif()

juce_add_plugin(WaveViz
    COMPANY_NAME                "Lucas"
    PLUGIN_MANUFACTURER_CODE    Lcas
    PLUGIN_CODE                 Wviz
    FORMATS                     ${WAVEVIZ_FORMATS}
    PRODUCT_NAME                "WaveViz"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             "Fx" "Analyzer"
    AU_MAIN_TYPE                kAudioUnitType_Effect
)

target_sources(WaveViz PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/MediaFrame.cpp
    Source/Scene.cpp
    Source/StylePanel.cpp
)

target_compile_definitions(WaveViz PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(WaveViz
    PRIVATE
        juce::juce_audio_utils
        juce::juce_video
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# WaveViz Recorder: app aparte que graba un recuadro de la pantalla (con ffmpeg)
juce_add_gui_app(WaveVizRecorder
    PRODUCT_NAME    "WaveViz Recorder"
    COMPANY_NAME    "Lucas"
    BUNDLE_ID       com.lucas.wavevizrecorder
    VERSION         ${PROJECT_VERSION}
    MICROPHONE_PERMISSION_ENABLED FALSE
)

target_sources(WaveVizRecorder PRIVATE
    Recorder/Main.cpp
    Recorder/RecordBox.cpp
    Recorder/CaptureEngine.cpp
    Recorder/ControlPanel.cpp
)

target_compile_definitions(WaveVizRecorder PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
)

target_link_libraries(WaveVizRecorder
    PRIVATE
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
