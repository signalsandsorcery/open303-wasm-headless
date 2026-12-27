# Open303 Headless WebAssembly target (MIT License)
# Upstream DSP Copyright (c) 2009 Robin Schmidt (MIT License).
# Headless WebAssembly wrapper Copyright (c) 2026 Signals & Sorcery contributors (MIT License).

set(OPEN303_ROOT "${CMAKE_SOURCE_DIR}")
set(OPEN303_DSP_DIR "${OPEN303_ROOT}/Source/DSPCode")

set(OPEN303_DSP_SOURCES
  ${OPEN303_DSP_DIR}/fft4g.c
  ${OPEN303_DSP_DIR}/GlobalFunctions.cpp
  ${OPEN303_DSP_DIR}/rosic_AcidPattern.cpp
  ${OPEN303_DSP_DIR}/rosic_AcidSequencer.cpp
  ${OPEN303_DSP_DIR}/rosic_AnalogEnvelope.cpp
  ${OPEN303_DSP_DIR}/rosic_BiquadFilter.cpp
  ${OPEN303_DSP_DIR}/rosic_BlendOscillator.cpp
  ${OPEN303_DSP_DIR}/rosic_Complex.cpp
  ${OPEN303_DSP_DIR}/rosic_DecayEnvelope.cpp
  ${OPEN303_DSP_DIR}/rosic_EllipticQuarterBandFilter.cpp
  ${OPEN303_DSP_DIR}/rosic_FourierTransformerRadix2.cpp
  ${OPEN303_DSP_DIR}/rosic_FunctionTemplates.cpp
  ${OPEN303_DSP_DIR}/rosic_LeakyIntegrator.cpp
  ${OPEN303_DSP_DIR}/rosic_MidiNoteEvent.cpp
  ${OPEN303_DSP_DIR}/rosic_MipMappedWaveTable.cpp
  ${OPEN303_DSP_DIR}/rosic_NumberManipulations.cpp
  ${OPEN303_DSP_DIR}/rosic_OnePoleFilter.cpp
  ${OPEN303_DSP_DIR}/rosic_Open303.cpp
  ${OPEN303_DSP_DIR}/rosic_RealFunctions.cpp
  ${OPEN303_DSP_DIR}/rosic_TeeBeeFilter.cpp
)

add_library(open303_dsp STATIC ${OPEN303_DSP_SOURCES})
target_include_directories(open303_dsp PUBLIC ${OPEN303_DSP_DIR})
set_target_properties(open303_dsp PROPERTIES
  CXX_STANDARD 98
  CXX_STANDARD_REQUIRED OFF
)
target_compile_options(open303_dsp PRIVATE
  -O3
  -Wno-deprecated-register
)

add_executable(open303_headless
  ${CMAKE_CURRENT_SOURCE_DIR}/open303_wasm_abi.cpp
)

set_target_properties(open303_headless PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED ON
)

target_link_libraries(open303_headless PRIVATE open303_dsp)

set(OPEN303_WASM_SOURCE_COMMIT "unknown" CACHE STRING "Source git commit for wasm_synth_source_info()")
set(OPEN303_WASM_SOURCE_URL "https://github.com/signalsandsorcery/open303-wasm-headless" CACHE STRING
  "Source repository URL for wasm_synth_source_info()")

target_compile_definitions(open303_headless PRIVATE
  OPEN303_WASM_SOURCE_COMMIT="${OPEN303_WASM_SOURCE_COMMIT}"
  OPEN303_WASM_SOURCE_URL="${OPEN303_WASM_SOURCE_URL}"
)

target_compile_options(open303_headless PRIVATE -O3)

if(EMSCRIPTEN)
  target_compile_options(open303_dsp PRIVATE -msimd128)
  target_compile_options(open303_headless PRIVATE -msimd128)

  set_target_properties(open303_headless PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    OUTPUT_NAME "open303_headless"
    SUFFIX ".mjs"
  )

  target_link_options(open303_headless PRIVATE
    -O3
    -msimd128
    -sINITIAL_MEMORY=16777216
    -sALLOW_MEMORY_GROWTH=0
    -sSTACK_SIZE=1048576
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createOpen303Headless
    -sENVIRONMENT=web,webview,worker,worklet,node
    -sNO_EXIT_RUNTIME=1
    -sFILESYSTEM=0
    -sEXPORTED_FUNCTIONS=['_malloc','_free','_wasm_synth_get_block_size','_wasm_synth_create','_wasm_synth_destroy','_wasm_synth_stage_asset','_wasm_synth_refresh_assets','_wasm_synth_set_polyphony','_wasm_synth_load_preset','_wasm_synth_midi_event','_wasm_synth_process_32','_wasm_synth_source_info','_wasm_synth_last_error']
    -sEXPORTED_RUNTIME_METHODS=['HEAPF32','HEAPU8','stringToUTF8','lengthBytesUTF8','UTF8ToString']
  )

  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/open303_headless.worklet.mjs
    ${CMAKE_BINARY_DIR}/open303_headless.worklet.mjs
    COPYONLY
  )
endif()
