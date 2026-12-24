idf_component_register(SRCS "src/light.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES lc_core
                       PRIV_REQUIRES FastLED esp_driver_gpio esp_hw_support esp_system esp_timer)

idf_component_get_property(fastled FastLED COMPONENT_LIB)
# FastLED otherwise asks lwIP on core 0 about WiFi in every frame, and rebuilds the RMT channel
# with half the buffer when WiFi starts.
target_compile_definitions(${fastled} PRIVATE FASTLED_RMT_NETWORK_REDUCE_CHANNELS=0)
# Some functions have FL_IRAM on both declaration and definition; the second one is ignored.
target_compile_options(${fastled} PRIVATE -Wno-attributes
                       "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/src/fastled_iram.h")
