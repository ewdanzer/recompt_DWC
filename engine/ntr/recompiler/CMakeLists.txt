add_library(ntr_recomp STATIC
  src/analysis.cpp
  src/decode.cpp
  src/emit.cpp
  src/emit_wasm.cpp
  src/program.cpp
)
# (runtime/include: recomp/wasm.hpp needs the layout of NtrCpu.)
target_include_directories(ntr_recomp PUBLIC include ../runtime/include)
target_link_libraries(ntr_recomp PUBLIC ntr_common)

add_executable(ntr-recomp src/main.cpp)
target_link_libraries(ntr-recomp PRIVATE ntr_recomp)
