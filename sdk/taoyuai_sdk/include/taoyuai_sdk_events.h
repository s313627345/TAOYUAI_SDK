#ifndef TAOYUAI_SDK_EVENTS_H
#define TAOYUAI_SDK_EVENTS_H

#include <stddef.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief SDK 生命周期事件 ID
 */
typedef enum {
    // ===== 生命周期事件 =====
    TAOYUAI_EVENT_BOOTSTRAP_STARTED,        // SDK 启动序列开始
    TAOYUAI_EVENT_NETWORK_READY,            // 网络已就绪（WiFi 或 4G）
    TAOYUAI_EVENT_WEBSOCKET_CONNECTED,      // WebSocket 已连接
    TAOYUAI_EVENT_WEBSOCKET_DISCONNECTED,   // WebSocket 断开
    TAOYUAI_EVENT_AFE_READY,                // AFE 已就绪
    TAOYUAI_EVENT_AFE_FAILED,               // AFE 启动失败（回退到常开监听）

    // ===== 语音事件 =====
    TAOYUAI_EVENT_WAKE_WORD_DETECTED,       // 唤醒词命中
    TAOYUAI_EVENT_LISTENING_STARTED,        // 进入监听状态
    TAOYUAI_EVENT_LISTENING_TIMEOUT,        // 唤醒后等待说话超时
    TAOYUAI_EVENT_SPEECH_DETECTED,          // 检测到人声
    TAOYUAI_EVENT_SPEECH_ENDED,             // 语音结束（VAD确认静音）

    // ===== 对话事件 =====
    TAOYUAI_EVENT_DIALOG_STARTED,           // 进入对话状态
    TAOYUAI_EVENT_RECOGNIZED_TEXT,          // 收到识别文本（ASR结果）
    TAOYUAI_EVENT_CHAT_MESSAGE,             // 收到 AI 回复文本
    TAOYUAI_EVENT_PLAYBACK_STARTED,         // TTS 开始播放
    TAOYUAI_EVENT_PLAYBACK_FINISHED,        // TTS 播放结束
    TAOYUAI_EVENT_DIALOG_CANCELLED,         // 会话被取消
    TAOYUAI_EVENT_DIALOG_ENDED,             // 会话正常结束

    // ===== BLE 事件 =====
    TAOYUAI_EVENT_BLE_CREDENTIALS_RECEIVED, // BLE 收到配网信息
    TAOYUAI_EVENT_BLE_BIND_CONFIRMED,       // BLE 绑定成功
    TAOYUAI_EVENT_BLE_BIND_FAILED,          // BLE 绑定失败

    // ===== WiFi 事件 =====
    TAOYUAI_EVENT_WIFI_CONNECTING,
    TAOYUAI_EVENT_WIFI_CONNECTED,
    TAOYUAI_EVENT_WIFI_FAILED,
    TAOYUAI_EVENT_WIFI_DISCONNECTED,

    // ===== OTA 事件 =====
    TAOYUAI_EVENT_OTA_CHECK_STARTED,        // OTA 开始检查（调用设备鉴权接口）
    TAOYUAI_EVENT_OTA_UP_TO_DATE,           // 当前固件已经是最新版本
    TAOYUAI_EVENT_OTA_UPDATE_AVAILABLE,     // 发现新版本
    TAOYUAI_EVENT_OTA_DOWNLOAD_STARTED,     // 开始下载新固件
    TAOYUAI_EVENT_OTA_PROGRESS,             // 下载进度更新
    TAOYUAI_EVENT_OTA_VERIFYING,            // 固件下载完成，正在校验
    TAOYUAI_EVENT_OTA_READY_TO_REBOOT,      // OTA 成功，等待或准备重启
    TAOYUAI_EVENT_OTA_FAILED,               // OTA 失败
    TAOYUAI_EVENT_OTA_ROLLED_BACK,          // 新固件启动失败后已回滚
    TAOYUAI_EVENT_LICENSE_UNAUTHORIZED,     // 设备未授权（鉴权失败，SDK 已主动锁定）

    // ===== 错误 =====
    TAOYUAI_EVENT_ERROR,                    // SDK 内部错误
    TAOYUAI_EVENT_FATAL,                    // 致命错误（需要重启）
} taoyuai_sdk_event_id_t;

/**
 * @brief 事件数据结构
 */
typedef struct {
    taoyuai_sdk_event_id_t event_id;
    union {
        struct {
            const char *text;
            size_t      text_len;
        } recognized_text;

        struct {
            const char *text;
            size_t      text_len;
        } chat_message;

        struct {
            const char *message;
        } error;

        struct {
            const char *ssid;
        } wifi_credentials;

        struct {
            int current_version;      // 当前固件 version_code
            int target_version;       // manifest 中的新固件 version_code
            int progress;             // 下载进度，0-100；非进度事件可为 -1
            esp_err_t error_code;     // 失败时的 ESP-IDF 错误码；成功时为 ESP_OK
            char version_name[32];    // 新版本名称，例如 "1.0.2"
        } ota;
    } data;
} taoyuai_sdk_event_t;

/**
 * @brief 事件回调函数指针
 *
 * @param event    事件数据指针（回调内可读，回调结束后失效）
 * @param user_ctx 用户注册时传入的上下文指针
 *
 * @note 回调在 SDK 内部事件任务上下文执行，不应做阻塞操作
 *       （如文件 I/O、长延时）。建议通过队列将耗时的响应转发到用户自己的任务。
 */
typedef void (*taoyuai_sdk_event_cb_t)(const taoyuai_sdk_event_t *event,
                                       void *user_ctx);

#ifdef __cplusplus
}
#endif

#endif // TAOYUAI_SDK_EVENTS_H
