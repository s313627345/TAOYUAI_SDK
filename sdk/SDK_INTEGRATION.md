# TaoYuAI SDK 接入文档

> 版本：1.1.0 | 适用平台：ESP32-S3 + ESP-IDF v5.5

## 一、概述

TaoYuAI SDK 为 ESP32-S3 应用提供 Wi-Fi/4G 联网、BLE 配网、语音采集、回声消除 (AEC)、语音活动检测 (VAD)、AI 语音对话、音频播放、OTA 升级和 LittleFS 提示音播放能力。当前产品关闭 WakeNet，设备通过自由对话持续监听。应用层通过公开 API 和事件回调使用 SDK，不需要处理底层网络或音频协议。

### 测试过的依赖版本

| 组件 | 版本 | 说明 |
|------|------|------|
| ESP-IDF | v5.5.2 | 构建框架 |
| espressif/esp-sr | 2.4.6 | AFE（VAD + AEC） |
| 78/esp-opus | 1.0.5 | Opus 解码 |
| 78/esp-opus-encoder | 2.4.1 | Opus 编码 |
| espressif/cjson | 1.7.19 | JSON 解析 |
| joltwallet/littlefs | 1.16.4 | LittleFS 文件系统 |

### VAD 模型

SDK 使用 **vadnet1_medium** 模型进行语音活动检测，相比旧版 WebRTC VAD 具有更高的准确度和抗噪能力。人声确认和静音确认窗口是 SDK 内部固定策略。

### OTA 固件升级

网络就绪后，SDK 会自动完成设备鉴权和固件检查；若存在新固件则下载、安装并重启。鉴权通过后，SDK 才启动云端语音业务。应用层只需监听事件并根据需要更新 UI。

### 架构

```
用户应用 (main.cpp)
  ├── taoyuai_sdk_init(&cfg)        # 传入引脚配置，启动 SDK
  ├── taoyuai_sdk_set_event_handler() # 注册事件回调
  ├── taoyuai_sdk_is_ble_provisioning() # 检测蓝牙配网状态
  └── 事件回调处理                    # 调用 SDK 播放提示音、更新 UI、待机管理
        │
        ├── TAOYUAI_EVENT_NETWORK_READY       → 播放"网络已连接"
        ├── TAOYUAI_EVENT_WEBSOCKET_CONNECTED → 播放"服务器已连接"
        ├── TAOYUAI_EVENT_AFE_READY           → 播放"初始化完成"
        ├── TAOYUAI_EVENT_RECOGNIZED_TEXT     → 显示 ASR 识别结果
        ├── TAOYUAI_EVENT_CHAT_MESSAGE        → 显示 AI 回复文本
        ├── TAOYUAI_EVENT_OTA_READY_TO_REBOOT → OTA 升级完成
        └── TAOYUAI_EVENT_LICENSE_UNAUTHORIZED → 设备未授权

SDK 内部 (sdk/taoyuai_sdk/src/)
  ├── 网络管理 (Wi-Fi / 4G)
  ├── BLE 配网
  ├── 云端语音连接与传输
  ├── AFE (VAD + AEC，自由对话)
  ├── 音频编解码与 Codec 驱动
  ├── OTA 管理器
  └── LittleFS 挂载 + PCM 提示音播放队列
```

---

## 二、快速开始

### 2.1 项目目录结构

从淘鱼获取 SDK 后，按以下结构放入你的 ESP-IDF 项目：

```
你的项目/
├── CMakeLists.txt              # 根 CMake（注册 SDK 路径）
├── partitions.csv              # 分区表（见 2.6 节）
├── main/
│   ├── CMakeLists.txt          # 主组件 CMake
│   ├── idf_component.yml       # 组件依赖声明
│   └── main.cpp                # 你的应用代码
├── flash_data/                 # PCM 提示音资源（见第六章）
│   └── prompt/
│       ├── power_on.pcm
│       └── ...
└── sdk/                        # 淘鱼 SDK（从这里复制进来）
    └── taoyuai_sdk/
        ├── include/            # 公开头文件
        ├── CMakeLists.txt
        ├── Kconfig             # menuconfig 配置项
        └── idf_component.yml   # SDK 依赖声明
```

### 2.2 CMake 配置

**根 CMakeLists.txt** 注册 SDK 路径：

```cmake
# EXTRA_COMPONENT_DIRS 指向包含 taoyuai_sdk 组件的父目录
set(EXTRA_COMPONENT_DIRS sdk)
```

> **说明**：ESP-IDF 的 `EXTRA_COMPONENT_DIRS` 指向**包含**组件目录的父目录，不是组件本身。项目里 SDK 位于 `sdk/taoyuai_sdk/`，所以写 `sdk`，不要写成 `sdk/taoyuai_sdk`。

**main/CMakeLists.txt** 引入 SDK 依赖：

