# ESP32 OpenWrt Monitor

基于 ESP32 和 ST7789 彩色显示屏的 OpenWrt 路由器硬件监控面板。通过 OpenWrt 的 ubus RPC 接口实时采集路由器运行状态，并在拟物风格 UI 上可视化展示。

## 功能特性

- **路由器状态监控**
  - CPU 占用率（通过 `/proc/stat` 精确计算，支持多核）
  - 内存使用量/占用率
  - 网络上下行速率（实时）
  - 系统负载（1/5/15 分钟平均值）
  - DHCP 客户端数量
  - WAN IP 地址
  - 系统运行时长

- **显示 UI**
  - 240×240 ST7789 SPI 彩色 TFT 显示屏
  - 拟物风格（Skeuomorphic）深色科技风设计
  - CPU / 内存趋势迷你折线图
  - 彩色进度条（绿 → 黄 → 红 阈值指示）
  - 开机画面、WiFi 连接页面、错误页面、诊断页面
  - WiFi / 页面加载状态动画

- **架构设计**
  - 异步数据采集：FreeRTOS 双核分离，数据抓取在 Core 1 运行，不阻塞 UI
  - WiFi 自动重连状态机（3 次重试 + 8 秒冷却）
  - OpenWrt ubus RPC 自动登录与 session 管理
  - NTP 自动同步（通过路由器获取时间）

## 硬件需求

| 组件 | 型号 / 规格 |
|------|------------|
| 主控 | ESP32 DevKit（ESP32-WROOM-32 或兼容型号） |
| 显示屏 | 1.3 寸 / 1.54 寸 ST7789 SPI TFT，分辨率 240×240 |
| 连接 | 杜邦线 / PCB 焊接 |
| 电源 | USB 5V 或 3.3V 供电 |

## 引脚连接

| TFT 引脚 | ESP32 GPIO |
|---------|-----------|
| CS      | GPIO 5    |
| DC      | GPIO 16   |
| RST     | GPIO 17   |
| BLK     | GPIO 22   |
| SCLK    | GPIO 18   |
| MOSI    | GPIO 23   |

## 快速开始

### 1. 安装 PlatformIO

推荐使用 VS Code + PlatformIO IDE 扩展。

### 2. 克隆项目

```bash
git clone https://github.com/your-username/esp32_openwrt_monitor.git
cd esp32_openwrt_monitor
```

### 3. 修改配置

编辑 [src/config.h](src/config.h)，填入您的网络和路由器信息：

```c
#define WIFI_SSID       "your_wifi_ssid"
#define WIFI_PASSWORD   "your_wifi_password"
#define ROUTER_IP       "192.168.1.1"
#define ROUTER_PORT     80
#define ROUTER_USER     "root"
#define ROUTER_PASS     "your_router_password"
```

> 路由器需要启用 ubus 访问（OpenWrt 默认开启）。

### 4. 编译与上传

```bash
pio run -t upload
```

### 5. 查看串口日志（可选）

```bash
pio device monitor -b 115200
```

## 项目结构

```
├── src/
│   ├── main.cpp                 # 程序入口：初始化、WiFi 管理、异步数据采集、主循环
│   ├── config.h                 # 配置文件：WiFi 凭证、路由器地址、引脚、定时参数
│   ├── wifi_manager.h/cpp       # WiFi 连接状态机管理
│   ├── openwrt_client.h/cpp     # OpenWrt ubus RPC 客户端：登录、数据采集
│   └── display_manager.h/cpp    # ST7789 显示驱动与拟物风格 UI 绘制
├── platformio.ini               # PlatformIO 项目配置
├── .vscode/                     # VS Code 配置
├── .trae/                       # 设计文档
└── lib/                         # 第三方 Python 依赖（仅限开发环境）
```

## 核心模块说明

### 数据采集 ([openwrt_client.cpp](src/openwrt_client.cpp))

通过 OpenWrt 的 ubus JSON-RPC 接口采集数据：
- `system` 对象：获取运行时长、系统负载、内存信息
- `file.read` 方法：读取 `/proc/stat` 精确计算 CPU 占用率
- `network.interface` 对象：获取 WAN IP 和物理设备名
- `network.device` 对象：获取网络收发字节数和实时速率
- `luci-rpc.getDHCPLeases` 方法：获取 DHCP 客户端数量

