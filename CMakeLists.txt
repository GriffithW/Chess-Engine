cmake_minimum_required(VERSION 3.16)
project(ChessEngine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
# Default to an optimized build; engines are very slow in Debug
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(engine_core STATIC src/board.cpp src/movegen.cpp
  src/attacks.cpp src/uci.cpp src/search.cpp src/evaluate.cpp src/transpositiontable.cpp src/datagen.cpp src/nnue.cpp
  src/movepicker.cpp
  src/viriformat.cpp src/tbprobe_wrap.cpp
  src/history.cpp
  src/tb.cpp
  src/timemanager.cpp
  src/thread_pool.cpp)
option(NATIVE "Optimize for this PC's CPU" ON)
if(NATIVE AND NOT MSVC)
  target_compile_options(engine_core PUBLIC -march=native)
endif()
target_include_directories(engine_core PUBLIC src src/fathom)



add_executable(engine src/main.cpp)
target_link_libraries(engine PRIVATE engine_core)
target_compile_options(engine_core PRIVATE -Wframe-larger-than=65536)
# add_executable(exporter tools/export_features.cpp)
# target_link_libraries(exporter PRIVATE engine_core)


if(MSVC)
  target_compile_options(engine PRIVATE /W4)
else()
  target_compile_options(engine PRIVATE -Wall -Wextra)
endif()

if(MINGW)
  target_link_options(engine PRIVATE -static)
  # target_link_options(exporter PRIVATE -static)
endif()