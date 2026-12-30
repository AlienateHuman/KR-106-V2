cmake_minimum_required(VERSION 3.22)
project(KR106 VERSION 2.5.13)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

add_subdirectory(libs/JUCE)
add_subdirectory(libs/clap-juce-extensions EXCLUDE_FROM_ALL)

set(KR106_FORMATS AU VST3 LV2 Standalone)
option(KR106_COPY_AFTER_BUILD "Copy plugins to system directories after build" OFF)

# KR-106 V2 is a modified version of Ultramaster KR-106 (see MODIFICATIONS.md).
# Keep the two plugin codes: hosts use them to find the plugin again in saved projects.
set(KR106_COPYRIGHT "Based on Ultramaster KR-106, Copyright 2026 Karl LaRocca and contributors. Modified 2026-12-30 by Nosfeicon. GNU GPL v3, no warranty.")

juce_add_plugin(KR106
    COMPANY_NAME "Nosfeicon"
    COMPANY_COPYRIGHT "${KR106_COPYRIGHT}"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    PLUGIN_MANUFACTURER_CODE Krok
    PLUGIN_CODE KrV2
    BUNDLE_ID "local.kr106-v2"
    PLUGIN_DESCRIPTION "6-voice 1980s polysynth emulation, modified from Ultramaster KR-106 v${CMAKE_PROJECT_VERSION}"
    FORMATS ${KR106_FORMATS}
    PRODUCT_NAME "KR-106 V2"
    PLUGIN_NAME "KR-106 V2"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/img/icon_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/resources/img/icon_1024.png"
    LV2URI "urn:kr106-v2"
    COPY_PLUGIN_AFTER_BUILD ${KR106_COPY_AFTER_BUILD}
)

juce_add_binary_data(KR106BinaryData SOURCES
    resources/img-v2/facade-60.png
    resources/img-v2/facade-106.png
    resources/img-v2/bouton-creme-enfonce-ombre.png
    resources/img-v2/bouton-creme-ombre.png
    resources/img-v2/bouton-jaune-enfonce-ombre.png
    resources/img-v2/bouton-jaune-ombre.png
    resources/img-v2/bouton-orange-enfonce-ombre.png
    resources/img-v2/bouton-orange-ombre.png
    resources/img-v2/bouton-rond-ombre.png
    resources/img-v2/bouton-sarcelle-enfonce-ombre.png
    resources/img-v2/bouton-sarcelle-ombre.png
    resources/img-v2/curseur-ombre.png
    resources/img-v2/levier-h0-ombre.png
    resources/img-v2/levier-h1-ombre.png
    resources/img-v2/levier-h2-ombre.png
    resources/img-v2/levier-v0-ombre.png
    resources/img-v2/levier-v1-ombre.png
    resources/img-v2/levier-v2-ombre.png
    resources/img-v2/molette-ombre.png
    resources/img-v2/power-eteint-ombre.png
    resources/img-v2/power-ombre.png
    resources/img-v2/temoin-allume-halo.png
    resources/img-v2/temoin-eteint.png
    resources/img-v2/touche-blanche-enfoncee.png
    resources/img-v2/touche-blanche.png
    resources/img-v2/touche-noire-enfoncee-ombre.png
    resources/img-v2/touche-noire-ombre.png
    resources/img/transpose_chevron@2x.png
    resources/fonts/Segment14.otf
)

target_sources(KR106 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.h
    Source/KR106PresetManager.h
    Source/KR106_Presets_JUCE.h
    Source/Controls/KR106Bender.h
    Source/Controls/KR106Button.h
    Source/Controls/KR106Keyboard.h
    Source/Controls/KR106MenuSheet.h
    Source/Controls/KR106Knob.h
    Source/Controls/KR106Misc.h
    Source/Controls/KR106PresetDisplay.h
    Source/Controls/KR106Scope.h
    Source/Controls/KR106Skin.h
    Source/Controls/KR106Slider.h
    Source/Controls/KR106Switch.h
    Source/Controls/KR106Tooltip.h
    Source/Controls/KR106VarianceSheet.h
    Source/DSP/BBDFilter.h
    Source/DSP/KR106ADSR.h
    Source/DSP/KR106Arpeggiator.h
    Source/DSP/KR106Chorus.h
    Source/DSP/KR106LFO.h
    Source/DSP/KR106Noise.h
    Source/DSP/KR106Resampler.h

    Source/DSP/KR106VCF.h
    Source/DSP/KR106VCF_OPTIMIZED.h
    Source/DSP/KR106VcfFreqJ106.h
    Source/DSP/KR106VcfFreqJ6.h
    Source/DSP/KR106Voice.h
    Source/DSP/KR106_DSP.h
    Source/DSP/KR106_DSP_SetParam.h
    Source/DSP/KR106_HPF.h
)

target_include_directories(KR106 PRIVATE
    Source
    Source/DSP
    Source/Controls
)

target_compile_definitions(KR106 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    _USE_MATH_DEFINES
)

