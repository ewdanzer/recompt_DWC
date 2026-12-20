# ntr core (recompiler, runtime, common), vendored from FFCCEOT-Recomp: see UPSTREAM.md.
# This file is ours; it replaces the parts of FFCC's top-level, tools/ and tests/ CMakeLists that build the core.

add_subdirectory(common)
add_subdirectory(recompiler)

add_executable(rominfo tools/rominfo/main.cpp)
target_link_libraries(rominfo PRIVATE ntr_common)

if(YDIE_BUILD_RUNTIME)
  add_subdirectory(melonds)
  add_subdirectory(runtime)
endif()

if(YDIE_BUILD_TESTS)
  add_subdirectory(tests)
endif()