```cmake
idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash taoyuai_sdk joltwallet__littlefs
)

# 将 flash_data/ 打包到标签为 storage 的 LittleFS 分区
littlefs_create_partition_image(storage ../flash_data FLASH_IN_PROJECT)
```

### 2.3 Kconfig 配置

SDK 依赖 ESP-IDF 的 **Bluetooth (NimBLE)** 组件。首次构建前必须通过 `idf.py menuconfig` 完成以下配置。

#### 集成检查清单（按顺序在 menuconfig 中操作）

| # | 路径 | 选项 | 值 |
|---|------|------|:--:|
| 1 | Component config → ESP PSRAM | `Support for external, SPI-connected RAM` | `[*]` |
| 2 | Component config → ESP PSRAM → PSRAM mode | `PSRAM mode` | **OCT (八线)** |
| 3 | Component config → Bluetooth | `Bluetooth` | `[*]` |
| 4 | Component config → Bluetooth → Host | `Host` | **NimBLE - BLE only** |
| 5 | ESP Speech Recognition → model data path | `model data path` | **Read model data from flash** |
| 6 | ESP Speech Recognition → Select VAD model | `VAD model` | **vadnet1_medium** |
| 7 | Partition Table | `Partition Table` | **Custom partition table CSV** |
| 8 | Partition Table | `Custom partition CSV file` | **`partitions.csv`** |
| 9 | TaoYuAI Voice SDK Configuration | 按硬件修改引脚、音量、许可证、版本号 | 见下方 |

> **PSRAM**：SDK 内部大量任务栈（WebSocket、AFE、BLE 等）和音频处理缓冲都分配在 PSRAM 上，必须启用。ESP32-S3 的 PSRAM mode 需设为 **OCT（八线）**，不开启会导致内存不足、任务创建失败。
>
> **必须关闭 PSRAM 内存测试**：进入 `Component config → ESP PSRAM`，取消勾选 `Run memory test on SPI RAM initialization`。保存并退出 menuconfig 后，必须重新编译并烧录固件，否则启动时可能执行额外的 PSRAM 检测，影响启动时间和可用内存容易报RTC看门狗报错。
>
> **蓝牙**：即使应用不主动使用 BLE，当前 SDK 仍会编译 BLE 配网模块，因此需要开启 NimBLE。

**VAD 模型：**

SDK 运行时通过 `esp_srmodel_init("model")` 从 `model` 分区加载 AFE 所需模型；当前产品不初始化 WakeNet。

SDK 使用 `vadnet1_medium`（神经网络 VAD），相比 WebRTC VAD（`SR_VADN_WEBRTC`）具有更高的抗噪能力和更准确的人声/静音判断。**必须**选择 `SR_VADN_VADNET1_MEDIUM`。

**SDK 固定策略与应用配置：**

SDK 将 `taoyuai_sdk_config_t` 的板级默认值暴露为 menuconfig：音频和 4G 引脚、Codec 引脚、默认音量、日志等级、最终固件版本号和可选的首次许可证。`TAOYUAI_SDK_DEFAULT_CONFIG()` 在应用侧读取这些值并传给 SDK，因此修改后会生效。BLE、网络策略、AFE 时序和 OTA 策略仍固定在 SDK 内部。

```c
taoyuai_sdk_config_t cfg = TAOYUAI_SDK_DEFAULT_CONFIG();
ESP_ERROR_CHECK(taoyuai_sdk_init(&cfg));
```

每次发布整机固件时，在 menuconfig 中递增 `Final firmware version code`（默认值为 112，首次发布前务必确认）。若要预置许可证，在同一页面填写许可证字段；NVS 中已有凭据时仍优先使用 NVS。不要将包含生产密钥的 `sdkconfig` 提交到版本控制。

**MQTT 状态上报**：设备鉴权通过且完成启动检查后，SDK 会自动上报在线状态；应用层无需创建 MQTT 客户端，也不要直接向 4G 模组发送 MQTT AT 命令。应用只需在必要时通过 `taoyuai_sdk_is_mqtt_connected()` 查询状态。

### 2.4 Flash 容量配置

当前分区表按 **16MB Flash** 设计。首次接入或更换硬件时，在 `idf.py menuconfig` 中确认：

| menuconfig 路径 | 选项 | 必须值 |
|---|---|:---:|
| `Serial flasher config` | `Flash size` | **16 MB** |

对应配置应为：

```text
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y
CONFIG_ESPTOOLPY_FLASHSIZE="16MB"
```

Flash 容量必须与实际芯片一致，并且要和 `partitions.csv` 匹配。当前分区表包含两个 5MB OTA 应用分区、`model` 分区和 `storage` 分区，不能直接用于 8MB 或更小容量的 Flash。修改 Flash 容量后，应重新检查分区表并完整重新构建、烧录。

### 2.5 LittleFS 配置（提示音必需）

