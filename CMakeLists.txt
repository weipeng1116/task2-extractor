cmake_minimum_required(VERSION 3.16)
project(task2-extractor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── nlohmann/json (bundled single header) ──
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json INTERFACE include)
# nlohmann/json.hpp is at: include/nlohmann/json.hpp

# ── extractor library (header-only) ──
add_library(extractor INTERFACE)
target_include_directories(extractor INTERFACE include)
target_link_libraries(extractor INTERFACE nlohmann_json)

# ── main executable ──
add_executable(task2-extractor src/main.cpp)
target_link_libraries(task2-extractor PRIVATE extractor)
