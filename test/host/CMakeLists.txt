# Tests for code without ESP-IDF calls, built once with each chip's pin rules.
cmake_minimum_required(VERSION 3.22)
project(lumicore_host_tests CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
enable_testing()

# Keep at the version in dependencies.lock.*.
include(FetchContent)
FetchContent_Declare(ArduinoJson
    URL https://github.com/bblanchon/ArduinoJson/releases/download/v7.4.3/ArduinoJson-v7.4.3.h
    URL_HASH SHA256=ab5fbb8268b846b5f4bc5a5fee11bb2c96f7b8b846f5bef6540afb6a9cc76a5b
    DOWNLOAD_NAME ArduinoJson.h
    DOWNLOAD_NO_EXTRACT TRUE)
FetchContent_MakeAvailable(ArduinoJson)

set(components ${CMAKE_CURRENT_SOURCE_DIR}/../../components)
foreach(chip ESP32 ESP32S3)
    set(test config_codec_${chip})
    add_executable(${test} test_config_codec.cpp ${components}/lc_storage/src/config_codec.cpp)
    target_include_directories(${test} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${components}/lc_core/include ${components}/lc_storage/src)
    target_include_directories(${test} SYSTEM PRIVATE ${arduinojson_SOURCE_DIR})
    target_compile_definitions(${test} PRIVATE CONFIG_IDF_TARGET_${chip}=1)
    target_compile_options(${test} PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined)
    target_link_options(${test} PRIVATE -fsanitize=address,undefined)
    add_test(NAME ${test} COMMAND ${test})
endforeach()
