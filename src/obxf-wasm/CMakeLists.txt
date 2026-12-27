# Headless OB-Xf WebAssembly target (GPL-3.0-or-later)
# Added by Signals & Sorcery. Zero libs/JUCE code is compiled.
# Independent headless WebAssembly port not affiliated with or endorsed by Surge Synth Team or Oberheim.

project(obxf-wasm)

add_executable(obxf_headless
  obxf_wasm_abi.cpp
)

# Place wasm-compat-include FIRST so clean-room headless shims resolve before desktop JUCE headers.
target_include_directories(obxf_headless PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/wasm-compat-include"
  "${CMAKE_SOURCE_DIR}/src"
  "${CMAKE_SOURCE_DIR}/src/core"
  "${CMAKE_SOURCE_DIR}/src/engine"
  "${CMAKE_SOURCE_DIR}/src/parameter"
)

target_link_libraries(obxf_headless PRIVATE
  fmt::fmt
  simde
  sst-cpputils
  sst-basic-blocks
)

set(OBXF_WASM_SOURCE_COMMIT "unknown" CACHE STRING
  "Commit of obxf-wasm-headless this module is built from")
set(OBXF_WASM_SOURCE_URL "https://github.com/signalsandsorcery/obxf-wasm-headless" CACHE STRING
  "Public repository holding this module's Corresponding Source")

target_compile_definitions(obxf_headless PRIVATE
  OBXF_HEADLESS=1
  OBXF_WASM_SOURCE_COMMIT="${OBXF_WASM_SOURCE_COMMIT}"
  OBXF_WASM_SOURCE_URL="${OBXF_WASM_SOURCE_URL}"
)

target_compile_options(obxf_headless PRIVATE
  -O3
  -Wno-unused-function
  -Wno-deprecated-pragma
)

if(EMSCRIPTEN)
  target_compile_options(obxf_headless PRIVATE
    -msimd128
    -fwasm-exceptions
  )

  set_target_properties(obxf_headless PROPERTIES
    OUTPUT_NAME "obxf_headless"
    SUFFIX ".mjs"
  )

  target_link_options(obxf_headless PRIVATE
    -O3
    -msimd128
    -fwasm-exceptions
    -sINITIAL_MEMORY=33554432
    -sALLOW_MEMORY_GROWTH=0
    -sSTACK_SIZE=2097152
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createObxfHeadless
    -sENVIRONMENT=web,webview,worker,worklet,node
    -sNO_EXIT_RUNTIME=1
    -sFILESYSTEM=0
    -sEXPORTED_FUNCTIONS=['_malloc','_free','_wasm_synth_get_block_size','_wasm_synth_create','_wasm_synth_destroy','_wasm_synth_stage_asset','_wasm_synth_refresh_assets','_wasm_synth_set_polyphony','_wasm_synth_load_preset','_wasm_synth_midi_event','_wasm_synth_process_32','_wasm_synth_source_info','_wasm_synth_last_error']
    -sEXPORTED_RUNTIME_METHODS=['HEAPF32','HEAPU8','stringToUTF8','lengthBytesUTF8','UTF8ToString']
  )

  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/obxf_headless.worklet.mjs"
    "${CMAKE_CURRENT_BINARY_DIR}/obxf_headless.worklet.mjs"
    COPYONLY
  )
endif()
