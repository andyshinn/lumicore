cmake_minimum_required(VERSION 3.22)

# FastLED 3.10.10. Not through the component manager: it hashes a file in FastLED's wiki submodule
# that holds a path of the local machine, so the lock file would only work where it was made.
include(FetchContent)
set(fastled_dir ${CMAKE_BINARY_DIR}/_deps/FastLED)  # the folder name is the component name
FetchContent_Populate(fastled QUIET
    URL https://github.com/FastLED/FastLED/archive/5e831b8203bc9237394f7f5b01b1a2ca40740e81.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_DIR ${fastled_dir}
    BINARY_DIR ${CMAKE_BINARY_DIR}/_deps/fastled-build
    SUBBUILD_DIR ${CMAKE_BINARY_DIR}/_deps/fastled-subbuild)
list(APPEND EXTRA_COMPONENT_DIRS ${fastled_dir})

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# One lock file per chip, so switching targets does not rewrite it.
idf_build_set_property(DEPENDENCIES_LOCK "dependencies.lock.${IDF_TARGET}")

project(lumicore)
