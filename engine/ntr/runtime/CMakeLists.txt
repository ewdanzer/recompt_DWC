# ntr runtime: services for recompiled ARM9 code on top of the melonDS core.
add_library(ntr_runtime STATIC
  src/runtime.cpp
  src/swi.cpp
  src/nitro.cpp
  src/gx_match.cpp
  src/gx_stream.cpp
  src/melon_platform.cpp)
target_include_directories(ntr_runtime PUBLIC include PRIVATE src)
target_link_libraries(ntr_runtime PUBLIC melonds_core ntr_common)
if(EMSCRIPTEN)
  # ydie: a browser has no host stacks to switch between, so the game is WebAssembly that keeps nothing on one (flat.cpp).
  target_sources(ntr_runtime PRIVATE src/flat.cpp)
  target_compile_definitions(ntr_runtime PUBLIC NTR_FLAT=1 NTR_NO_NETWORK=1)
  target_link_libraries(ntr_runtime PUBLIC ntr_recomp)
else()
  target_sources(ntr_runtime PRIVATE src/fiber.cpp src/gl_between.cpp src/local_wireless.cpp src/instance_lan.cpp)
  target_link_libraries(ntr_runtime PRIVATE melonds_net)
endif()
