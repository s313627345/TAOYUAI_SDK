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
 * @brief ES7210+ES8311+NS4150B AEC CODEC 音频模块引脚配置
 *
 * 模块为单 I2S 端口全双工：TX std 驱动 ES8311 DAC，RX TDM 4 通道驱动
 * ES7210 ADC，共享 MCLK/BCK/WS。ES7210 的 MIC2 通道为 DAC 输出硬件回踩，
 * 用作 AFE 的 R 参考。
 */
typedef struct {
    int pin_sda;        // I2C SDA             (默认 GPIO_NUM_1)
    int pin_scl;        // I2C SCL             (默认 GPIO_NUM_2)
    int pin_mclk;       // 主时钟，共享         (默认 GPIO_NUM_15)
    int pin_bclk;       // 位时钟，共享         (默认 GPIO_NUM_14)
    int pin_ws;         // 声道选择，共享       (默认 GPIO_NUM_13)
    int pin_din;        // ES7210 SDOUT → ESP RX (默认 GPIO_NUM_12)
    int pin_dout;       // ESP TX → ES8311 SDIN (默认 GPIO_NUM_16)
    int pin_en;         // NS4150B 功放使能高电平 (默认 GPIO_NUM_17)
    uint8_t es8311_addr;  // ES8311 I2C 8-bit 地址 (默认 0x30)
    uint8_t es7210_addr;  // ES7210 I2C 8-bit 地址 (默认 0x82，模块 AD0 拉高)
} taoyuai_sdk_codec_pins_t;

/**
 * @brief 4G引脚配置
 */
typedef struct {
    int tx_4g;        // 4G模组 TX → 模组 RX (默认 GPIO_NUM_40)
    int rx_4g;        // 4G模组 RX ← 模组 TX (默认 GPIO_NUM_41)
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
    taoyuai_sdk_codec_pins_t codec_pins;      // ES7210+ES8311+NS4150B 模块
    /** 仅初始化 CODEC 与 LittleFS PCM 播放器；跳过 Wi-Fi、BLE、4G、AFE 与云端任务。 */
    bool                    audio_diagnostic_only;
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
 * 用户可在此宏基础上覆盖任意配置字段（引脚、音量、日志等级、许可证或版本号）。
 * 默认值：
 *   - mic:  WS=6, SCK=5, SD=4  (INMP441)
 *   - spk:  LRC=16, BCLK=15, DIN=7 (MAX98357)
 *   - codec: SDA=1, SCL=2, MCLK=15, BCLK=14, WS=13, DIN=16, DOUT=12, EN=17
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
    .codec_pins     = {                                                   \
        .pin_sda = CONFIG_TAOYUAI_SDK_CODEC_SDA_GPIO,                     \
        .pin_scl = CONFIG_TAOYUAI_SDK_CODEC_SCL_GPIO,                     \
        .pin_mclk = CONFIG_TAOYUAI_SDK_CODEC_MCLK_GPIO,                   \
        .pin_bclk = CONFIG_TAOYUAI_SDK_CODEC_BCLK_GPIO,                   \
        .pin_ws = CONFIG_TAOYUAI_SDK_CODEC_WS_GPIO,                       \
        .pin_din = CONFIG_TAOYUAI_SDK_CODEC_DIN_GPIO,                     \
        .pin_dout = CONFIG_TAOYUAI_SDK_CODEC_DOUT_GPIO,                   \
        .pin_en = CONFIG_TAOYUAI_SDK_CODEC_EN_GPIO,                       \
        .es8311_addr = CONFIG_TAOYUAI_SDK_ES8311_ADDR,                    \
        .es7210_addr = CONFIG_TAOYUAI_SDK_ES7210_ADDR,                    \
    },                                                                     \
    .audio_diagnostic_only = false,                                        \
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