SDK 在 `taoyuai_sdk_init()` 内自动挂载 LittleFS，固定使用：分区标签 `storage`、挂载点 `/littlefs`。应用层**不要**重复调用 `esp_vfs_littlefs_register()`，也不需要创建文件读取或音频播放任务。

在 `idf.py menuconfig` 中确认以下 LittleFS 配置，并确保 `main/CMakeLists.txt` 中包含 `littlefs_create_partition_image(storage ../flash_data FLASH_IN_PROJECT)`：

| 路径 | 选项 | 建议值 | 原因 |
|------|------|:---:|------|
| `LittleFS` | `Maximum Number of Partitions` | ≥ 1（默认 3） | SDK 需要挂载 `storage` 分区 |
| `LittleFS` | `LITTLEFS logical page size` | 256 | 与常见 ESP32 flash 页大小一致 |
| `LittleFS` | `Maximum object name length including NULL terminator` | ≥ 64 | 支持 `prompt/power_on.pcm` 等文件名 |
| `LittleFS` | `Cache Size` | 512 | 默认值即可；必须是读/写尺寸的倍数 |

保持 LittleFS 的页面、读写和缓存参数与生成镜像时的工程配置一致；修改后必须重新执行构建，以重新生成 `storage` 分区镜像。

### 2.6 分区表配置

SDK 依赖 NimBLE、esp-sr（VAD/AEC）、Opus、esp-dsp 等大量组件，编译后的固件约 **2.8MB**。**必须使用 OTA 分区表**，包含 `ota_0` 和 `ota_1` 两个 5MB 的 app 分区用于固件回滚保护。

在项目根目录创建 `partitions.csv`（16MB Flash）：

```csv
# Name,   Type, SubType, Offset,  Size,     Flags
nvs,      data, nvs,     0x9000,  0x6000,
phy_init, data, phy,     0xf000,  0x1000,
otadata,  data, ota,     0x10000, 0x2000,
ota_0,    app,  ota_0,   0x20000, 0x500000,
ota_1,    app,  ota_1,   ,       0x500000,
model,    data, spiffs,  ,        0xA0000,
storage,  data, littlefs,,        0x300000,
```

| 分区 | 大小 | 说明 |
|------|------|------|
| `otadata` | 8KB | OTA 状态分区，记录当前启动的 app 分区 |
| `ota_0` | 5MB | 主固件分区 |
| `ota_1` | 5MB | 备用固件分区（OTA 下载到这里，校验通过后切换） |
| `model` | 640KB (0xA0000) | **SPIFFS 分区**，存放 AFE 所需模型文件 |
| `storage` | 3MB (0x300000) | **LittleFS 分区**，存放提示音 PCM 文件 |

> **OTA 分区工作原理**：设备运行在当前 OTA 应用分区，升级时固件写入另一 OTA 分区，校验通过后切换启动。如果新固件启动失败，bootloader 可按项目配置执行回滚。OTA 是否需要应用层确认，取决于 SDK 对外公开的回滚确认 API；请以 `taoyuai_sdk.h` 中实际声明为准。
>
> **注意**：`model` 分区必须是 **SPIFFS**（SubType `spiffs`），SDK 通过 `esp_srmodel_init("model")` 从该分区加载 AFE 所需模型。当前产品关闭 WakeNet，只使用 VAD + AEC。`storage` 分区使用 LittleFS，大小可按实际提示音文件调整。

### 2.7 模型分区准备

`model` 分区不会由应用代码自动创建。构建 SDK 工程后，模型镜像通常生成在：

```text
build/srmodels/srmodels.bin
```

该文件必须与当前 `esp-sr` 版本匹配，并包含 SDK 所需的 `vadnet1_medium` 模型。发布 SDK 时应同时提供对应模型资源；不要使用其他 esp-sr 版本生成的模型替换它。

烧录后应通过启动日志确认 `esp_srmodel_init("model")` 成功。如果出现 AFE 初始化失败、模型找不到或 VAD 模型不匹配，优先检查：分区标签是否为 `model`、分区类型是否为 `data/spiffs`、模型镜像是否已烧录，以及 menuconfig 中的 esp-sr 模型选项是否正确。

### 2.8 最小示例

