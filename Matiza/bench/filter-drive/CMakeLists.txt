# Benchmark do drive e do filtro Ladder (RF29). Projeto separado do plugin. Rodar nesta pasta:
#   cmake -B build
#   cmake --build build --config Release
#   build/Release/FilterDriveBench.exe
cmake_minimum_required(VERSION 3.22)
project(FilterDriveBench CXX)
set(CMAKE_CXX_STANDARD 20)

set(MATIZA_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
add_executable(FilterDriveBench FilterDriveBench.cpp)
target_include_directories(FilterDriveBench PRIVATE "${MATIZA_SRC}")