### WiFi 管理 ([wifi_manager.cpp](src/wifi_manager.cpp))

有限状态机实现：

```
IDLE → CONNECTING → CONNECTED
               ↘ → FAILED → (8s冷却) → IDLE
```

- 超时重试机制（5 秒超时，最多 3 次）
- 失败后 8 秒冷却期后自动重连

### 显示系统 ([display_manager.cpp](src/display_manager.cpp))

6 个画面：

| 画面 | 触发条件 | 内容 |
|------|---------|------|
| 诊断画面 | 启动时 | 红绿蓝闪烁 + 引脚配置信息 |
| 开机画面 | 诊断完成后 | 品牌标题 + "Starting up..." |
| WiFi 连接画面 | WiFi 连接中 | 黄色 LED 动画 + SSID + 重试计数 + 动画进度条 |
| 错误画面 | WiFi 失败 | 红色 X 图标 + 错误消息 |
| 加载中画面 | 首次获取数据 | 旋转动画 + "Fetching..." |
| 主仪表盘 | 数据到达后 | CPU/MEM 卡片 + 趋势图 + 网络速率 + 系统信息 |

### 异步架构 ([main.cpp](src/main.cpp))

```
Core 1 (data fetch)              Core 0 (main loop)
┌─────────────────┐              ┌──────────────────┐
│  fetchTask()     │  volatile   │  loop()           │
│  while true:     │ ──── vars ─→│  wifi.loop()      │
│    wait request  │             │  display.update() │
│    http request  │             │  updateTime()     │
│    set done flag │             │  toggle LED       │
└─────────────────┘              └──────────────────┘
```

## 配置选项

[config.h](src/config.h) 中可自定义的参数：

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `WIFI_SSID` / `WIFI_PASSWORD` | 你的 WiFi | WiFi 连接凭证 |
| `ROUTER_IP` / `ROUTER_PORT` | 192.168.1.1:80 | 路由器地址 |
| `ROUTER_USER` / `ROUTER_PASS` | root | 路由器登录凭据 |
| `UPDATE_INTERVAL_MS` | 2000 | 数据刷新间隔（毫秒） |
| `WIFI_TIMEOUT_MS` | 5000 | WiFi 连接超时 |
| `HTTP_TIMEOUT_MS` | 5000 | HTTP 请求超时 |
| `HISTORY_SIZE` | 24 | 趋势图历史采样点数 |
| `SCREEN_WIDTH/HEIGHT` | 240×240 | 屏幕分辨率 |

## 构建说明

### 依赖库

通过 [platformio.ini](platformio.ini) 自动管理：

- `Adafruit ST7735 and ST7789 Library` ^1.10.4
- `Adafruit GFX Library` ^1.11.10
- `ArduinoJson` ^7.0.4

### 编译命令

```bash
pio run                   # 编译
pio run -t upload         # 编译并上传
pio run -t clean          # 清理
```

## 故障排除

| 问题 | 可能原因 | 解决方法 |
|------|---------|---------|
| 屏幕不亮 | BLK 引脚电平 / 接线错误 | 确认 BLK 接 GPIO 22，检查接线 |
| WiFi 连接失败 | SSID/密码错误 | 检查 config.h 中的 WiFi 配置 |
| 数据获取失败 | 路由器 ubus 未启用 | 确认 OpenWrt 版本，尝试 `curl http://192.168.1.1/ubus` |
| 数据不更新 | 路由器 IP/端口错误 | 确认 ROUTER_IP 和 ROUTER_PORT 正确 |
| 编译失败 | 依赖库版本不匹配 | 执行 `pio update` 更新库索引 |
| 显示屏花屏 | SPI 速率过高 | 在 `begin()` 中降低 SPI 频率 |

## 鸣谢

- [OpenWrt](https://openwrt.org/) — 开源路由器固件
- [PlatformIO](https://platformio.org/) — 嵌入式开发平台
- [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library) — 图形库
- [ArduinoJson](https://arduinojson.org/) — JSON 解析库

## 许可

MIT License
