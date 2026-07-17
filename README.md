# TaoYuAI SDK 接入文档

> 版本：1.0.1 | 适用平台：ESP32-S3 + ESP-IDF v5.5

## 一、概述

TaoYuAI SDK 封装了 AI 语音对话核心能力，包括：Wi-Fi/4G 双模联网、BLE 蓝牙配网、WebSocket 长连接、回声消除 (AEC)、唤醒词检测 (WakeNet)、语音活动检测 (VAD)、Opus 音频编解码，以及 LittleFS 中 PCM 提示音的异步读取与播放。用户只需配置外设引脚、将 PCM 文件放入资源目录，并调用公开播放接口。

### 架构

```
用户应用 (main.cpp)
  ├── taoyuai_sdk_init(&cfg)        # 传入引脚配置，启动 SDK
  ├── taoyuai_sdk_set_event_handler() # 注册事件回调
  └── 事件回调处理                    # 调用 SDK 播放提示音、更新 UI、待机管理
        │
        ├── TAOYUAI_EVENT_NETWORK_READY       → 播放"网络已连接"
        ├── TAOYUAI_EVENT_WEBSOCKET_CONNECTED → 播放"服务器已连接"
        ├── TAOYUAI_EVENT_AFE_READY           → 播放"初始化完成"
        ├── TAOYUAI_EVENT_WAKE_WORD_DETECTED  → 播放唤醒提示音
        ├── TAOYUAI_EVENT_RECOGNIZED_TEXT     → 显示 ASR 识别结果
        └── TAOYUAI_EVENT_CHAT_MESSAGE        → 显示 AI 回复文本

SDK 内部 (sdk/taoyuai_sdk/src/)
  ├── 网络管理 (Wi-Fi / 4G)
  ├── BLE 配网
  ├── WebSocket 协议栈
  ├── AFE (WakeNet + VAD + AEC)
  ├── Opus 编解码
  ├── I2S 音频驱动
  └── LittleFS 挂载 + PCM 提示音播放队列
```

---

## 二、快速开始

### 2.1 CMake 配置

**根 CMakeLists.txt** 注册 SDK 路径：

```cmake
set(EXTRA_COMPONENT_DIRS sdk/taoyuai_sdk)
```

**main/CMakeLists.txt** 引入 SDK 依赖：

```cmake
idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash taoyuai_sdk joltwallet__littlefs
)

# 将 flash_data/ 打包到名为 storage 的 LittleFS 分区。
littlefs_create_partition_image(storage ../flash_data FLASH_IN_PROJECT)
```

`taoyuai_sdk` 已公开依赖 `joltwallet/littlefs`；应用仍需在 `REQUIRES` 中列出它，以便使用 `littlefs_create_partition_image()` 生成资源分区镜像。

### 2.2 Kconfig 配置

SDK 依赖 ESP-IDF 的 **Bluetooth (NimBLE)** 组件。首次构建前必须通过 `idf.py menuconfig` 开启蓝牙：

```
idf.py menuconfig
```

**必须开启的选项：**

| 路径 | 选项 | 值 |
|------|------|:--:|
| Component config → ESP PSRAM | `[ ] Support for external, SPI-connected RAM` | **`[*]`** (勾选) |
| Component config → ESP PSRAM → PSRAM mode | `PSRAM mode` | 选择 **OCT (八线)** |
| Component config → Bluetooth | `[ ] Bluetooth` | **`[*]`** (勾选) |
| Component config → Bluetooth → Host | `Host` | 选择 **NimBLE - BLE only** |

> **PSRAM**：SDK 内部大量任务栈（WebSocket、AFE、BLE 等）和音频处理缓冲都分配在 PSRAM 上，必须启用。ESP32-S3 的 PSRAM mode 需设为 **OCT（八线）**，不开启会导致内存不足、任务创建失败。
>
> **蓝牙**：即使你的硬件不使用 BLE 配网功能，SDK 的 `ble_server.c` 仍会被编译，因此蓝牙组件必须开启。如果后续 SDK 提供了不编译 BLE 模块的选项，可以省略此步骤。