```c
#include "taoyuai_sdk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static void on_sdk_event(const taoyuai_sdk_event_t *event, void *user_ctx)
{
    switch (event->event_id) {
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
    case TAOYUAI_EVENT_OTA_PROGRESS:
        ESP_LOGI("APP", "OTA 下载进度: %d%%", event->data.ota.progress);
        break;
    case TAOYUAI_EVENT_OTA_FAILED:
        ESP_LOGE("APP", "OTA 失败: %s",
                 esp_err_to_name(event->data.ota.error_code));
        break;
    case TAOYUAI_EVENT_OTA_READY_TO_REBOOT:
        ESP_LOGI("APP", "OTA 升级完成: %s (v%d)",
                 event->data.ota.version_name,
                 event->data.ota.target_version);
        break;
    case TAOYUAI_EVENT_LICENSE_UNAUTHORIZED:
        ESP_LOGE("APP", "设备未授权，已锁定！");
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

    // 3. 打印版本号
    ESP_LOGI("APP", "当前固件版本: v%d", taoyuai_sdk_get_firmware_version());

    // 4. 播放上电提示音
    ret = taoyuai_sdk_play_pcm("prompt/power_on.pcm");
    if (ret != ESP_OK) {
        ESP_LOGW("APP", "上电提示音播放请求失败: %s", esp_err_to_name(ret));
    }

    // 5. 检测 BLE 配网状态：蓝牙正在广播说明未绑定，进入配网模式
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (taoyuai_sdk_is_ble_provisioning()) {
        ESP_LOGI("APP", "进入 BLE 配网模式");
        ret = taoyuai_sdk_play_pcm("prompt/provisioning.pcm");
        if (ret != ESP_OK) {
            ESP_LOGW("APP", "配网提示音播放请求失败: %s", esp_err_to_name(ret));
        }
    }
}
```

> **关于系统初始化**：`taoyuai_sdk_init()` 内部会完成 `nvs_flash_init()`、`esp_netif_init()`、Wi-Fi 管理器初始化、I2S 音频初始化、LittleFS 挂载等。应用层**不要**在 SDK 初始化之前重复调用这些接口。

---

## 三、配置

### 3.1 配置结构体

```c
typedef struct {
    taoyuai_sdk_mic_pins_t   mic_pins;       // INMP441 麦克风引脚
    taoyuai_sdk_spk_pins_t   spk_pins;       // MAX98357 扬声器引脚
    taoyuai_sdk_4g_pins_t    pins_4g;        // 4G 模组 UART 引脚
    taoyuai_sdk_codec_pins_t codec_pins;     // ES7210+ES8311+NS4150B 引脚
    bool                     audio_diagnostic_only; // 仅测试音频硬件
    int                      default_volume; // 初始音量 0-100，默认 30
    int                      log_level;      // 0=None ... 5=Verbose
    const char              *license_serial; // 首次许可证，可为 NULL
    const char              *license_secret; // 首次许可证密钥，可为 NULL
    uint32_t                 firmware_version_code; // 当前整机固件版本号
} taoyuai_sdk_config_t;
```

`TAOYUAI_SDK_DEFAULT_CONFIG()` 会初始化上述全部字段。应用通常只需要修改 Codec 引脚、4G 引脚、音量、日志等级或固件版本号。服务器地址、BLE 参数、网络策略和 AFE 时序由 SDK 内部管理。

### 3.2 引脚说明

| 外设 | 字段 | 默认引脚 | 说明 |
|------|------|:---:|------|
| Codec 音频模块 | `pin_sda` / `pin_scl` | GPIO 1 / GPIO 2 | ES7210、ES8311 共用 I2C |
| | `pin_mclk` / `pin_bclk` / `pin_ws` | GPIO 15 / GPIO 14 / GPIO 13 | 共享音频时钟 |
| | `pin_din` | GPIO 12 | ES7210 SDOUT → ESP RX |
| | `pin_dout` | GPIO 16 | ESP TX → ES8311 SDIN |
| | `pin_en` | GPIO 17 | NS4150B 功放使能，高电平有效 |
| | `es8311_addr` / `es7210_addr` | `0x30` / `0x82` | 8 位 I2C 地址 |
| 4G 模组 UART | `tx_4g` | GPIO 40 | ESP32 TX → 4G 模组 RX |
| | `rx_4g` | GPIO 41 | 4G 模组 TX → ESP32 RX |

> 当前 SDK 音频驱动实际使用 `codec_pins` 初始化 ES7210 + ES8311 + NS4150B。结构体中的 `mic_pins` 和 `spk_pins` 为兼容字段，当前 Codec 音频路径不会使用它们。若需要支持 INMP441 + MAX98357，需要先扩展 SDK 的音频硬件选择逻辑。

### 3.3 使用默认配置

```c
taoyuai_sdk_config_t cfg = TAOYUAI_SDK_DEFAULT_CONFIG();
ESP_ERROR_CHECK(taoyuai_sdk_init(&cfg));
```

### 3.4 音频诊断模式

如果只想验证 Codec、I2S 和提示音，不启动 Wi-Fi、BLE、4G、OTA、MQTT、WebSocket 和 AFE，可使用：