# Release DSP optimization flags: FMA fusion + skip errno on math calls.
# Safe for audio DSP (no NaN checks, no errno reads). ~3-4% measured improvement.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" OR CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(KR106 PRIVATE
    $<$<CONFIG:Release>:
      -ffp-contract=fast
      -fno-math-errno
    >
  )
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  target_compile_options(KR106 PRIVATE
    $<$<CONFIG:Release>:
      /fp:contract
    >
  )
endif()

target_link_libraries(KR106 PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    KR106BinaryData
)

clap_juce_extensions_plugin(TARGET KR106
    CLAP_ID "local.kr106-v2"
    CLAP_FEATURES instrument synthesizer analog
)

# --- AU SysEx variant (aumf) for Logic Pro SysEx support ---
# Logic blocks SysEx for aumu (instrument) plugins. This builds a second AU
# as kAudioUnitType_MusicEffect (aumf), which receives full MIDI including SysEx.
# Only builds AU format -- VST3/CLAP/LV2 don't need this workaround.
if(APPLE)
    juce_add_plugin(KR106SysEx
        COMPANY_NAME "Nosfeicon"
        COMPANY_COPYRIGHT "${KR106_COPYRIGHT}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        AU_MAIN_TYPE "kAudioUnitType_MusicEffect"
        PLUGIN_MANUFACTURER_CODE Krok
        PLUGIN_CODE KrS2
        FORMATS AU
        PRODUCT_NAME "KR-106 V2 (SysEx)"
        PLUGIN_NAME "KR-106 V2 (SysEx)"
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/img/icon_1024.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/resources/img/icon_1024.png"
        COPY_PLUGIN_AFTER_BUILD ${KR106_COPY_AFTER_BUILD}
    )

    target_sources(KR106SysEx PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.h
        Source/KR106PresetManager.h
        Source/KR106_Presets_JUCE.h
        Source/Controls/KR106Bender.h
        Source/Controls/KR106Button.h
        Source/Controls/KR106Keyboard.h
        Source/Controls/KR106MenuSheet.h
        Source/Controls/KR106Knob.h
        Source/Controls/KR106Misc.h
        Source/Controls/KR106PresetDisplay.h
        Source/Controls/KR106Scope.h
        Source/Controls/KR106Skin.h
    Source/Controls/KR106Slider.h
        Source/Controls/KR106Switch.h
        Source/Controls/KR106Tooltip.h
        Source/Controls/KR106VarianceSheet.h
        Source/DSP/BBDFilter.h
        Source/DSP/KR106ADSR.h
        Source/DSP/KR106Arpeggiator.h
        Source/DSP/KR106Chorus.h
        Source/DSP/KR106LFO.h
        Source/DSP/KR106Noise.h
        Source/DSP/KR106Resampler.h

        Source/DSP/KR106VCF.h
        Source/DSP/KR106VCF_OPTIMIZED.h
        Source/DSP/KR106VcfFreqJ106.h
        Source/DSP/KR106VcfFreqJ6.h
        Source/DSP/KR106Voice.h
        Source/DSP/KR106_DSP.h
        Source/DSP/KR106_DSP_SetParam.h
        Source/DSP/KR106_HPF.h
    )

    target_include_directories(KR106SysEx PRIVATE
        Source
        Source/DSP
        Source/Controls
    )

    target_compile_definitions(KR106SysEx PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        _USE_MATH_DEFINES
        KR106_AUMF_BUILD=1
    )

    target_link_libraries(KR106SysEx PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        KR106BinaryData
    )

    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" OR CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      target_compile_options(KR106SysEx PRIVATE
        $<$<CONFIG:Release>:-ffp-contract=fast -fno-math-errno>
      )
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
      target_compile_options(KR106SysEx PRIVATE
        $<$<CONFIG:Release>:/fp:contract>
      )
    endif()
endif()

# macOS: replace JUCE's auto-generated icon with our custom .icns (rounded corners + transparency)
if(APPLE)
    set(CUSTOM_ICNS "${CMAKE_CURRENT_SOURCE_DIR}/resources/img/KR106.icns")
    add_custom_command(TARGET KR106_Standalone POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${CUSTOM_ICNS}"
            "$<TARGET_BUNDLE_DIR:KR106_Standalone>/Contents/Resources/Icon.icns"
    )
endif()

# Outils de controle de l'affichage (plan de codage, etapes 2 et 3). Coupes par defaut : ne changent pas le plugin.
option(KR106_OUTIL_MESURE "Compiler tools/mesure-affichage, verif-habillage, rendre-son et essai-etat" OFF)
if(KR106_OUTIL_MESURE)
    foreach(outil mesure-affichage verif-habillage rendre-son essai-etat)
        string(REPLACE "-" "_" cible ${outil})
        add_executable(${cible} tools/${outil}/${cible}.cpp)
        target_include_directories(${cible} PRIVATE $<TARGET_PROPERTY:KR106,INCLUDE_DIRECTORIES>)
        target_compile_definitions(${cible} PRIVATE $<TARGET_PROPERTY:KR106,COMPILE_DEFINITIONS>)
        target_compile_features(${cible} PRIVATE cxx_std_17)
        target_link_libraries(${cible} PRIVATE KR106)
    endforeach()
endif()
