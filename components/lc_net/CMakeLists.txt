idf_component_register(SRCS "src/net.cpp" "src/improv.cpp" "src/improv_serial.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES lc_core esp_http_server
                       PRIV_REQUIRES flexifi esp_driver_uart esp_hw_support esp_timer esp_wifi)