```c
taoyuai_sdk_config_t cfg = TAOYUAI_SDK_DEFAULT_CONFIG();
cfg.audio_diagnostic_only = true;
ESP_ERROR_CHECK(taoyuai_sdk_init(&cfg));
ESP_ERROR_CHECK(taoyuai_sdk_play_pcm("prompt/test.pcm"));
```
---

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
        struct {
            int        current_version;       // 当前固件版本（NVS 持久化值）
            int        target_version;        // 服务器新固件版本
            int        progress;              // 当前下载进度 0–100
            esp_err_t  error_code;            // 失败时 ESP-IDF 错误码，成功时 ESP_OK
            char       version_name[32];      // 新固件版本名称
        } ota;                                // OTA 事件数据
    } data;
} taoyuai_sdk_event_t;
```

**注意**：`data` 内的指针在回调返回后即失效，如需持久保存请自行深拷贝。

### 4.3 可用事件列表

#### 生命周期事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_BOOTSTRAP_STARTED` | SDK 内核初始化完成，开始联网/鉴权/业务启动 | — |
| `TAOYUAI_EVENT_NETWORK_READY` | 网络就绪（WiFi 或 4G） | — |
| `TAOYUAI_EVENT_WEBSOCKET_CONNECTED` | WebSocket 已连接 | — |
| `TAOYUAI_EVENT_WEBSOCKET_DISCONNECTED` | WebSocket 断开 | — |
| `TAOYUAI_EVENT_AFE_READY` | AFE（VAD + AEC）就绪 | — |
| `TAOYUAI_EVENT_AFE_FAILED` | AFE 启动失败 | — |

> **注意**：`TAOYUAI_EVENT_BOOTSTRAP_STARTED` 在 SDK 准备好开始联网/鉴权时发布，此时网络、WebSocket 和 AFE **都尚未就绪**。如果你需要网络已连接的通知，请使用 `TAOYUAI_EVENT_NETWORK_READY`。

#### 语音事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_SPEECH_ENDED` | 语音结束（VAD 确认静音） | — |

#### 对话事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_RECOGNIZED_TEXT` | ASR 识别结果 | `data.recognized_text` |
| `TAOYUAI_EVENT_CHAT_MESSAGE` | AI 回复文本 | `data.chat_message` |
| `TAOYUAI_EVENT_DIALOG_CANCELLED` | 对话被取消/打断 | — |
| `TAOYUAI_EVENT_DIALOG_ENDED` | 对话正常结束 | — |

#### BLE 事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_BLE_BIND_CONFIRMED` | BLE 绑定成功 | — |
| `TAOYUAI_EVENT_BLE_BIND_FAILED` | BLE 绑定失败 | — |

#### WiFi 事件

| 事件 ID | 含义 |
|---------|------|
| `TAOYUAI_EVENT_WIFI_CONNECTING` | WiFi 连接中 |
| `TAOYUAI_EVENT_WIFI_CONNECTED` | WiFi 已连接 |
| `TAOYUAI_EVENT_WIFI_FAILED` | WiFi 连接失败 |
| `TAOYUAI_EVENT_WIFI_DISCONNECTED` | WiFi 断开 |

#### OTA / 授权事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_OTA_CHECK_STARTED` | 开始设备鉴权 | `data.ota` |
| `TAOYUAI_EVENT_OTA_UP_TO_DATE` | 固件已是最新版本 | `data.ota` |
| `TAOYUAI_EVENT_OTA_UPDATE_AVAILABLE` | 发现新版本 | `data.ota` |
| `TAOYUAI_EVENT_OTA_DOWNLOAD_STARTED` | 开始下载固件 | `data.ota` |
| `TAOYUAI_EVENT_OTA_PROGRESS` | 下载进度更新 | `data.ota.progress` (0-100) |
| `TAOYUAI_EVENT_OTA_VERIFYING` | 固件校验中 | `data.ota` |
| `TAOYUAI_EVENT_OTA_READY_TO_REBOOT` | 升级完成，即将重启 | `data.ota` |
| `TAOYUAI_EVENT_OTA_FAILED` | OTA 失败 | `data.ota.error_code` |
| `TAOYUAI_EVENT_LICENSE_UNAUTHORIZED` | 设备未授权（已锁定） | — |

#### 错误事件

| 事件 ID | 含义 | 携带数据 |
|---------|------|---------|
| `TAOYUAI_EVENT_ERROR` | SDK 内部错误 | `data.error.message` |
> 当前 SDK 版本主要通过 `TAOYUAI_EVENT_ERROR` 和具体的失败事件报告异常；应用不应依赖未在启动流程中出现的致命事件。

---

## 五、API 参考

### 5.1 生命周期

```c
esp_err_t taoyuai_sdk_init(const taoyuai_sdk_config_t *cfg);
```
初始化 SDK。应在 `app_main()` 早期调用（I2S 音频播放之前）。

