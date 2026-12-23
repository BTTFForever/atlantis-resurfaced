# The renderer, a library for the game.
cmake_minimum_required(VERSION 3.20)
project(AtlantisRender CXX)
find_program(GLSLC glslc REQUIRED)
set(made)
foreach(s scene.vert scene.frag screen.vert screen.frag)
  string(REPLACE "." "_" n ${s})
  add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${s}.h DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${s} VERBATIM
    COMMAND ${GLSLC} --target-env=vulkan1.3 -O -mfmt=num -o ${s}.inc ${CMAKE_CURRENT_SOURCE_DIR}/${s}
    COMMAND ${CMAKE_COMMAND} -DIN=${s}.inc -DOUT=${s}.h -DNAME=${n} -P ${CMAKE_CURRENT_SOURCE_DIR}/embed.cmake)
  list(APPEND made ${CMAKE_CURRENT_BINARY_DIR}/${s}.h)
endforeach()
add_library(atlantis_render STATIC reader.cpp vulkan.cpp ${made})
target_include_directories(atlantis_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_compile_features(atlantis_render PUBLIC cxx_std_20)
target_compile_options(atlantis_render PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
