cmake_minimum_required(VERSION 3.22)

# Until Flexifi's ESP-IDF branch is published, point FLEXIFI_PATH at a local checkout of it.
if(DEFINED ENV{FLEXIFI_PATH})
    list(APPEND EXTRA_COMPONENT_DIRS "$ENV{FLEXIFI_PATH}")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# One lock file per chip, so switching targets does not rewrite it.
idf_build_set_property(DEPENDENCIES_LOCK "dependencies.lock.${IDF_TARGET}")

project(lumicore)