**必须选择的唤醒词（esp-sr）：**

SDK 运行时通过 `esp_srmodel_init("model")` 从 `model` 分区加载唤醒词模型，构建前必须在 menuconfig 中选择至少一个唤醒词。

| 路径 | 选项 | 值 |
|------|------|:--:|
| ESP Speech Recognition → model data path | `model data path` | **Read model data from flash** |
| ESP Speech Recognition → Load Multiple Wake Words (WakeNet9) | 勾选一个唤醒词 | 如 **Hi,乐鑫** (`SR_WN_WN9_HILEXIN`)、**你好小智** 等 |

> 可选模型：Hi,乐鑫 / Hi,ESP / 你好小智 / 小爱同学 / Alexa / Jarvis 等 40+ 种，勾选后模型文件自动打包到 `model` 分区。

**SDK 自身提供的 Kconfig 选项：**

进入 `menuconfig` → **Component config → TaoYuAI Voice SDK Configuration** 可配置以下参数：

| 选项 | 默认值 | 说明 |
|------|:---:|------|
| `TAOYUAI_SDK_BLE_PROVISIONING` | y | 启用 BLE 配网 |
| `TAOYUAI_SDK_WAKE_WORD_ENABLED` | y | 启用唤醒词检测 (WakeNet) |
| `TAOYUAI_SDK_DEFAULT_NETWORK_MODE` | 0 | 默认网络模式 (0=Wi-Fi, 1=4G) |
| `TAOYUAI_SDK_AFE_WAKE_TIMEOUT_MS` | 5000 | 唤醒后等待说话超时 (ms) |
| `TAOYUAI_SDK_AFE_SPEECH_CONFIRM_MS` | 300 | VAD 人声确认窗口 (ms) |
| `TAOYUAI_SDK_AFE_SILENCE_CONFIRM_MS` | 700 | VAD 静音确认窗口 (ms) |
| `TAOYUAI_SDK_WEBSOCKET_HEARTBEAT_SEC` | 0 | WebSocket 心跳间隔 (0=禁用) |
| `TAOYUAI_SDK_LOG_LEVEL` | 3 | SDK 日志级别 (0-5) |

### 2.3 LittleFS 配置（提示音必需）

SDK 在 `taoyuai_sdk_init()` 内自动挂载 LittleFS，固定使用：分区标签 `storage`、挂载点 `/littlefs`。应用层**不要**重复调用 `esp_vfs_littlefs_register()`，也不需要创建文件读取或音频播放任务。

在 `idf.py menuconfig` 中确认以下 LittleFS 配置：

| 路径 | 选项 | 建议值 | 原因 |
|------|------|:---:|------|
| `LittleFS` | `Maximum Number of Partitions` | ≥ 1（默认 3） | SDK 需要挂载 `storage` 分区 |
| `LittleFS` | `LITTLEFS logical page size` | 256 | 与常见 ESP32 flash 页大小一致 |
| `LittleFS` | `Maximum object name length including NULL terminator` | ≥ 64 | 支持 `prompt/power_on.pcm` 等文件名 |
| `LittleFS` | `Cache Size` | 512 | 默认值即可；必须是读/写尺寸的倍数 |

保持 LittleFS 的页面、读写和缓存参数与生成镜像时的工程配置一致；修改后必须重新执行构建，以重新生成 `storage` 分区镜像。

### 2.4 分区表配置

SDK 依赖 NimBLE、esp-sr（唤醒词模型）、Opus、esp-dsp 等大量组件，编译后的固件约 **1.8MB**，远超 ESP-IDF 默认 `partitions_singleapp.csv` 的 **1MB** factory 分区。首次构建必须将分区表切换为大容量自定义配置。

