#ifndef TAOYUAI_SDK_CONFIG_H
#define TAOYUAI_SDK_CONFIG_H

#include <stdint.h>
#include <stdbool.h>
#include "sdkconfig.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief I2S 麦克风引脚配置
 */
typedef struct {
    int pin_ws;         // INMP441 WS   (默认 GPIO_NUM_6)
    int pin_sck;        // INMP441 SCK  (默认 GPIO_NUM_5)
    int pin_sd;         // INMP441 SD   (默认 GPIO_NUM_4)
} taoyuai_sdk_mic_pins_t;

/**
 * @brief I2S 扬声器引脚配置
 */
typedef struct {
    int pin_lrc;        // MAX98357 LRC  (默认 GPIO_NUM_16)
    int pin_bclk;       // MAX98357 BCLK (默认 GPIO_NUM_15)
    int pin_din;        // MAX98357 DIN  (默认 GPIO_NUM_7)
} taoyuai_sdk_spk_pins_t;

/**
 * @brief 4G引脚配置
 */
typedef struct {
    int tx_4g;        // MAX98357 LRC  (默认 GPIO_NUM_1)
    int rx_4g;        // MAX98357 BCLK (默认 GPIO_NUM_2)
} taoyuai_sdk_4g_pins_t;

/**
 * @brief 网络模式枚举（用户可选择启动时的网络模式）
 */
typedef enum {
    TAOYUAI_NETWORK_WIFI = 0,
    TAOYUAI_NETWORK_4G  = 1,
} taoyuai_sdk_network_mode_t;

/**
 * @brief SDK 主配置结构体
 *
 * 服务器地址、BLE、AFE 与 OTA 策略由 SDK 固定；应用仅提供板级引脚、
 * 首次许可证和最终固件版本等产品级信息。
 *
 * 在 app_main 早期调用 taoyuai_sdk_init() 时传入。
 * SDK 内部会深拷贝该配置，调用后用户可以释放。
 */
typedef struct {
    taoyuai_sdk_mic_pins_t  mic_pins;
    taoyuai_sdk_spk_pins_t  spk_pins;
    taoyuai_sdk_4g_pins_t   pins_4g;
    int                     default_volume;   // 初始音量 0-100，默认 30

    /**
     * @brief ESP 日志等级（0=None，1=Error，2=Warn，3=Info，4=Debug，5=Verbose）
     *
     * SDK 初始化时将其设为 ESP-IDF 的默认日志等级。
     */
    int                     log_level;

    /**
     * @brief 首次许可证凭据，可为 NULL
     *
     * SDK 在初始化期间复制字符串；NVS 中已有凭据时优先使用 NVS 值。
     * 默认配置不包含任何真实凭据。
     */
    const char              *license_serial;
    const char              *license_secret;

    /**
     * @brief 当前最终应用固件的单调递增版本号
     *
     * 此值属于整机固件，不属于预编译 SDK。每次发布新固件时由应用更新。
     */
    uint32_t                 firmware_version_code;
} taoyuai_sdk_config_t;

/**
 * @brief 获取默认配置
 *
 * 用户可在此宏基础上覆盖特定引脚。
 * 默认值：
 *   - mic:  WS=6, SCK=5, SD=4  (INMP441)
 *   - spk:  LRC=16, BCLK=15, DIN=7 (MAX98357)
 *   - default_volume: 30
 *
 * 所有默认值来自 menuconfig。NVS 中已有许可证时优先使用 NVS 值。
 */
#define TAOYUAI_SDK_DEFAULT_CONFIG() {                                  \
    .mic_pins       = {                                                   \
        .pin_ws = CONFIG_TAOYUAI_SDK_MIC_WS_GPIO,                         \
        .pin_sck = CONFIG_TAOYUAI_SDK_MIC_SCK_GPIO,                       \
        .pin_sd = CONFIG_TAOYUAI_SDK_MIC_SD_GPIO,                         \
    },                                                                     \
    .spk_pins       = {                                                   \
        .pin_lrc = CONFIG_TAOYUAI_SDK_SPK_LRC_GPIO,                       \
        .pin_bclk = CONFIG_TAOYUAI_SDK_SPK_BCLK_GPIO,                     \
        .pin_din = CONFIG_TAOYUAI_SDK_SPK_DIN_GPIO,                       \
    },                                                                     \
    .pins_4g        = {                                                   \
        .tx_4g = CONFIG_TAOYUAI_SDK_4G_TX_GPIO,                           \
        .rx_4g = CONFIG_TAOYUAI_SDK_4G_RX_GPIO,                           \
    },                                                                     \
    .default_volume = CONFIG_TAOYUAI_SDK_DEFAULT_VOLUME,                 \
    .log_level      = CONFIG_TAOYUAI_SDK_LOG_LEVEL,                    \
    .license_serial = CONFIG_TAOYUAI_SDK_LICENSE_SERIAL[0] ?            \
        CONFIG_TAOYUAI_SDK_LICENSE_SERIAL : NULL,                        \
    .license_secret = CONFIG_TAOYUAI_SDK_LICENSE_SECRET[0] ?            \
        CONFIG_TAOYUAI_SDK_LICENSE_SECRET : NULL,                        \
    .firmware_version_code = CONFIG_TAOYUAI_SDK_FIRMWARE_VERSION_CODE,  \
}

#ifdef __cplusplus
}
#endif

#endif // TAOYUAI_SDK_CONFIG_H
