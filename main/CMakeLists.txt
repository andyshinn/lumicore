idf_component_register(SRCS "main.cpp"
                       PRIV_REQUIRES lc_core lc_storage lc_light lc_http lc_net
                                     esp_event esp_netif esp_http_server)
