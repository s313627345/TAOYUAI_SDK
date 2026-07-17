#ifndef TAOYUAI_SDK_CONFIG_H
#define TAOYUAI_SDK_CONFIG_H

#include <stdint.h>
#include <stdbool.h>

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
 * 仅包含外设引脚等硬件相关配置。服务器地址、BLE 参数、音量等内部配置
 * 已封装在 SDK 内部，用户无需关心。
 *
 * 在 app_main 早期调用 taoyuai_sdk_init() 时传入。
 * SDK 内部会深拷贝该配置，调用后用户可以释放。
 */
typedef struct {
    taoyuai_sdk_mic_pins_t  mic_pins;
    taoyuai_sdk_spk_pins_t  spk_pins;
    taoyuai_sdk_4g_pins_t   pins_4g;
    int                     default_volume;   // 初始音量 0-100，默认 30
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
 * 其他参数（服务器、BLE、网络模式等）均由 SDK 内部管理。
 */
#define TAOYUAI_SDK_DEFAULT_CONFIG() {                                  \
    .mic_pins       = { .pin_ws = 6, .pin_sck = 5, .pin_sd = 4 },     \
    .spk_pins       = { .pin_lrc = 16, .pin_bclk = 15, .pin_din = 7 }, \
    .pins_4g        = { .tx_4g = 1, .rx_4g = 2 }, \
    .default_volume = 30,                                               \
}

#ifdef __cplusplus
}
#endif

#endif // TAOYUAI_SDK_CONFIG_H
