
cmake_minimum_required(VERSION 3.16)

project(MeshCache
    VERSION 1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# Reusable project code
add_library(mesh_cache_lib
    src/hash.cpp
    src/content_store.cpp
    src/protocol.cpp
    src/tcp_utils.cpp
    src/tcp_server.cpp
    src/tcp_client.cpp
)

target_include_directories(mesh_cache_lib PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(mesh_cache_lib PUBLIC
    OpenSSL::Crypto
    Threads::Threads
)

target_compile_options(mesh_cache_lib PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

# Main executable
add_executable(mesh-cache
    src/main.cpp
)

target_link_libraries(mesh-cache PRIVATE
    mesh_cache_lib
)

# Testing
enable_testing()

add_executable(test_race
    tests/test_race.cpp
)

target_link_libraries(test_race PRIVATE
    mesh_cache_lib
)

add_test(NAME RaceConditionTest COMMAND test_race)
