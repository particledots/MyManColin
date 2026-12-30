# The My Man Colin plugin wrapper: what Logic sees (AU / VST3), the controls and the panel.
# The sound itself lives in ../engine.
#
# The identifiers below were chosen once, for the first build (0.1.0), and must never change
# (Logic finds saved projects' plugins by them). Plugin code Mcln is used by no other particledots plugin
# (checked against all of them on 2026-12-29); Pdot is the shared particledots manufacturer code.
# PRODUCT_NAME is the file name (MyManColin.component / .vst3); PLUGIN_NAME is the name Logic shows.

juce_add_plugin(MyManColin
    COMPANY_NAME                "particledots"
    BUNDLE_ID                   com.particledots.mymancolin
    PLUGIN_MANUFACTURER_CODE    Pdot
    PLUGIN_CODE                 Mcln
    FORMATS                     AU VST3
    PRODUCT_NAME                "MyManColin"
    PLUGIN_NAME                 "My Man Colin"
    DESCRIPTION                 "Chaotic drone instrument (inspired by the Maneco Labs Grone Manecolin, not affiliated)"
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Synth
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
)

target_sources(MyManColin PRIVATE
    Source/Parameters.h
    Source/Parameters.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/Controls.h
    Source/Controls.cpp
    Source/Style.h
)

target_compile_definitions(MyManColin PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(MyManColin
    PRIVATE
        colin_engine
        ColinFonts
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