**menuconfig 路径：** **Partition Table** → 以下两项均需修改：

| 选项 | 值 |
|------|----|
| Partition Table | **Custom partition table CSV** |
| Custom partition CSV file | **`partitions_16M.csv`** |

选择后，在项目根目录创建 `partitions_16M.csv` 文件（16MB Flash）：

```csv
# Name,   Type, SubType, Offset,  Size, Flags
nvs,      data, nvs,     0x9000,  0x6000,
phy_init, data, phy,     0xf000,  0x1000,
factory,  app,  factory, 0x10000, 5M,
model,    data, spiffs,  ,        0x50000,
storage,  data, littlefs, ,       3M,
```

| 分区 | 大小 | 说明 |
|------|------|------|
| `factory` | 5MB | 固件程序（SDK + 依赖约 1.8MB，预留余量） |
| `model` | 320KB (0x50000) | **SPIFFS 分区**，存放唤醒词模型文件（wn9_index、wn9_data 等） |
| `storage` | 3MB | **LittleFS 分区**，存放提示音 PCM 文件 |

> **注意**：`model` 分区必须是 **SPIFFS**（SubType `spiffs`），SDK 通过 `esp_srmodel_init("model")` 从该分区加载唤醒词模型。`storage` 分区使用 LittleFS，大小可按实际提示音文件调整。

### 2.5 最小示例

```c
#include "taoyuai_sdk.h"

static void on_sdk_event(const taoyuai_sdk_event_t *event, void *user_ctx)
{
    switch (event->event_id) {
    case TAOYUAI_EVENT_WAKE_WORD_DETECTED:
        ESP_LOGI("APP", "唤醒词命中");
        // 只提供 LittleFS 内的相对文件名；SDK 在内部异步读取并播放。
        taoyuai_sdk_play_pcm("prompt/wakeup.pcm");
        break;
    case TAOYUAI_EVENT_RECOGNIZED_TEXT:
        ESP_LOGI("APP", "ASR: %.*s",
                 (int)event->data.recognized_text.text_len,
                 event->data.recognized_text.text);
        break;
    case TAOYUAI_EVENT_CHAT_MESSAGE:
        ESP_LOGI("APP", "AI: %.*s",
                 (int)event->data.chat_message.text_len,
                 event->data.chat_message.text);
        break;
    default:
        break;
    }
}

void app_main(void)
{
    // 1. 初始化 SDK
    taoyuai_sdk_config_t cfg = TAOYUAI_SDK_DEFAULT_CONFIG();
    esp_err_t ret = taoyuai_sdk_init(&cfg);
    if (ret != ESP_OK) {
        ESP_LOGE("APP", "SDK 初始化失败: %s", esp_err_to_name(ret));
        return;
    }

    // 2. 注册事件回调
    taoyuai_sdk_set_event_handler(on_sdk_event, NULL);
}
```

---

## 三、配置

### 3.1 配置结构体

```c
typedef struct {
    taoyuai_sdk_mic_pins_t  mic_pins;        // I2S 麦克风引脚
    taoyuai_sdk_spk_pins_t  spk_pins;        // I2S 扬声器引脚
    taoyuai_sdk_4g_pins_t   pins_4g;         // 4G 模组 UART 引脚
    int                     default_volume;  // 初始音量 0-100，默认 30
} taoyuai_sdk_config_t;
```

用户只需配置外设引脚和初始音量。服务器地址、BLE 参数、网络模式等**已在 SDK 内部预设**，无需用户关心。后续可通过 API 动态调整音量。

### 3.2 引脚说明

