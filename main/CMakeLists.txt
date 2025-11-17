idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash bt
    PRIV_INCLUDE_DIRS "${IDF_PATH}/components/bt/include/esp32/include" "${IDF_PATH}/components/bt/host/bluedroid/api/include/api"
)