idf_component_register(SRCS "src/config_codec.cpp" "src/config_store.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES lc_core
                       PRIV_REQUIRES nvs_flash esp_partition)