| 外设 | 字段 | 默认引脚 | 说明 |
|------|------|:---:|------|
| 麦克风 (INMP441) | `pin_ws` | GPIO 6 | I2S WS/LRCK |
| | `pin_sck` | GPIO 5 | I2S SCK/BCLK |
| | `pin_sd` | GPIO 4 | I2S SD/DIN |
| 扬声器 (MAX98357) | `pin_lrc` | GPIO 16 | I2S LRCK |
| | `pin_bclk` | GPIO 15 | I2S BCLK |
| | `pin_din` | GPIO 7 | I2S DIN |
| 4G 模组 UART | `tx_4g` | GPIO 1 | SDK → 4G 模组 RX |
| | `rx_4g` | GPIO 2 | 4G 模组 TX → SDK |

### 3.3 使用默认配置

```c
taoyuai_sdk_config_t cfg = TAOYUAI_SDK_DEFAULT_CONFIG();
taoyuai_sdk_init(&cfg);
```

### 3.4 自定义配置

```c
taoyuai_sdk_config_t cfg = TAOYUAI_SDK_DEFAULT_CONFIG();
cfg.mic_pins.pin_ws   = 10;   // 适配自定义硬件
cfg.spk_pins.pin_lrc  = 20;
cfg.pins_4g.tx_4g     = 1;
cfg.pins_4g.rx_4g     = 2;
cfg.default_volume     = 50;   // 初始音量 50%
taoyuai_sdk_init(&cfg);
```

## 四、事件系统

### 4.1 注册回调

```c
void taoyuai_sdk_set_event_handler(taoyuai_sdk_event_cb_t callback, void *user_ctx);
```

- **单回调模式**：多次调用会覆盖上一次注册
- **同步调用**：回调在 SDK 内部任务上下文中执行，**不能做阻塞操作**（文件 I/O、网络请求、长时间 delay）。耗时操作应通过队列转发到用户自己的任务。

### 4.2 事件数据结构

```c
typedef struct {
    taoyuai_sdk_event_id_t event_id;
    union {
        struct { const char *text; size_t text_len; } recognized_text;  // ASR 结果
        struct { const char *text; size_t text_len; } chat_message;     // AI 回复
        struct { const char *message;              } error;              // 错误信息
        struct { const char *ssid;                 } wifi_credentials;   // WiFi 凭据
    } data;
} taoyuai_sdk_event_t;
```

**注意**：`data` 内的指针在回调返回后即失效，如需持久保存请自行深拷贝。

### 4.3 完整事件列表

#### 生命周期事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_BOOTSTRAP_STARTED` | SDK 启动序列完成 | — |
| `TAOYUAI_EVENT_NETWORK_READY` | 网络就绪（WiFi 或 4G） | — |
| `TAOYUAI_EVENT_WEBSOCKET_CONNECTED` | WebSocket 已连接 | — |
| `TAOYUAI_EVENT_WEBSOCKET_DISCONNECTED` | WebSocket 断开 | — |
| `TAOYUAI_EVENT_AFE_READY` | 唤醒词引擎就绪 | — |
| `TAOYUAI_EVENT_AFE_FAILED` | 唤醒词引擎启动失败 | — |

#### 语音事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_WAKE_WORD_DETECTED` | 唤醒词命中 | — |
| `TAOYUAI_EVENT_LISTENING_STARTED` | 进入监听状态 | — |
| `TAOYUAI_EVENT_LISTENING_TIMEOUT` | 唤醒后等待说话超时 | — |
| `TAOYUAI_EVENT_SPEECH_DETECTED` | 检测到人声 | — |
| `TAOYUAI_EVENT_SPEECH_ENDED` | 语音结束（VAD 确认静音） | — |

#### 对话事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_DIALOG_STARTED` | 进入对话状态 | — |
| `TAOYUAI_EVENT_RECOGNIZED_TEXT` | ASR 识别结果 | `data.recognized_text` |
| `TAOYUAI_EVENT_CHAT_MESSAGE` | AI 回复文本 | `data.chat_message` |
| `TAOYUAI_EVENT_PLAYBACK_STARTED` | TTS 开始播放 | — |
| `TAOYUAI_EVENT_PLAYBACK_FINISHED` | TTS 播放结束 | — |
| `TAOYUAI_EVENT_DIALOG_CANCELLED` | 对话被取消/打断 | — |
| `TAOYUAI_EVENT_DIALOG_ENDED` | 对话正常结束 | — |

