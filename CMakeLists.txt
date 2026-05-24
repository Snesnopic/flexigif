cmake_minimum_required(VERSION 3.12)
project(flexigif CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Target: flexigif_core (Static Library)
# ---------------------------------------------------------------------------
add_library(flexigif_core STATIC
    core/BinaryInputBuffer.hpp core/BinaryInputBuffer.cpp
    core/Compress.hpp          core/Compress.cpp
    core/GifImage.hpp          core/GifImage.cpp
    core/LzwDecoder.hpp        core/LzwDecoder.cpp
    core/LzwEncoder.hpp        core/LzwEncoder.cpp
)

target_include_directories(flexigif_core PUBLIC core)

if(MSVC)
    target_compile_options(flexigif_core PRIVATE /O2 /Oi /Ot /EHsc /W4)
else()
    target_compile_options(flexigif_core PRIVATE -O3 -Wall -Wextra)
endif()

# ---------------------------------------------------------------------------
# Target: flexigif (CLI Executable)
# ---------------------------------------------------------------------------
add_executable(flexigif cli/flexiGIF.cpp)

target_link_libraries(flexigif PRIVATE flexigif_core)

if(MSVC)
    target_compile_options(flexigif PRIVATE /O2 /Oi /Ot /EHsc /W4)
else()
    target_compile_options(flexigif PRIVATE -O3 -Wall -Wextra)
endif()
