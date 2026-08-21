# TaoYuAI SDK - 预编译静态库组件
# 编译选项 -fexceptions -ffast-math -O3 已内置在 libtaoyuai_sdk.a 中
# 重新生成 .a: 恢复 src/ 目录 + 切回源码 CMakeLists，编译后提取 build/esp-idf/taoyuai_sdk/libtaoyuai_sdk.a

idf_component_register(
    INCLUDE_DIRS include
    REQUIRES driver esp_netif esp_timer nvs_flash esp_event esp_wifi bt
              78__esp-opus 78__esp-opus-encoder espressif__cjson espressif__esp-sr joltwallet__littlefs
              esp_https_ota app_update esp_http_client esp-tls mbedtls mqtt
)

add_prebuilt_library(taoyuai_sdk_prebuilt "${CMAKE_CURRENT_SOURCE_DIR}/lib/libtaoyuai_sdk.a"
                     PRIV_REQUIRES ${COMPONENT_NAME})

target_link_libraries(${COMPONENT_LIB} INTERFACE taoyuai_sdk_prebuilt)
