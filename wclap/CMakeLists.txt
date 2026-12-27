# SmartPedal as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations. Submodule: modules/eigen.
cmake_minimum_required(VERSION 3.25)
project(smart-pedal-wclap VERSION 1.5 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="SmartPedal" JucePlugin_Desc="SmartPedal" JucePlugin_Manufacturer="GuitarML"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(BUNDLE "${CMAKE_BINARY_DIR}/smart-pedal.wclap")

# Eigen has SSE code and none for WebAssembly. Emscripten has these intrinsics on WebAssembly's 128 bit, as plain headers that
# wasi-sdk's clang takes as well.
set(SSE "${CIRCUIT_FORGE_ROOT}/.toolchains/emsdk-7.0.0/upstream/emscripten/system/include/compat")
foreach(header xmmintrin emmintrin pmmintrin tmmintrin smmintrin)
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/sse/${header}.h" CONTENT "#include \"${SSE}/${header}.h\"\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/sse/mmintrin.h" CONTENT "// Eigen includes the MMX header and uses nothing of it\n")

set(SOURCES)
foreach(name Activations Convolution ConvolutionLayer ConvolutionStack PluginProcessor WaveNet WaveNetLoader)
    list(APPEND SOURCES "${ROOT}/src/${name}.cpp")
endforeach()
set(MODELS "${ROOT}/models/bluesJR_clean.json" "${ROOT}/models/bluesJr_fullD2.json" "${ROOT}/models/ts9_fullD.json")

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    set(FONTS "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf" "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans-Bold.ttf")
    circuit_forge_binary_data(WEB_FONTS WebFonts ${FONTS})
    set(PICTURES)
    foreach(name background_off.jpg background_on.jpg background_on_blue.jpg footswitch_down.png footswitch_up.png knob_hex.png)
        list(APPEND PICTURES "${ROOT}/resources/${name}")
    endforeach()
    circuit_forge_binary_data(BINARY_DATA BinaryData ${MODELS} ${PICTURES})
    add_executable(smart_pedal_editor editor.cpp ${SOURCES} "${ROOT}/src/PluginEditor.cpp" "${ROOT}/src/myLookAndFeel.cpp" ${WEB_FONTS} ${BINARY_DATA})
    set(TARGET smart_pedal_editor)
else()
    circuit_forge_binary_data(BINARY_DATA BinaryData ${MODELS})
    add_executable(smart_pedal_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp" ${SOURCES} ${BINARY_DATA})
    target_compile_definitions(smart_pedal_module PRIVATE SMARTPEDAL_HEADLESS=1)
    set(TARGET smart_pedal_module)
endif()
target_include_directories(${TARGET} PRIVATE . shim/src "${CMAKE_BINARY_DIR}/sse" "${CMAKE_CURRENT_BINARY_DIR}/generated" "${ROOT}/src"
    "${ROOT}/modules/eigen")
target_compile_definitions(${TARGET} PRIVATE __SSE__=1 __SSE2__=1 __SSE3__=1 __SSSE3__=1 __SSE4_1__=1 SMARTPEDAL_BUNDLED_MODELS=1 SMARTPEDAL_WEB=1)
target_compile_options(${TARGET} PRIVATE -w)
target_link_libraries(${TARGET} PRIVATE circuit_forge_juce)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    circuit_forge_editor(${TARGET} BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    circuit_forge_module(${TARGET} BUNDLE "${BUNDLE}")
endif()
