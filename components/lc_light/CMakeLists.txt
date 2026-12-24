idf_component_register(SRCS "src/light.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES lc_core
                       PRIV_REQUIRES esp_timer)
