# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
cmake_minimum_required(VERSION 3.22)
# The oldest macOS a build runs on. Before project(): afterwards it has no effect, and every build silently required the
# builder's own macOS. FORCE also corrects an existing build directory that recorded it empty.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Oldest macOS the build runs on" FORCE)
endif()
project(WILDBAND VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# JUCE 9.0.5, pinned by commit (the same pin as AFTERIMAGE).
# Offline: -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE checked out at this commit.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        d60b7a78030661574a615b586d9325ba7a7fa7dd # 9.0.5
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(JUCE)

set(WILDBAND_DEFS
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    # stream decoding is done by macOS (AudioToolbox); JUCE's own codecs are not compiled in
    JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_WEBP=0)

# ---- Rings: resonator DSP by Emilie Gillet (Mutable Instruments), MIT (docs/p1/RINGS-PRODUCTION-PLAN.md). It is not in this
# repository: CMake fetches upstream at the pinned commits. Offline: -DEURORACK_DIR=/path/to/eurorack, a checkout of
# pichenettes/eurorack with its stmlib submodule. Either way configuring stops unless both are at their pins and unmodified.
include(cmake/PinnedCheckout.cmake)
set(WILDBAND_EURORACK_COMMIT f4cfa7697095a28d292bff758beb51deb49b5a86)
set(WILDBAND_STMLIB_COMMIT e3bd7c9cc00e4364166f9905c0509b6ffd0535ec)
if(NOT EURORACK_DIR)
    FetchContent_Declare(eurorack GIT_REPOSITORY https://github.com/pichenettes/eurorack.git GIT_TAG ${WILDBAND_EURORACK_COMMIT} GIT_SUBMODULES stmlib)
    FetchContent_MakeAvailable(eurorack)        # no CMakeLists.txt upstream: this only fetches
    set(EURORACK_DIR ${eurorack_SOURCE_DIR})
endif()
wildband_require_pinned("${EURORACK_DIR}" ${WILDBAND_EURORACK_COMMIT} "Rings (pichenettes/eurorack)")
wildband_require_pinned("${EURORACK_DIR}/stmlib" ${WILDBAND_STMLIB_COMMIT} "stmlib")
add_library(wildband_rings STATIC
    ${EURORACK_DIR}/rings/dsp/part.cc ${EURORACK_DIR}/rings/dsp/resonator.cc ${EURORACK_DIR}/rings/dsp/string.cc
    ${EURORACK_DIR}/rings/dsp/fm_voice.cc ${EURORACK_DIR}/rings/dsp/string_synth_part.cc ${EURORACK_DIR}/rings/resources.cc
    ${EURORACK_DIR}/stmlib/dsp/units.cc
    third_party/overrides/stmlib/utils/random.cc)      # the one recorded override: random state per engine (third_party/overrides/README.md)
target_include_directories(wildband_rings SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/overrides ${EURORACK_DIR})
target_compile_definitions(wildband_rings PUBLIC TEST)   # TEST: upstream's own switch for host builds
target_compile_options(wildband_rings PRIVATE -w -O2)                        # upstream is compiled as it is, but for the override
message(STATUS "WILDBAND: Rings from ${EURORACK_DIR}")
# ROOM's DSP (docs/p1/ROOM.md): optimised everywhere, the tests included, and with every warning
add_library(wildband_space STATIC src/Room.cpp)
target_compile_options(wildband_space PRIVATE -Wall -Wextra -O2)
target_link_libraries(wildband_rings PUBLIC wildband_space)

# ---- build identity: the exact source commit, in the binaries and in each bundle's Contents/Resources/BUILD.txt
set(WILDBAND_IDENTITY_DIR ${CMAKE_BINARY_DIR}/identity)
add_custom_target(wildband_build_identity BYPRODUCTS ${WILDBAND_IDENTITY_DIR}/BuildIdentity.h ${WILDBAND_IDENTITY_DIR}/BUILD.txt VERBATIM
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT_DIR=${WILDBAND_IDENTITY_DIR} "-DCONFIG=$<IF:$<BOOL:$<CONFIG>>,$<CONFIG>,${CMAKE_BUILD_TYPE}>" -DJUCE_DIR=${juce_SOURCE_DIR} -DRINGS_DIR=${EURORACK_DIR}
            "-DTOOLCHAIN=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}, macOS ${CMAKE_OSX_DEPLOYMENT_TARGET}, ${CMAKE_SYSTEM_PROCESSOR}${CMAKE_OSX_ARCHITECTURES}" -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildIdentity.cmake)
function(wildband_identify target)
    add_dependencies(${target} wildband_build_identity)
    target_include_directories(${target} PRIVATE ${WILDBAND_IDENTITY_DIR})
endfunction()

# ---- the instrument
juce_add_gui_app(WILDBAND
    PRODUCT_NAME "WILDBAND"
    COMPANY_NAME "Shortwav Labs"
    BUNDLE_ID com.shortwavlabs.wildband
    # Deliberately NO microphone usage text here: an app that declares microphone use is shown the macOS microphone
    # prompt as soon as it opens an audio device that has inputs, even for playback. ROOM lives in the helper below.
    # many stations still serve plain http://
    PLIST_TO_MERGE "<plist><dict><key>NSAppTransportSecurity</key><dict><key>NSAllowsArbitraryLoads</key><true/></dict></dict></plist>")
target_sources(WILDBAND PRIVATE src/Main.cpp src/Radio.cpp src/KeyWatch.mm src/MicPermission.mm src/AudioIO.cpp)
wildband_identify(WILDBAND)
target_compile_definitions(WILDBAND PRIVATE ${WILDBAND_DEFS} JUCE_APPLICATION_NAME_STRING="WILDBAND" JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
set(WILDBAND_PROFILE "" CACHE STRING "Settings profile of an audition build, so that it does not touch the owner's working one")
if(WILDBAND_PROFILE)
    target_compile_definitions(WILDBAND PRIVATE WILDBAND_PROFILE="${WILDBAND_PROFILE}")
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/knob/knob.png)
    juce_add_binary_data(wildband_assets SOURCES assets/knob/knob.png)
    target_link_libraries(WILDBAND PRIVATE wildband_assets)
    target_compile_definitions(WILDBAND PRIVATE WILDBAND_HAS_KNOB=1)
endif()
target_link_libraries(WILDBAND PRIVATE juce::juce_audio_utils "-framework AudioToolbox" "-framework AVFoundation" "-framework CoreAudio"
    juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- "WILDBAND Room": the microphone helper. Its own bundle id, its own usage text, its own macOS permission.
add_executable(wildband_room MACOSX_BUNDLE src/RoomHelper.mm src/AudioIO.cpp src/MicPermission.mm)
set_target_properties(wildband_room PROPERTIES OUTPUT_NAME "WILDBAND Room" MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RoomHelper.plist)
target_compile_options(wildband_room PRIVATE -Wall -Wextra)
target_link_libraries(wildband_room PRIVATE "-framework AudioToolbox" "-framework CoreAudio" "-framework AVFoundation" "-framework CoreFoundation" "-framework Foundation")

# The helper goes BESIDE the app, not inside it: nested in WILDBAND.app, macOS attributes its microphone request to
# WILDBAND (which declares no microphone use) and kills it (observed; docs/p0/EVIDENCE-LOG.md). Both get an ad-hoc
# signature so macOS can remember the helper's microphone decision. Not a Developer ID.
add_dependencies(WILDBAND wildband_room)
add_custom_command(TARGET WILDBAND POST_BUILD VERBATIM
    COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_BUNDLE_DIR:WILDBAND>/../WILDBAND Room.app"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_BUNDLE_DIR:wildband_room>" "$<TARGET_BUNDLE_DIR:WILDBAND>/../WILDBAND Room.app"
    # AGPL: the licence and third-party notices travel inside the bundle (docs/LICENSING.md)
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/THIRD-PARTY-NOTICES.md" "${WILDBAND_IDENTITY_DIR}/BUILD.txt" "$<TARGET_BUNDLE_DIR:WILDBAND>/Contents/Resources/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/licenses" "$<TARGET_BUNDLE_DIR:WILDBAND>/Contents/Resources/licenses"
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:WILDBAND>/../WILDBAND Room.app"
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:WILDBAND>")
# ...and the app once more when the target is complete: JUCE's menu resource is a source of the target with no order against the link,
# and in a build from nothing make copies it into the bundle after the steps above, which breaks their seal.
add_custom_target(wildband_app_sealed ALL VERBATIM COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:WILDBAND>")
add_dependencies(wildband_app_sealed WILDBAND)

# ---- the plugin (AU, VST3): first proof of the shared architecture, docs/p1/PLUGIN-ARCHITECTURE.md.
# An instrument (no audio input). It declares no microphone use. Not signed for distribution, not installed by the build.
option(WILDBAND_PLUGIN "Build the AU and VST3 plugin proof" ON)
if(WILDBAND_PLUGIN)
    juce_add_plugin(WILDBAND_Plugin
        PRODUCT_NAME "WILDBAND"
        COMPANY_NAME "Shortwav Labs"
        BUNDLE_ID com.shortwavlabs.wildband.plugin
        PLUGIN_MANUFACTURER_CODE SwLb
        PLUGIN_CODE Wldb
        FORMATS AU VST3
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        VST3_CATEGORIES Instrument
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(WILDBAND_Plugin PRIVATE src/Plugin.cpp src/Radio.cpp src/KeyWatch.mm)
    wildband_identify(WILDBAND_Plugin)
    target_compile_definitions(WILDBAND_Plugin PUBLIC ${WILDBAND_DEFS} JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(WILDBAND_Plugin PRIVATE juce::juce_audio_utils "-framework AudioToolbox"
        juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
    target_link_libraries(WILDBAND_Plugin PRIVATE wildband_rings)
    if(TARGET wildband_assets)      # the TUNE knob's rendered filmstrip, as in the standalone (docs/p1/PLUGIN-UI.md)
        target_link_libraries(WILDBAND_Plugin PRIVATE wildband_assets)
        target_compile_definitions(WILDBAND_Plugin PRIVATE WILDBAND_HAS_KNOB=1)
    endif()
    foreach(format AU VST3)
        add_custom_command(TARGET WILDBAND_Plugin_${format} POST_BUILD VERBATIM
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:WILDBAND_Plugin_${format}>/Contents/Resources"
            COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/THIRD-PARTY-NOTICES.md" "${WILDBAND_IDENTITY_DIR}/BUILD.txt" "$<TARGET_BUNDLE_DIR:WILDBAND_Plugin_${format}>/Contents/Resources/"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/licenses" "$<TARGET_BUNDLE_DIR:WILDBAND_Plugin_${format}>/Contents/Resources/licenses"
            COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:WILDBAND_Plugin_${format}>")
    endforeach()

    # headless check of the built bundles (loads them through JUCE's hosting code; not a DAW)
    juce_add_console_app(wildband_plugin_check PRODUCT_NAME wildband_plugin_check)
    target_sources(wildband_plugin_check PRIVATE tools/PluginCheck.cpp tools/WindowCapture.mm tools/NativeInput.mm src/KeyWatch.mm)
    target_compile_definitions(wildband_plugin_check PRIVATE JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_OPUS=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_USE_WEBP=0)
    target_link_libraries(wildband_plugin_check PRIVATE wildband_rings juce::juce_audio_utils "-framework AudioToolbox" juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# ---- RECEIVE authorisation under concurrency: the real plugin processor, in process (docs/p1/PLUGIN-RECEIVE.md). No network.
if(WILDBAND_PLUGIN)
    juce_add_console_app(wildband_receive_check PRODUCT_NAME wildband_receive_check)
    target_sources(wildband_receive_check PRIVATE tools/ReceiveCheck.cpp src/Radio.cpp src/KeyWatch.mm)
    wildband_identify(wildband_receive_check)
    target_compile_definitions(wildband_receive_check PRIVATE ${WILDBAND_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(wildband_receive_check PRIVATE juce::juce_audio_utils "-framework AudioToolbox"
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    target_link_libraries(wildband_receive_check PRIVATE wildband_rings)
endif()

# ---- PANIC in the plug-in (docs/p1/PANIC-FIX.md): the real processor, in process, on the local test stations. Run through tools/run_panic_check.sh.
if(WILDBAND_PLUGIN)
    juce_add_console_app(wildband_panic_check PRODUCT_NAME wildband_panic_check)
    target_sources(wildband_panic_check PRIVATE tools/PanicCheck.cpp src/Radio.cpp src/KeyWatch.mm)
    wildband_identify(wildband_panic_check)
    target_compile_definitions(wildband_panic_check PRIVATE ${WILDBAND_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(wildband_panic_check PRIVATE juce::juce_audio_utils "-framework AudioToolbox"
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    target_link_libraries(wildband_panic_check PRIVATE wildband_rings)
    target_compile_options(wildband_panic_check PRIVATE -fno-access-control)      # PI-05 reads the instrument's LOCAL buffer
endif()

# ---- the plugin's choices besides its parameters, and its state (docs/p1/RINGS-R8.md): the real processor and editor, in process. No network.
if(WILDBAND_PLUGIN)
    juce_add_console_app(wildband_state_check PRODUCT_NAME wildband_state_check)
    target_sources(wildband_state_check PRIVATE tools/StateCheck.cpp src/Radio.cpp src/KeyWatch.mm)
    wildband_identify(wildband_state_check)
    target_compile_definitions(wildband_state_check PRIVATE ${WILDBAND_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 WILDBAND_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    set_source_files_properties(tools/StateCheck.cpp PROPERTIES COMPILE_OPTIONS "-fno-access-control;-w")
    target_link_libraries(wildband_state_check PRIVATE wildband_rings juce::juce_audio_utils "-framework AudioToolbox"
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# ---- the plug-ins' editor (docs/p1/PLUGIN-UI.md): the real processor and editor in a real window, driven by mouse events. Run through tools/run_editor_check.sh.
if(WILDBAND_PLUGIN)
    juce_add_gui_app(wildband_editor_check PRODUCT_NAME wildband_editor_check)
    target_sources(wildband_editor_check PRIVATE tools/EditorCheck.cpp src/Radio.cpp src/KeyWatch.mm)
    wildband_identify(wildband_editor_check)
    target_compile_definitions(wildband_editor_check PRIVATE ${WILDBAND_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_APPLICATION_NAME_STRING="wildband_editor_check" JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
    set_source_files_properties(tools/EditorCheck.cpp PROPERTIES COMPILE_OPTIONS "-fno-access-control;-w")
    target_link_libraries(wildband_editor_check PRIVATE wildband_rings juce::juce_audio_utils "-framework AudioToolbox" juce::juce_recommended_config_flags)
    if(TARGET wildband_assets)
        target_link_libraries(wildband_editor_check PRIVATE wildband_assets)
        target_compile_definitions(wildband_editor_check PRIVATE WILDBAND_HAS_KNOB=1)
    endif()
endif()

# ---- per-cable DEPTH, operated with real mouse events (docs/p0/DEPTH-INTERACTION.md). Opens a window; not built by default.
juce_add_gui_app(wildband_depth_check PRODUCT_NAME wildband_depth_check)
set_target_properties(wildband_depth_check PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(wildband_depth_check PRIVATE tools/DepthCheck.cpp src/Radio.cpp src/KeyWatch.mm src/MicPermission.mm src/AudioIO.cpp tools/NativeInput.mm)
wildband_identify(wildband_depth_check)
target_compile_definitions(wildband_depth_check PRIVATE ${WILDBAND_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_APPLICATION_NAME_STRING="WILDBAND" JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
set_source_files_properties(tools/DepthCheck.cpp PROPERTIES COMPILE_OPTIONS "-fno-access-control;-w")    # this file only: on JUCE it changes what the text cache compares
target_link_libraries(wildband_depth_check PRIVATE juce::juce_audio_utils "-framework AudioToolbox" "-framework AVFoundation" "-framework CoreAudio" juce::juce_recommended_config_flags)

# ---- RP-12: the standalone loads settings saved before Rings (docs/p1/RINGS-R5.md). Shows no window; not built by default.
juce_add_gui_app(wildband_settings_check PRODUCT_NAME wildband_settings_check)
set_target_properties(wildband_settings_check PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(wildband_settings_check PRIVATE tools/SettingsCheck.cpp src/Radio.cpp src/KeyWatch.mm src/MicPermission.mm src/AudioIO.cpp)
wildband_identify(wildband_settings_check)
target_compile_definitions(wildband_settings_check PRIVATE ${WILDBAND_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 WILDBAND_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" JUCE_APPLICATION_NAME_STRING="WILDBAND" JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
set_source_files_properties(tools/SettingsCheck.cpp PROPERTIES COMPILE_OPTIONS "-fno-access-control;-w")
target_link_libraries(wildband_settings_check PRIVATE juce::juce_audio_utils "-framework AudioToolbox" "-framework AVFoundation" "-framework CoreAudio" juce::juce_recommended_config_flags)

# ---- G1 evidence tool: the real receiver, no audio device
juce_add_console_app(wildband_radio_probe PRODUCT_NAME wildband_radio_probe)
target_sources(wildband_radio_probe PRIVATE tools/RadioProbe.cpp src/Radio.cpp)
target_compile_definitions(wildband_radio_probe PRIVATE ${WILDBAND_DEFS})
target_link_libraries(wildband_radio_probe PRIVATE juce::juce_core "-framework AudioToolbox" juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# ---- receiver-level tuner tests: real Radio + Engine against tools/stream_test_server.py (tools/run_tuner_check.sh)
juce_add_console_app(wildband_tuner_check PRODUCT_NAME wildband_tuner_check)
target_sources(wildband_tuner_check PRIVATE tools/TunerCheck.cpp src/Radio.cpp)
target_compile_definitions(wildband_tuner_check PRIVATE ${WILDBAND_DEFS})
target_link_libraries(wildband_tuner_check PRIVATE juce::juce_core "-framework AudioToolbox" juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# ---- voice lab (docs/p0/VOICE-RESEARCH.md): level-matched renders of every candidate voice. No JUCE.
# Candidates that live in other repositories are compiled from there, in place; nothing of theirs is in this tree.
#   -DTAPESTRY_DIR=/path/to/vcv-tapestry    adds Wyrd's time/filter delay and Drift
#   -DRACK_SDK_DIR=/path/to/Rack-SDK        (with TAPESTRY_DIR) adds Korupt, which uses Rack SDK headers
add_executable(wildband_voice_lab research/VoiceLab.cpp)
target_compile_options(wildband_voice_lab PRIVATE -O2)
# routing-gain (docs/p2/ROUTING.md, A31): the probe's trim and output hook, and the demo patches. With the probe defined, the lab's
# korupt-port and loop-ab renders were byte-identical to auditions/p2-routing's (72 files, 2026-12-07)
target_compile_definitions(wildband_voice_lab PRIVATE WILDBAND_ENGINE_PROBE=1 WILDBAND_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
if(TAPESTRY_DIR)
    target_sources(wildband_voice_lab PRIVATE ${TAPESTRY_DIR}/src/dsp/generated/wyrd_core.cpp ${TAPESTRY_DIR}/src/dsp/generated/drift_core.cpp ${TAPESTRY_DIR}/src/dsp/generated/vultin.cpp)
    target_include_directories(wildband_voice_lab PRIVATE ${TAPESTRY_DIR}/src ${TAPESTRY_DIR}/src/dsp)
    target_compile_definitions(wildband_voice_lab PRIVATE WILDBAND_LAB_TAPESTRY=1)
    if(RACK_SDK_DIR)
        target_include_directories(wildband_voice_lab SYSTEM PRIVATE ${RACK_SDK_DIR}/include ${RACK_SDK_DIR}/dep/include)
        target_compile_definitions(wildband_voice_lab PRIVATE WILDBAND_LAB_RACK=1)
    endif()
endif()

# ---- engine tests: no JUCE
add_executable(wildband_tests tests/Tests.cpp)
target_compile_options(wildband_tests PRIVATE -Wall -Wextra)
foreach(target wildband_tests wildband_voice_lab wildband_tuner_check wildband_depth_check wildband_settings_check wildband_room WILDBAND)      # (the plugin and the RECEIVE check above)
    target_link_libraries(${target} PRIVATE wildband_rings)
endforeach()
enable_testing()
add_test(NAME wildband_tests COMMAND wildband_tests)
# ---- P1-R gates without JUCE (docs/p1/RINGS-PRODUCTION-PLAN.md)
add_executable(wildband_rings_tests tests/RingsTests.cpp)
target_compile_options(wildband_rings_tests PRIVATE -Wall -Wextra -fno-access-control)
target_compile_definitions(wildband_rings_tests PRIVATE WILDBAND_ENGINE_PROBE=1)      # RP-05's control hands VOICE BLEND's DRY one sample late (A57); the probe changes no sample
target_link_libraries(wildband_rings_tests PRIVATE wildband_rings)
add_test(NAME wildband_rings_tests COMMAND wildband_rings_tests)
# ---- ROOM, the filter, delay and reverb section (docs/p1/ROOM.md); not the microphone helper above
add_executable(wildband_room_section_tests tests/RoomSectionTests.cpp)
target_compile_options(wildband_room_section_tests PRIVATE -Wall -Wextra -fno-access-control)      # the tests read ROOM's gate and loop level
target_link_libraries(wildband_room_section_tests PRIVATE wildband_rings)
add_test(NAME wildband_room_section_tests COMMAND wildband_room_section_tests)
# ---- KORUPT, the port of Tapestry's Korupt (docs/p1/KORUPT.md): no JUCE, no Rack SDK
add_executable(wildband_korupt_tests tests/KoruptTests.cpp)
target_compile_options(wildband_korupt_tests PRIVATE -Wall -Wextra)
add_test(NAME wildband_korupt_tests COMMAND wildband_korupt_tests)
add_test(NAME korupt_no_rack COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/korupt_no_rack_check.sh)
add_executable(wildband_korupt_integration_tests tests/KoruptIntegrationTests.cpp)      # KORUPT in the engine (KORUPT.md section 8)
target_compile_options(wildband_korupt_integration_tests PRIVATE -Wall -Wextra)
target_link_libraries(wildband_korupt_integration_tests PRIVATE wildband_rings)
add_test(NAME wildband_korupt_integration_tests COMMAND wildband_korupt_integration_tests)
add_executable(wildband_korupt_report tests/KoruptReport.cpp)      # KORUPT's reports (KORUPT.md sections 4 and 8): figures, no thresholds, not a ctest
target_compile_options(wildband_korupt_report PRIVATE -Wall -Wextra)
# KQ-01: the port against the original, compiled in place from its repository with the Rack SDK's headers (both given, as for the voice lab)
if(TAPESTRY_DIR AND RACK_SDK_DIR)
    add_executable(wildband_korupt_reference tests/KoruptReference.cpp)
    target_include_directories(wildband_korupt_reference PRIVATE ${TAPESTRY_DIR}/src)
    target_include_directories(wildband_korupt_reference SYSTEM PRIVATE ${RACK_SDK_DIR}/include ${RACK_SDK_DIR}/dep/include)
    target_compile_options(wildband_korupt_reference PRIVATE -O2 -ffp-contract=off)
    add_test(NAME wildband_korupt_reference COMMAND wildband_korupt_reference)
endif()
# LOOP (docs/p1/LOOP.md): its tests (LQ-03, LQ-04, LP); and LQ-01, the port against the original, compiled in place from its repository (TAPESTRY_DIR alone: it needs no Rack)
add_executable(wildband_loop_tests tests/LoopTests.cpp)
target_compile_options(wildband_loop_tests PRIVATE -Wall -Wextra)
add_test(NAME wildband_loop_tests COMMAND wildband_loop_tests)
add_executable(wildband_loop_integration_tests tests/LoopIntegrationTests.cpp)      # LOOP in the engine (LOOP.md section 4)
target_compile_options(wildband_loop_integration_tests PRIVATE -Wall -Wextra)
target_link_libraries(wildband_loop_integration_tests PRIVATE wildband_rings)
add_test(NAME wildband_loop_integration_tests COMMAND wildband_loop_integration_tests)
# LI-01's renders with RD12's limit set by the test (A57): the probe's build, not a ctest; the instrument keeps +-4
add_executable(wildband_loop_integration_probe tests/LoopIntegrationTests.cpp)
target_compile_options(wildband_loop_integration_probe PRIVATE -Wall -Wextra)
target_compile_definitions(wildband_loop_integration_probe PRIVATE WILDBAND_ENGINE_PROBE=1)
target_link_libraries(wildband_loop_integration_probe PRIVATE wildband_rings)
add_executable(wildband_loop_editor_tests tests/LoopEditorTests.cpp)      # LOOP's waveform and splice editor (docs/p1/LOOP-EDITOR.md)
target_compile_options(wildband_loop_editor_tests PRIVATE -Wall -Wextra)
target_link_libraries(wildband_loop_editor_tests PRIVATE wildband_rings)
add_test(NAME wildband_loop_editor_tests COMMAND wildband_loop_editor_tests)
add_executable(wildband_routing_tests tests/RoutingTests.cpp)      # P2's routing (docs/p2/ROUTING.md)
target_compile_options(wildband_routing_tests PRIVATE -Wall -Wextra)
target_compile_definitions(wildband_routing_tests PRIVATE WILDBAND_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")      # the demo patches (section 7)
target_link_libraries(wildband_routing_tests PRIVATE wildband_rings)
add_test(NAME wildband_routing_tests COMMAND wildband_routing_tests)
add_executable(wildband_patch_edit_tests tests/PatchEditTests.cpp)      # the patch field's gestures (docs/p2/ROUTING.md, section 16.12)
target_compile_options(wildband_patch_edit_tests PRIVATE -Wall -Wextra)
add_test(NAME wildband_patch_edit_tests COMMAND wildband_patch_edit_tests)
if(TAPESTRY_DIR)
    add_executable(wildband_loop_reference tests/LoopReference.cpp)
    target_include_directories(wildband_loop_reference PRIVATE ${TAPESTRY_DIR}/src)
    target_compile_options(wildband_loop_reference PRIVATE -O2 -ffp-contract=off)
    add_test(NAME wildband_loop_reference COMMAND wildband_loop_reference)
endif()
# DRIFT (docs/p2/DRIFT-AUDIT.md): the generator's tests (DQ-03 to DQ-07); and DQ-01, the port's core against the original,
# Vult's C++ compiled in place from its repository with the same flags (TAPESTRY_DIR alone: it needs no Rack)
add_executable(wildband_drift_tests tests/DriftTests.cpp)
target_compile_options(wildband_drift_tests PRIVATE -Wall -Wextra)
add_test(NAME wildband_drift_tests COMMAND wildband_drift_tests)
if(TAPESTRY_DIR)
    add_executable(wildband_drift_reference tests/DriftReference.cpp ${TAPESTRY_DIR}/src/dsp/generated/drift_core.cpp ${TAPESTRY_DIR}/src/dsp/generated/vultin.cpp)
    target_include_directories(wildband_drift_reference PRIVATE ${TAPESTRY_DIR}/src)
    target_compile_options(wildband_drift_reference PRIVATE -O2 -ffp-contract=off)
    add_test(NAME wildband_drift_reference COMMAND wildband_drift_reference)
endif()
if(WILDBAND_PLUGIN)
    add_test(NAME wildband_state_check COMMAND wildband_state_check)
endif()
add_test(NAME build_identity COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/build_identity_check.sh)
add_test(NAME pinned_checkout COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/pinned_checkout_check.sh)
add_test(NAME rings_manifest COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/rings_manifest.py ${CMAKE_BINARY_DIR} ${EURORACK_DIR} --check)

# ---- optional: check Patch.h against TALORA's real Graph (private repository; not needed to build WILDBAND)
if(TALORA_DIR)
    add_executable(wildband_talora_parity tests/TaloraParity.cpp ${TALORA_DIR}/src/engine/Routing.cpp)
    target_include_directories(wildband_talora_parity PRIVATE ${TALORA_DIR}/src/engine)
    add_test(NAME wildband_talora_parity COMMAND wildband_talora_parity)
endif()