**SDK 内部自动完成：**
1. `nvs_flash_init()` 和 `esp_netif_init()`（应用层无需重复调用）
2. 深拷贝用户配置，填充默认值
3. 创建事件组、互斥锁、消息队列
4. 初始化 Wi-Fi 管理器 / NVS / OTA 管理器
5. 从初始化配置读取当前最终固件版本号
6. 根据配置决定是否启动 BLE 配网
7. 初始化 I2S 音频（麦克风 + 扬声器）
8. 启动下行音频解码任务
9. 挂载 LittleFS（`storage` → `/littlefs`）并启动 PCM 提示音播放器
10. 发布 `TAOYUAI_EVENT_BOOTSTRAP_STARTED`，进入后台启动序列
11. 等待 BLE 绑定后自动联网
12. **网络就绪后阻塞式设备鉴权**（授权失败则锁定设备、跳过 WS/AFE）
13. 鉴权通过后连接云端语音服务并启动 AFE

`TAOYUAI_EVENT_BOOTSTRAP_STARTED` 可能在应用注册事件回调之前发布，应用不应依赖它作为业务就绪通知。业务层应使用 `TAOYUAI_EVENT_NETWORK_READY`、`TAOYUAI_EVENT_WEBSOCKET_CONNECTED` 和 `TAOYUAI_EVENT_AFE_READY`。

```c
const char *taoyuai_sdk_get_version(void);
```
获取 SDK 版本字符串（如 `"1.1.0"`）。

---

### 5.2 状态查询

| API | 返回值 | 说明 |
|-----|--------|------|
| `taoyuai_sdk_get_state()` | `taoyuai_sdk_state_t` | 当前会话状态 |
| `taoyuai_sdk_is_websocket_connected()` | `bool` | WebSocket 是否已连接 |
| `taoyuai_sdk_is_afe_running()` | `bool` | AFE（VAD + AEC）是否运行中 |
| `taoyuai_sdk_is_network_ready()` | `bool` | 网络是否就绪 |
| `taoyuai_sdk_is_mqtt_connected()` | `bool` | MQTT 状态上报是否已连接（Wi-Fi/4G） |
| `taoyuai_sdk_is_ble_provisioning()` | `bool` | BLE 配网是否正在广播（未绑定） |
| `taoyuai_sdk_get_network_mode()` | `taoyuai_sdk_network_mode_t` | 当前网络模式 |

#### 会话状态枚举

| 状态 | 含义 |
|------|------|
| `TAOYUAI_STATE_INIT` | 初始化中 |
| `TAOYUAI_STATE_IDLE` | 就绪过渡态 |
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

函数不执行文件 I/O，因而可以从事件回调中调用。返回 `ESP_ERR_TIMEOUT` 表示播放队列已满；可稍后重试。SDK 只支持原始 PCM，文件需为 **16-bit、单声道、小端序**，采样率必须与目标硬件的提示音播放配置一致。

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
bool taoyuai_sdk_is_ble_provisioning(void); // 查询 BLE 是否正在广播（未绑定）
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
停止当前 WebSocket 传输并暂停 AFE 上行。该接口不会执行整机重启；如需完整重启，请由应用调用 `esp_restart()`。

#### MQTT 状态上报

SDK 会自动完成 MQTT 在线状态上报，应用层无需创建 MQTT 客户端，也不要直接向 4G 模组发送 AT 命令。

```c
bool connected = taoyuai_sdk_is_mqtt_connected();
taoyuai_sdk_stop_mqtt();  // 主动停止在线状态上报
```

---

### 5.7 OTA 升级控制

#### 5.7.1 OTA 流程概述

SDK 的 OTA 使用**淘鱼授权平台**进行设备鉴权和固件管理。开机启动顺序为：

```
上电 → 基础初始化
  ↓
网络就绪
  ↓
═══ 阻塞等待 OTA 鉴权结果 ═══
  ├─ 未授权 → 锁定设备：不启动 MQTT、WebSocket、AFE、语音业务和自动重连
  ├─ 已最新 → 启动在线状态上报 → 云端语音服务 → AFE
  └─ 有新固件 → 下载 → Flash 写入 → 镜像校验 → 自动重启
```

> **阻塞式设计**：鉴权完成前不会启动 WebSocket 和 AFE。这确保：
> - 未授权设备不会发出提示音、不会启动自由对话上行
> - 有新固件时不会浪费时间初始化 AFE 和连接 WebSocket
> - 重启后由新固件自身传入的 `firmware_version_code` 作为版本基准

#### 5.7.2 下载链路与进度

- **Wi-Fi**：使用 `esp_https_ota` 分步下载。每次读取数据后发布
  `TAOYUAI_EVENT_OTA_PROGRESS`，可通过 `data.ota.progress` 更新 UI。
- **4G（ML307）**：使用 HTTPS `Range` 分段请求；每段 body 为 6144 字节，
  模组仅缓存当前段（缓存配置为 8192 字节）后直接写入 ESP32 OTA 分区，不使用模组文件系统。
- **4G 服务端要求**：固件 URL 必须是 HTTPS，且 CDN/服务器必须支持 HTTP Range，
  每段请求必须返回 `206 Partial Content`。不满足时 OTA 会安全失败，不会写入不完整镜像。
