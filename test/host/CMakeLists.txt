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

function(lc_test name chip)  # remaining arguments: sources
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${components}/lc_core/include
        ${components}/lc_storage/src ${components}/lc_http/src ${components}/lc_net/src)
    target_include_directories(${name} SYSTEM PRIVATE ${arduinojson_SOURCE_DIR})
    target_compile_definitions(${name} PRIVATE CONFIG_IDF_TARGET_${chip}=1)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined)
    target_link_options(${name} PRIVATE -fsanitize=address,undefined)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

foreach(chip ESP32 ESP32S3)
    lc_test(config_codec_${chip} ${chip}
        test_config_codec.cpp ${components}/lc_storage/src/config_codec.cpp)
endforeach()
lc_test(state_patch ESP32
    ${components}/lc_http/test/test_state_patch.cpp ${components}/lc_http/src/state_patch.cpp)
lc_test(json_text ESP32
    ${components}/lc_http/test/test_json_text.cpp ${components}/lc_http/src/json_text.cpp)
lc_test(improv ESP32
    ${components}/lc_net/test/improv_test.cpp ${components}/lc_net/src/improv.cpp)
