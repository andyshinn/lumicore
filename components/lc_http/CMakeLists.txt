idf_component_register(SRCS "src/http_api.cpp" "src/json_text.cpp" "src/state_patch.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES lc_core esp_http_server
                       PRIV_REQUIRES esp_hw_support esp_timer lwip spi_flash)
