# The frontend: SDL3 window, sound and input around the ntr runtime (build/<preset>/dwc-native).
add_library(dwc_app STATIC video.cpp audio.cpp input.cpp clock.cpp save.cpp control.cpp)
target_include_directories(dwc_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(dwc_app PUBLIC ntr_runtime SDL3::SDL3-static)

add_executable(dwc-native main.cpp)
target_link_libraries(dwc-native PRIVATE dwc_app ydie_host)
set_target_properties(dwc-native PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
