# Core tests that need no ROM. From FFCCEOT-Recomp's tests/CMakeLists.txt; the FFCC game, UI and Wii tests are not
# vendored (see ../UPSTREAM.md).

add_executable(test_common test_common.cpp)
target_link_libraries(test_common PRIVATE ntr_common)
add_test(NAME common COMMAND test_common)

# ydie: the recompiler's analysis on hand-assembled code (jump-table bounds).
add_executable(test_recomp_tables test_recomp_tables.cpp)
target_link_libraries(test_recomp_tables PRIVATE ntr_recomp)
add_test(NAME recomp_tables COMMAND test_recomp_tables)

add_executable(test_recomp_regions test_recomp_regions.cpp)
target_link_libraries(test_recomp_regions PRIVATE ntr_recomp)
add_test(NAME recomp_regions COMMAND test_recomp_regions)

# Frame interpolation's stream matching and blending (no melonDS or game data needed).
add_executable(test_gx test_gx.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../runtime/src/gx_match.cpp)
target_include_directories(test_gx PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../runtime/src)
add_test(NAME gx COMMAND test_gx)

# What the DS sees of the host's buttons (taps, mashing) against a game that reads them every second frame.
add_executable(test_input test_input.cpp)
target_include_directories(test_input PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../runtime/src)
add_test(NAME input COMMAND test_input)

# ydie: the 3D rendering thread against VCOUNT writes (../melonds/CMakeLists.txt, GPU3D_Soft.cpp). No threads in the
# browser's build.
if(NOT EMSCRIPTEN)
  add_executable(test_render_thread test_render_thread.cpp)
  target_link_libraries(test_render_thread PRIVATE ntr_runtime melonds_core)
  target_compile_definitions(test_render_thread PRIVATE
    NTR_GPU3D_SOFT_CPP="${PROJECT_BINARY_DIR}/engine/ntr/melonds/melonds_patched/GPU3D_Soft.cpp")
  if(NOT MSVC)
    target_compile_options(test_render_thread PRIVATE -w -fwrapv)
  endif()
  add_test(NAME render_thread COMMAND test_render_thread)
  set_tests_properties(render_thread PROPERTIES TIMEOUT 60)
endif()

# Differential test of the recompiler: random ARM/Thumb instructions, recompiled C vs Unicorn's ARM946 model.
# Needs a Python with unicorn (tools/setup_dev_venv.sh makes .venv) and clang on PATH.
set(NTR_DIFFTEST_PYTHON "${PROJECT_SOURCE_DIR}/.venv/bin/python" CACHE FILEPATH "Python interpreter with the unicorn module")
set(NTR_DIFFTEST_COUNT 300 CACHE STRING "Difftest cases per instruction category")
if(EXISTS "${NTR_DIFFTEST_PYTHON}")
  add_test(NAME difftest
           COMMAND "${NTR_DIFFTEST_PYTHON}" -I ${CMAKE_CURRENT_SOURCE_DIR}/difftest/difftest.py
                   --recomp $<TARGET_FILE:ntr-recomp> --count ${NTR_DIFFTEST_COUNT})
  set_tests_properties(difftest PROPERTIES TIMEOUT 1800)
  # The same for the WebAssembly the browser version runs.
  find_program(NTR_NODE node)
  if(NTR_NODE)
    add_test(NAME difftest_wasm
             COMMAND "${NTR_DIFFTEST_PYTHON}" -I ${CMAKE_CURRENT_SOURCE_DIR}/difftest/difftest.py
                     --recomp $<TARGET_FILE:ntr-recomp> --count ${NTR_DIFFTEST_COUNT} --wasm)
    set_tests_properties(difftest_wasm PROPERTIES TIMEOUT 1800)
  endif()
else()
  message(WARNING "No Python with unicorn at ${NTR_DIFFTEST_PYTHON}: the difftest is not registered "
                  "(run tools/setup_dev_venv.sh, or set NTR_DIFFTEST_PYTHON)")
endif()
