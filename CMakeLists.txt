cmake_minimum_required(VERSION 3.16)

project(MeshCache
    VERSION 1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find OpenSSL
find_package(OpenSSL REQUIRED)

# Create executable
add_executable(mesh-cache
    src/main.cpp
    src/hash.cpp
    src/content_store.cpp
)

# Include directory
target_include_directories(mesh-cache PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

# Link OpenSSL's cryptographic library
target_link_libraries(mesh-cache PRIVATE
    OpenSSL::Crypto
)

# Compiler warnings
target_compile_options(mesh-cache PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
