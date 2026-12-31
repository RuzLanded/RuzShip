cmake_minimum_required(VERSION 3.16)
if (POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)      # no warning about the dates in the raylib archive
endif()
project(RuzShip LANGUAGES C CXX)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_executable(ruzship ${SOURCES})
if (WIN32)
    enable_language(RC)
    target_sources(ruzship PRIVATE src/ruzship.rc)       # the icon
    set_source_files_properties(src/ruzship.rc PROPERTIES
        COMPILE_OPTIONS "-I${CMAKE_SOURCE_DIR}/src" OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/src/ruzship.ico")
endif()

# The game is made with raylib 6.2. If it is not installed, it is downloaded and built along.
find_package(raylib 6.2 QUIET)
if (NOT raylib_FOUND)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(raylib URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz)
    FetchContent_MakeAvailable(raylib)
endif()

target_link_libraries(ruzship PRIVATE raylib)
if (WIN32)
    target_link_libraries(ruzship PRIVATE opengl32 gdi32 winmm mfplat mfreadwrite mfuuid ole32 shell32)
endif()
if (MINGW)
    target_link_options(ruzship PRIVATE -static)
endif()

# Next to the assets folder, so a double click starts it.
set_target_properties(ruzship PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}")