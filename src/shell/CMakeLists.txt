#   cmake -S src/shell -B build/pc -G Ninja            one program for both releases of the game
cmake_minimum_required(VERSION 3.20)
project(Atlantis CXX RC)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
string(APPEND CMAKE_CXX_FLAGS_RELEASE " -g1")          # line numbers for crash reports; packaging takes them out
find_package(SDL3 REQUIRED CONFIG)
add_subdirectory(../render render)

# The game's own code is built twice: the releases have their data in different places and differ in some rules (at() and ATLANTIS_EU in src/native).
# Each build has namespaces of its own, so both fit into one program; start.cpp picks one by the player's disc.
file(GLOB game CONFIGURE_DEPENDS ../native/*.cpp *.cpp)
list(FILTER game EXCLUDE REGEX "/(start|cd|chd)\\.cpp$")
foreach(region usa eu)
  add_library(game_${region} OBJECT ${game})
  target_compile_features(game_${region} PRIVATE cxx_std_20)
  target_include_directories(game_${region} PRIVATE ../media)
  target_compile_definitions(game_${region} PRIVATE atl=atl_${region} shell=shell_${region} snd=snd_${region})
  target_link_libraries(game_${region} PRIVATE atlantis_render SDL3::SDL3-static)
endforeach()
target_compile_definitions(game_eu PRIVATE ATLANTIS_EU=1)

add_executable(Atlantis WIN32 start.cpp cd.cpp chd.cpp program.rc ../media/movie.cpp ../media/bank.cpp ../media/synth.cpp)
set_source_files_properties(program.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/program.manifest;${CMAKE_CURRENT_SOURCE_DIR}/version.h")
target_compile_features(Atlantis PRIVATE cxx_std_20)
target_link_libraries(Atlantis PRIVATE game_usa game_eu atlantis_render SDL3::SDL3-static lzma z zstd ws2_32 bcrypt comctl32 comdlg32 ole32 shell32 uuid)
target_link_options(Atlantis PRIVATE -static)           # one file, no DLLs beside it. Its symbols stay in it: packaging takes them out