- **超时**：OTA 超时策略由 SDK 内部管理，应用层无需配置。
- **取消**：调用 `taoyuai_sdk_ota_cancel()` 后，Wi-Fi 会在下一次读取后停止；4G 会在当前
  分段完成后停止。两种路径都会放弃未完成 OTA 分区写入。

#### 5.7.3 固件回滚保护

OTA 下载完成后，固件会写入备用 OTA 分区并重启。是否自动回滚由分区表和 bootloader 配置决定，应用层无需调用额外的回滚确认接口。

#### 5.7.4 版本号来源

固件版本号由应用的 `cfg.firmware_version_code` 提供，代表当前正在运行的最终整机固件。每个 OTA 镜像都必须使用其自身的递增版本号构建。SDK 在 OTA 升级成功后会将新版本写入 NVS 并同步更新运行时内存值。

#### 5.7.5 API

```c
esp_err_t taoyuai_sdk_ota_set_license(const char *serial, const char *secret);
```
写入/更新企业许可证凭据到 NVS。可单独传递 `serial` 或 `secret`，`NULL` 表示不修改对应字段。

```c
// 工厂烧录时一次性写入
taoyuai_sdk_ota_set_license("ENT-*********", "sk-**************************");

// 后续只更新密钥
taoyuai_sdk_ota_set_license(NULL, "sk-新密钥");
```

```c
bool taoyuai_sdk_ota_is_authorized(void);
```
查询设备是否已通过许可证鉴权。鉴权完成前返回 `false`。

```c
int taoyuai_sdk_get_firmware_version(void);
```
获取当前最终应用固件版本号。OTA 升级成功后会更新当前会话值，重启后以新固件传入的版本号为准。

```c
esp_err_t taoyuai_sdk_ota_check_async(void);   // 异步检查更新（仅鉴权+比对，不下载）
esp_err_t taoyuai_sdk_ota_start_async(void);   // 异步执行完整升级（鉴权+下载+安装）
esp_err_t taoyuai_sdk_ota_cancel(void);        // 请求取消当前 OTA 任务
bool taoyuai_sdk_ota_is_busy(void);            // OTA 是否正在运行
```

> **一般不需要主动调用**：SDK 默认在网络就绪后自动执行完整鉴权和升级流程，用户只需监听 OTA 事件即可。

---

## 六、提示音资源

SDK 不包含提示音文件。用户只需将 PCM 文件放入应用的 `flash_data/` 目录，构建系统会自动将其打包到 `storage`（LittleFS）分区；运行时通过 `taoyuai_sdk_play_pcm()` 填写相对文件名即可。无需包含 `esp_littlefs.h`、`littlefs_pcm.h`，也无需自行解码、读取或调用 I2S。

**格式要求**：16-bit / mono / little-endian PCM，当前 Codec 播放采样率为 24 kHz。

**PCM 文件制作**（使用 ffmpeg 从 WAV 转为 PCM）：

```bash
ffmpeg -i input.wav -f s16le -acodec pcm_s16le -ac 1 -ar 24000 output.pcm
```

参数说明：
- `-f s16le`：16-bit 小端序原始 PCM
- `-ac 1`：单声道
- `-ar 24000`：Codec 播放采样率。AFE 麦克风采样率为 16 kHz，两者不要混淆。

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
    ├── provisioning.pcm   # 配网模式提示音
    ├── shutdown.pcm       # 关机提示音
    └── mute_1.pcm         # 静音尾垫（可选）
