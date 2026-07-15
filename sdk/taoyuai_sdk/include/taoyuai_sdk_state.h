#ifndef TAOYUAI_SDK_STATE_H
#define TAOYUAI_SDK_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief SDK 会话状态
 *
 * SDK 内部维护状态机，用户通过 taoyuai_sdk_get_state() 查询当前状态。
 */
typedef enum {
    TAOYUAI_STATE_INIT = 0,         // 初始化中（SDK 正在启动各子系统）
    TAOYUAI_STATE_IDLE,             // 就绪，等待唤醒（对应原 dormant）
    TAOYUAI_STATE_LISTENING,        // 监听中（对应原 listen_my，等待说话）
    TAOYUAI_STATE_SPEAKING,         // 用户正在说话（上行音频中）
    TAOYUAI_STATE_DIALOG,           // AI 回复中（对应原 dialog，下行 TTS 播放中）
    TAOYUAI_STATE_DIALOG_END,       // 对话结束过渡态（对应原 dialog_end）
} taoyuai_sdk_state_t;

#ifdef __cplusplus
}
#endif

#endif // TAOYUAI_SDK_STATE_H
