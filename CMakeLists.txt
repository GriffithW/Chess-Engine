cmake_minimum_required(VERSION 3.16)
project(ChessEngine CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Default to an optimized build; engines are very slow in Debug
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(engine src/main.cpp src/board.cpp src/movegen.cpp
  src/attacks.cpp src/uci.cpp src/search.cpp src/evaluate.cpp src/transpositiontable.cpp)

if(MSVC)
  target_compile_options(engine PRIVATE /W4)
else()
  target_compile_options(engine PRIVATE -Wall -Wextra)
endif()

if(MINGW)
  target_link_options(engine PRIVATE -static)
endif()