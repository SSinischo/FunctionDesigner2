cmake_minimum_required(VERSION 3.22)

project(FunctionDesigner2 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(FD2_BUILD_PLUGIN "Build the JUCE plugin (VST3 + Standalone)" ON)
option(FD2_BUILD_TESTS "Build the core unit tests" ON)

# ---------------------------------------------------------------------------
# Core: the formula model, parser, compiler, renderer, edits and mutator.
# No JUCE dependency, so it can be unit-tested and reused by other front ends.
# ---------------------------------------------------------------------------
add_library(fd2_core STATIC
    src/core/Node.cpp
    src/core/Curve.cpp
    src/core/Layers.cpp
    src/core/Library.cpp
    src/core/Parser.cpp
    src/core/Printer.cpp
    src/core/Compiler.cpp
    src/core/Completion.cpp
    src/core/FFT.cpp
    src/core/HarmonicOps.cpp
    src/core/Renderer.cpp
    src/core/Sample.cpp
    src/core/Edits.cpp
    src/core/Document.cpp
    src/core/Mutator.cpp)

target_include_directories(fd2_core PUBLIC src)

if(MSVC)
    target_compile_options(fd2_core PRIVATE /W4 /utf-8 /permissive-)
    target_compile_definitions(fd2_core PUBLIC _USE_MATH_DEFINES NOMINMAX)
else()
    target_compile_options(fd2_core PRIVATE -Wall -Wextra)
endif()

if(FD2_BUILD_TESTS)
    enable_testing()
    add_executable(fd2_tests tests/CoreTests.cpp)
    target_link_libraries(fd2_tests PRIVATE fd2_core)
    if(MSVC)
        target_compile_options(fd2_tests PRIVATE /utf-8)
    endif()
    add_test(NAME core COMMAND fd2_tests)
endif()

# ---------------------------------------------------------------------------
# The plugin
# ---------------------------------------------------------------------------
if(FD2_BUILD_PLUGIN)
    add_subdirectory(external/JUCE)

    # The UI themes' typefaces (SIL Open Font License; see resources/fonts/licenses).
    file(GLOB FD2_FONT_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/*.ttf)
    juce_add_binary_data(fd2_fonts SOURCES ${FD2_FONT_FILES})
    set_target_properties(fd2_fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

    juce_add_plugin(FunctionDesigner2
        COMPANY_NAME "FunctionDesigner"
        BUNDLE_ID "com.functiondesigner.fd2"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Fdsn
        PLUGIN_CODE Fd2s
        FORMATS VST3 Standalone
        VST3_CATEGORIES Instrument Synth
        PRODUCT_NAME "FunctionDesigner2")

    set(FD2_PLUGIN_SOURCES
        src/engine/EffectsChain.cpp
        src/engine/SynthEngine.cpp
        src/plugin/PluginProcessor.cpp
        src/plugin/Parameters.cpp
        src/plugin/RenderService.cpp
        src/ui/Theme.cpp
        src/ui/PluginEditor.cpp
        src/ui/TopBar.cpp
        src/ui/FormulaBar.cpp
        src/ui/FormulaAutocomplete.cpp
        src/ui/PreviewPanel.cpp
        src/ui/HarmonicsView.cpp
        src/ui/Palette.cpp
        src/ui/PalettePreview.cpp
        src/ui/TreeEditor.cpp
        src/ui/LayersView.cpp
        src/ui/Inspector.cpp
        src/ui/ParamPanel.cpp
        src/ui/SynthPanel.cpp
        src/ui/MutateOverlay.cpp
        src/ui/ImportOverlay.cpp
        src/ui/Tips.cpp)

    target_sources(FunctionDesigner2 PRIVATE ${FD2_PLUGIN_SOURCES})

    target_compile_definitions(FunctionDesigner2 PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    if(MSVC)
        target_compile_options(FunctionDesigner2 PRIVATE /utf-8)
    endif()

    target_link_libraries(FunctionDesigner2
        PRIVATE
            fd2_core
            fd2_fonts
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------
# Headless smoke test of the real plugin code: audio, edits, state and the
# editor (rendered offscreen to PNG snapshots).
# ---------------------------------------------------------------------------
if(FD2_BUILD_PLUGIN AND FD2_BUILD_TESTS)
    juce_add_console_app(fd2_plugin_smoke PRODUCT_NAME "fd2_plugin_smoke")
    target_sources(fd2_plugin_smoke PRIVATE tests/PluginSmokeTest.cpp ${FD2_PLUGIN_SOURCES})
    target_include_directories(fd2_plugin_smoke PRIVATE src)
    target_compile_definitions(fd2_plugin_smoke PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_PLUGINHOST_VST3=1
        "FD2_VST3_PATH=\"${CMAKE_CURRENT_BINARY_DIR}/FunctionDesigner2_artefacts/$<CONFIG>/VST3/FunctionDesigner2.vst3\""
        "JucePlugin_Name=\"FunctionDesigner2\"")
    add_dependencies(fd2_plugin_smoke FunctionDesigner2_VST3)
    if(MSVC)
        target_compile_options(fd2_plugin_smoke PRIVATE /utf-8)
    endif()
    target_link_libraries(fd2_plugin_smoke
        PRIVATE
            fd2_core
            fd2_fonts
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    # Screenshots for the user guide (docs/user-guide/images). Only built when asked for
    # (cmake --build <dir> --target fd2_doc_shots); see docs/user-guide/MAINTAINING_THE_USER_GUIDE.md.
    juce_add_console_app(fd2_doc_shots PRODUCT_NAME "fd2_doc_shots")
    set_target_properties(fd2_doc_shots PROPERTIES EXCLUDE_FROM_ALL TRUE)
    target_sources(fd2_doc_shots PRIVATE tests/DocScreenshots.cpp ${FD2_PLUGIN_SOURCES})
    target_include_directories(fd2_doc_shots PRIVATE src)
    target_compile_definitions(fd2_doc_shots PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        "JucePlugin_Name=\"FunctionDesigner2\"")
    if(MSVC)
        target_compile_options(fd2_doc_shots PRIVATE /utf-8)
    endif()
    target_link_libraries(fd2_doc_shots
        PRIVATE
            fd2_core
            fd2_fonts
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    # Screenshots of every UI theme side by side, plus the logo (cmake --build <dir> --target fd2_theme_shots).
    juce_add_console_app(fd2_theme_shots PRODUCT_NAME "fd2_theme_shots")
    set_target_properties(fd2_theme_shots PROPERTIES EXCLUDE_FROM_ALL TRUE)
    target_sources(fd2_theme_shots PRIVATE tests/ThemeShots.cpp ${FD2_PLUGIN_SOURCES})
    target_include_directories(fd2_theme_shots PRIVATE src)
    target_compile_definitions(fd2_theme_shots PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        "JucePlugin_Name=\"FunctionDesigner2\"")
    if(MSVC)
        target_compile_options(fd2_theme_shots PRIVATE /utf-8)
    endif()
    target_link_libraries(fd2_theme_shots
        PRIVATE
            fd2_core
            fd2_fonts
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