```

> 以上文件为推荐列表，非强制。`flash_data/` 目录不存在时需手动创建。提示音文件名可自定义，只要在 `taoyuai_sdk_play_pcm()` 中使用一致路径即可。

---

## 七、VAD 语音活动检测

SDK 使用 esp-sr 的 **vadnet1_medium** 模型进行语音活动检测。

### 模型配置

| 配置项 | 说明 |
|--------|------|
| VAD 模型 | `vadnet1_medium`（神经网络 VAD，选中 `SR_VADN_VADNET1_MEDIUM`） |
| 人声确认窗口 | `SDK_AFE_SPEECH_CONFIRM_MS`（默认 300ms） |
| 静音确认窗口 | `SDK_AFE_SILENCE_CONFIRM_MS`（默认 300ms） |

### 工作原理

1. **持续监听**：AFE 启动后直接进入自由对话，WakeNet 不初始化。
2. **人声确认**：VAD 连续检测到人声 ≥ `SPEECH_CONFIRM_MS`（300ms）→ 确认用户开始说话，开始上行音频流。
3. **静音确认**：VAD 连续检测到静音 ≥ `SILENCE_CONFIRM_MS`（300ms）→ 确认用户说完，结束上行。
4. **播放打断**：AI 播放期间，VAD 与 AEC 输出能量门控连续通过后发送 cancel，并保留预录 PCM 承接下一轮上行。

### 调参建议

| 场景 | SPEECH_CONFIRM_MS | SILENCE_CONFIRM_MS | 效果 |
|------|:---:|:---:|------|
| 快速响应 | 200 | 200 | 说话后更快结束，但可能误判短停顿 |
| 平衡（默认） | 300 | 300 | 适合大多数场景 |
| 长句优先 | 500 | 600 | 容忍更长的句间停顿 |

> 以上参数是 SDK 内部固定策略，应用层无法通过 menuconfig 修改。

---

## 八、用户接入检查清单

### 用户需要完成

1. 将 `sdk/taoyuai_sdk` 放入项目，并在根 `CMakeLists.txt` 中注册 `sdk`。
2. 在 `main/CMakeLists.txt` 中声明 `REQUIRES taoyuai_sdk joltwallet__littlefs`。
3. 准备与 SDK 兼容的 `model` 模型分区和 `storage` LittleFS 分区。
4. 将提示音放入 `flash_data/`，并配置 `littlefs_create_partition_image(storage ../flash_data FLASH_IN_PROJECT)`。
5. 在 menuconfig 中确认 PSRAM、NimBLE、esp-sr 模型和自定义分区表配置。
6. 根据实际硬件修改 `TAOYUAI_SDK_DEFAULT_CONFIG()` 返回的引脚配置。
7. 在 `app_main()` 中调用 `taoyuai_sdk_init()` 并注册事件回调。

### 用户不需要完成

- 不需要创建 WebSocket、AFE、Opus 编解码或音频播放任务。
- 不需要自行挂载 LittleFS 或读取 PCM 文件。
- 不需要自行处理 `start`、`done`、`cancel` 等语音协议帧。
- 不要直接包含 `sdk_private.h`，也不要修改 `managed_components/`。
- 4G 模式下不要绕过 SDK 直接发送 UART 或 MQTT AT 命令。

### 首次启动日志检查

正常启动通常应依次看到以下阶段对应的事件：

```text
TAOYUAI_EVENT_NETWORK_READY
TAOYUAI_EVENT_WEBSOCKET_CONNECTED
TAOYUAI_EVENT_AFE_READY
```

如果设备未绑定，首先会进入 BLE 配网；如果出现 `TAOYUAI_EVENT_LICENSE_UNAUTHORIZED`，需要检查许可证配置和设备授权状态。若 AFE 启动失败，优先检查 `model` 分区、esp-sr 版本、PSRAM 和 VAD 模型配置。

---

## 九、注意事项

1. **OTA 启动顺序**：SDK 在网络就绪后自动执行鉴权和固件检查；鉴权通过后启动云端语音业务。未授权时会发布 `LICENSE_UNAUTHORIZED` 事件，应用层应显示授权失败状态。

2. **OTA 回滚保护**：OTA 行为由分区表和 bootloader 配置决定。当前公开 SDK API 不包含回滚确认函数，不要在应用层自行声明不存在的 API。

3. **4G 模式**：需要额外的 UART 硬件连接，默认 GPIO 为 TX=40、RX=41。MQTT 使用 SDK 内部实现；不要与 SDK 并发发送 MQTT 或其他模组 AT 命令。4G OTA 使用 HTTPS Range 分段下载，固件服务器必须支持 Range 请求并返回 `206 Partial Content`。

4. **首次上电**：如果没有 BLE 绑定记录，设备会自动进入 BLE 配网模式，等待手机 App 配网。可通过 `taoyuai_sdk_is_ble_provisioning()` 检测蓝牙是否正在广播，若为 `true` 说明设备未绑定，可播放配网提示音引导用户操作。配网成功后自动保存 WiFi 凭据并跳过后续的 BLE 流程。

5. **版本号管理**：每次发布新固件时，需要递增 `FIRMWARE_VERSION_CODE`（menuconfig 默认值 112，首次发布前务必修改）并在淘鱼后台填写对应的版本号。设备端的版本号在初始化时从 `cfg.firmware_version_code` 获取，OTA 升级成功后更新 NVS 保持持久化。

6. **系统初始化**：以 SDK 版本对应的公开头文件和发布说明为准。应用层不要重复创建 SDK 已管理的 Wi-Fi、音频、LittleFS、WebSocket、MQTT 和 AFE 资源。

7. **自由对话延迟**：设备启动后持续监听；用户起音到开始上报由 AFE VAD 与应用层确认窗口决定。

8. **flash_data/ 目录**：PCM 提示音文件需放入此目录，构建时自动打包到 LittleFS 分区。如目录不存在请手动创建。

9. **依赖版本**：强烈建议使用第一章列出的经过测试的依赖版本。使用不兼容的版本（尤其是 esp-sr）可能导致运行时崩溃或功能异常。
