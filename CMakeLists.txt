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

add_executable(mesh-cache
    src/main.cpp
    src/hash.cpp
    src/content_store.cpp
    src/protocol.cpp
    src/tcp_utils.cpp
    src/tcp_server.cpp
    src/tcp_client.cpp
)

target_include_directories(mesh-cache PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(mesh-cache PRIVATE
    OpenSSL::Crypto
    Threads::Threads
)

target_compile_options(mesh-cache PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
