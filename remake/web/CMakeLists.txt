# The remake's Godot extension built for the browser (web proof of milestone M0, docs/notes/remake-web.md).
# Configure with Emscripten (remake/web/build_gdext_web.sh does it): a side module the Godot web export can load.
cmake_minimum_required(VERSION 3.28)
project(DwcRemakeWeb LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(FetchContent)
set(GODOTCPP_API_VERSION 4.8 CACHE STRING "" FORCE)
set(GODOTCPP_TARGET template_debug CACHE STRING "" FORCE)
set(GODOTCPP_THREADS OFF CACHE BOOL "" FORCE)  # the single-threaded web export: no SharedArrayBuffer needed
set(GODOTCPP_DISABLE_EXCEPTIONS ON CACHE BOOL "" FORCE)
FetchContent_Declare(godot-cpp
  GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
  GIT_TAG 10.0.1-stable
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(godot-cpp)
target_compile_options(godot-cpp PRIVATE -w)

add_library(dwc_remake SHARED ../gdext/register_types.cpp ../gdext/remake_info.cpp)
target_link_libraries(dwc_remake PRIVATE godot::cpp)
# A side module, as godot-cpp's own web build makes it (tools/web.py): the name the .gdextension file gives.
target_link_options(dwc_remake PRIVATE -sSIDE_MODULE=1 -sWASM_BIGINT -sSUPPORT_LONGJMP=wasm)
set_target_properties(dwc_remake PROPERTIES PREFIX "lib" SUFFIX ".wasm" OUTPUT_NAME "dwc_remake.web.wasm32")