#### BLE 事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_BLE_CREDENTIALS_RECEIVED` | 收到配网信息 | — |
| `TAOYUAI_EVENT_BLE_BIND_CONFIRMED` | BLE 绑定成功 | — |
| `TAOYUAI_EVENT_BLE_BIND_FAILED` | BLE 绑定失败 | — |

#### WiFi 事件

| 事件 ID | 含义 |
|---------|------|
| `TAOYUAI_EVENT_WIFI_CONNECTING` | WiFi 连接中 |
| `TAOYUAI_EVENT_WIFI_CONNECTED` | WiFi 已连接 |
| `TAOYUAI_EVENT_WIFI_FAILED` | WiFi 连接失败 |
| `TAOYUAI_EVENT_WIFI_DISCONNECTED` | WiFi 断开 |

#### 错误事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_ERROR` | SDK 内部错误 | `data.error.message` |
| `TAOYUAI_EVENT_FATAL` | 致命错误（需重启） | — |

---

## 五、API 参考

### 5.1 生命周期

```c
esp_err_t taoyuai_sdk_init(const taoyuai_sdk_config_t *cfg);
```
初始化 SDK。应在 `app_main()` 早期调用（I2S 音频播放之前）。

**SDK 内部自动完成：**
1. 深拷贝用户配置，填充默认值
2. 创建事件组、互斥锁、消息队列
3. 初始化 Wi-Fi 管理器 / NVS
4. 根据配置决定是否启动 BLE 配网
5. 初始化 I2S 音频（麦克风 + 扬声器）
6. 启动下行音频解码任务
7. 等待 BLE 绑定后自动联网 + WebSocket 连接 + 启动 AFE

```c
const char *taoyuai_sdk_get_version(void);
```
获取 SDK 版本字符串（如 `"1.0.0"`）。

---

### 5.2 状态查询

| API | 返回值 | 说明 |
|-----|--------|------|
| `taoyuai_sdk_get_state()` | `taoyuai_sdk_state_t` | 当前会话状态 |
| `taoyuai_sdk_is_websocket_connected()` | `bool` | WebSocket 是否已连接 |
| `taoyuai_sdk_is_afe_running()` | `bool` | 唤醒词引擎是否运行中 |
| `taoyuai_sdk_is_network_ready()` | `bool` | 网络是否就绪 |
| `taoyuai_sdk_get_network_mode()` | `taoyuai_sdk_network_mode_t` | 当前网络模式 |

#### 会话状态枚举

| 状态 | 含义 |
|------|------|
| `TAOYUAI_STATE_INIT` | 初始化中 |
| `TAOYUAI_STATE_IDLE` | 就绪，等待唤醒词 |
| `TAOYUAI_STATE_LISTENING` | 监听中，等待用户说话 |
| `TAOYUAI_STATE_SPEAKING` | 用户正在说话（上行中） |
| `TAOYUAI_STATE_DIALOG` | AI 回复中（TTS 播放中） |
| `TAOYUAI_STATE_DIALOG_END` | 对话结束过渡态 |

---

### 5.3 音频控制

```c
void taoyuai_sdk_set_volume(int percent);   // 0–100
int  taoyuai_sdk_get_volume(void);          // 返回 0–100
void taoyuai_sdk_set_mute(bool mute);        // true=静音
bool taoyuai_sdk_is_muted(void);             // 查询静音状态
void taoyuai_sdk_stop_playback(void);        // 强制停止当前 TTS 播放
void taoyuai_sdk_toggle_pause(void);         // 暂停/恢复播放
```

#### LittleFS PCM 提示音

