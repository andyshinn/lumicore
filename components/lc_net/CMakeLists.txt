idf_component_register(SRCS "src/net.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES lc_core esp_http_server
                       PRIV_REQUIRES flexifi)
