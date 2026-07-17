#ifndef TAOYUAI_SDK_H
#define TAOYUAI_SDK_H

#include <stdbool.h>
#include "esp_err.h"
#include "taoyuai_sdk_config.h"
#include "taoyuai_sdk_events.h"
#include "taoyuai_sdk_state.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================
//  生命周期管理
// ============================================================

/**
 * @brief 初始化 SDK
 *
 * 应在 app_main() 早期调用。SDK 会：
 *   1. 创建内部事件组、互斥锁、消息队列
 *   2. 初始化 Wi-Fi 管理器 / NVS
 *   3. 根据配置决定是否启动 BLE 配网
 *   4. 初始化 I2S 音频（麦克风 + 扬声器）
 *   5. 挂载 LittleFS（storage）并启动 PCM 提示音播放任务
 *   6. 启动下行音频解码任务（audio_opus_task）
 * 不阻塞等待网络连接。
 *
 * @param cfg 配置指针，不可为 NULL。SDK 内部深拷贝。
 * @return ESP_OK 成功，其他为错误码。
 */
esp_err_t taoyuai_sdk_init(const taoyuai_sdk_config_t *cfg);

/**
 * @brief 获取 SDK 版本字符串
 *
 * @return 版本字符串（如 "1.0.0"）
 */
const char *taoyuai_sdk_get_version(void);

// ============================================================
//  事件系统
// ============================================================

/**
 * @brief 注册事件回调
 *
 * 用户可通过此回调接收 SDK 所有状态变更和云端消息。
 * 多次调用会覆盖上一次的注册。
 *
 * @param callback 回调函数。回调在 SDK 事件任务上下文中执行，不应阻塞。
 * @param user_ctx 用户上下文，透传回回调。
 */
void taoyuai_sdk_set_event_handler(taoyuai_sdk_event_cb_t callback,
                                   void *user_ctx);

// ============================================================
//  状态查询
// ============================================================

/**
 * @brief 获取当前 SDK 会话状态
 */
taoyuai_sdk_state_t taoyuai_sdk_get_state(void);

/**
 * @brief WebSocket 是否已连接
 */
bool taoyuai_sdk_is_websocket_connected(void);

/**
 * @brief AFE 是否在运行
 */
bool taoyuai_sdk_is_afe_running(void);

/**
 * @brief 网络是否已就绪
 */
bool taoyuai_sdk_is_network_ready(void);

/**
 * @brief 获取当前网络模式
 */
taoyuai_sdk_network_mode_t taoyuai_sdk_get_network_mode(void);

// ============================================================
//  音频控制
// ============================================================

/**
 * @brief 设置播放音量
 * @param percent 0-100
 */
void taoyuai_sdk_set_volume(int percent);

/**
 * @brief 获取当前播放音量
 * @return 0-100
 */
int taoyuai_sdk_get_volume(void);

/**
 * @brief 静音/取消静音
 */
void taoyuai_sdk_set_mute(bool mute);

/**
 * @brief 查询是否静音
 */
bool taoyuai_sdk_is_muted(void);

/**
 * @brief 强制停止当前 TTS 播放
 */
void taoyuai_sdk_stop_playback(void);

/**
 * @brief 暂停/恢复播放
 */
void taoyuai_sdk_toggle_pause(void);

/**
 * @brief 异步播放 LittleFS 中的原始 PCM 提示音。
 *
 * SDK 初始化时会自动挂载标签为 storage、挂载点为 /littlefs 的 LittleFS 分区。
 * filename 可为相对路径（如 "prompt/power_on.pcm"），也可为以 / 开头的绝对路径。
 * 该函数只投递播放请求，可安全地从 SDK 事件回调调用。
 *
 * @return ESP_OK 已加入播放队列；ESP_ERR_TIMEOUT 队列已满；其他值表示参数或初始化错误。
 */
esp_err_t taoyuai_sdk_play_pcm(const char *filename);

// ============================================================
//  对话控制
// ============================================================

/**
 * @brief 发送打断指令
 *
 * 对应 WebSocket 协议 {"action":"cancel"}。
 * SDK 内部会清空下行播放队列，并触发 TAOYUAI_EVENT_DIALOG_CANCELLED。
 */
void taoyuai_sdk_cancel_dialog(void);

/**
 * @brief 发送自定义 JSON 文本帧
 *
 * 高级用途，直接向服务器发送任意 JSON 文本帧。
 * 一般用户不需要调用，SDK 自动处理所有协议交互。
 *
 * @param json_str JSON 字符串，以 NUL 结尾。
 * @return true 发送成功。
 */
bool taoyuai_sdk_send_json(const char *json_str);

// ============================================================
//  BLE 配网控制
// ============================================================

/**
 * @brief 启动 BLE 配网广播
 *
 * 即使在配置中禁用了 BLE 配网，仍可在运行中通过此函数手动启动。
 */
esp_err_t taoyuai_sdk_ble_start(void);

/**
 * @brief 停止并关闭 BLE 配网
 */
esp_err_t taoyuai_sdk_ble_stop(void);

/**
 * @brief 清除 WiFi 凭据 + 绑定状态并重启
 *
 * 擦除 NVS 中的 WiFi 配置和 BLE 绑定标记后重启，
 * 设备将回到未配网状态，下次上电必须重新 BLE 配网。
 */
void taoyuai_sdk_clear_wifi_and_reprovision(void);

/**
 * @brief 仅清除 BLE 绑定状态（保留 WiFi 凭据）
 *
 * 下次上电将重新进入 BLE 配网流程，但 WiFi 凭据仍保留。
 */
void taoyuai_sdk_clear_bind_state(void);

// ============================================================
//  网络控制
// ============================================================

/**
 * @brief 切换网络模式
 *
 * 持久化到 NVS 后触发重启。
 *
 * @param mode 目标网络模式
 */
void taoyuai_sdk_switch_network_mode(taoyuai_sdk_network_mode_t mode);

/**
 * @brief 重启 SDK
 *
 * 断开 WebSocket、释放音频资源、重新初始化网络和音频链路。
 *
 * @return ESP_OK 成功
 */
esp_err_t taoyuai_sdk_restart(void);

// ============================================================
//  底层访问（高级用途）
// ============================================================

/**
 * @brief 获取 I2S 播放的 AEC 参考帧
 *
 * 供 AFE 内部在双通道 AEC 模式下使用，用户一般不需要调用。
 *
 * @param out         输出缓冲区
 * @param sample_count 需要拷贝的样本数
 */
void taoyuai_sdk_get_aec_reference(int16_t *out, size_t sample_count);

/**
 * @brief 查询音频输出最近是否活跃
 *
 * @return true 最近有音频输出
 */
bool taoyuai_sdk_is_audio_output_active(void);

#ifdef __cplusplus
}
#endif

#endif // TAOYUAI_SDK_H