```c
esp_err_t taoyuai_sdk_play_pcm(const char *filename);
```

向 SDK 的提示音队列加入一个 PCM 文件。传相对路径时会自动以 `/littlefs/` 为前缀：

```c
// 推荐：文件位于 flash_data/prompt/power_on.pcm
taoyuai_sdk_play_pcm("prompt/power_on.pcm");

// 也支持完整挂载路径
taoyuai_sdk_play_pcm("/littlefs/prompt/power_on.pcm");
```

函数不执行文件 I/O，因而可以从事件回调中调用。返回 `ESP_ERR_TIMEOUT` 表示 5 项播放队列已满；可稍后重试。SDK 只支持原始 PCM，文件需为 **16-bit、单声道、小端序**，采样率必须与目标硬件的提示音播放配置一致。

---

### 5.4 对话控制

```c
void taoyuai_sdk_cancel_dialog(void);
```
打断当前对话。SDK 会清空下行播放队列并发送 `{"action":"cancel"}` 到服务器。

```c
bool taoyuai_sdk_send_json(const char *json_str);
```
发送自定义 JSON 文本帧。高级用途，一般不需要。

---

### 5.5 BLE 配网控制

```c
esp_err_t taoyuai_sdk_ble_start(void);   // 手动启动 BLE 广播
esp_err_t taoyuai_sdk_ble_stop(void);    // 停止 BLE 广播
```

```c
void taoyuai_sdk_clear_wifi_and_reprovision(void);
```
**清除 WiFi 凭据 + BLE 绑定状态并重启**。设备将回到未配网状态，下次上电需要重新 BLE 配网。

```c
void taoyuai_sdk_clear_bind_state(void);
```
仅清除 BLE 绑定状态（保留 WiFi 凭据）。下次上电需要重新绑定，但 WiFi 凭据保留。

---

### 5.6 网络控制

```c
void taoyuai_sdk_switch_network_mode(taoyuai_sdk_network_mode_t mode);
```
切换网络模式（`TAOYUAI_NETWORK_WIFI` ↔ `TAOYUAI_NETWORK_4G`），持久化到 NVS 后自动重启。

```c
esp_err_t taoyuai_sdk_restart(void);
```
重启 SDK 连接。断开 WebSocket、释放音频资源、重新初始化网络。

---

## 六、提示音资源

SDK 不包含提示音文件。用户只需将 PCM 文件放入应用的 `flash_data/` 目录，构建系统会自动将其打包到 `storage`（LittleFS）分区；运行时通过 `taoyuai_sdk_play_pcm()` 填写相对文件名即可。无需包含 `esp_littlefs.h`、`littlefs_pcm.h`，也无需自行解码、读取或调用 I2S。

**格式要求**：16-bit / mono / little-endian PCM；采样率需与设备提示音播放配置匹配。

**推荐目录结构**：

```
flash_data/
└── prompt/
    ├── power_on.pcm       # 上电提示音
    ├── network_ok.pcm     # 网络已连接
    ├── network_no.pcm     # 网络未连接
    ├── server_ok.pcm      # 服务器已连接
    ├── server_no.pcm      # 服务器断开
    ├── init.pcm           # 初始化完成
    ├── wakeup.pcm         # 唤醒提示音
    ├── shutdown.pcm       # 关机提示音
    └── mute_1.pcm         # 静音尾垫
```

---

## 七、注意事项

1. **4G 模式**：需要额外的 UART 硬件连接。默认使用 `UART_NUM_1` (TX=1, RX=2)。

2. **首次上电**：如果没有 BLE 绑定记录，设备会自动进入 BLE 配网模式，等待手机 App 配网。配网成功后自动保存 WiFi 凭据并跳过后续的 BLE 流程。

3. **唤醒延迟**：SDK 已内置唤醒后快速进入监听的优化（跳过 VAD 静音确认），唤醒词命中到可对话约 1.1s。
