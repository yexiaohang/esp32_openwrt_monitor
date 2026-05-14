# UI 拟物风格全面重设计 Plan

## 1. 摘要

将 ESP32 OpenWrt Monitor 项目所有 UI 画面（开机页面、WiFi 连接页面、错误页面、诊断页面、主仪表盘）全面推翻重做。目标风格：**拟物风格 (Skeuomorphic) + 深色科技风配色**，模拟服务器机柜监控面板的视觉感受。所有现有数据（CPU/内存/网络/负载/WAN IP/客户端数/运行时长）全部保留，但布局更紧凑、视觉层次更清晰。

仅修改 `display_manager.h` 和 `display_manager.cpp` 两个文件。`main.cpp`、`config.h`、`openwrt_client.h`、`wifi_manager.h/cpp` **均不修改**。

---

## 2. 设计方向确认

| 决策项 | 选择 |
|---|---|
| 视觉风格 | 拟物风格 — 圆角面板、凸起效果、LED 状态灯、阴影层次 |
| 核心指标 | 大字体数值 + 横向进度条 |
| 数据范围 | 全部保留（CPU/内存/网络/负载/运行时长/WAN IP/客户端数） |
| 辅助页面 | 全部重做 |
| 色彩方案 | 深色科技风 — 深蓝/黑底色、Cyan 主色调、Green/Red 状态 |
| 字体 | 使用 GFX 自定义字体渲染大号百分比数值 |

---

## 3. 当前状态分析

- **屏幕**: ST7789 240×240，SPI 驱动
- **图形库**: Adafruit GFX Library 1.12.6 — 支持圆角矩形、圆、椭圆、三角形、位图、自定义 GFX 字体
- **可用 GFX 字体**: FreeSans/FreeMono/FreeSerif 系列 9pt-24pt，Picopixel, TomThumb 等
- **数据模型** (`RouterStatus`): cpuUsage, memTotal/Free/Buffered, memUsage, uptime, rxRate, txRate, loadAvg1/5/15, cpuCores, clients, wanIP
- **Flash 占用**: 71.0% (930KB / 1310KB) — 有空间引入自定义字体
- **公共 API**: `begin()`, `showBootScreen()`, `showError(msg)`, `showConnecting(attempt, elapsed)`, `update(status, wifiConnected)`, `updateTime()`, `runDiagnostics()` — 签名全部不变

---

## 4. 修改文件清单

| 文件 | 操作 |
|---|---|
| `src/display_manager.h` | 重写 — 更新私有方法签名，添加字体指针 |
| `src/display_manager.cpp` | 完全重写 — 所有画面重新实现 |
| `src/config.h` | 不修改 |
| `src/main.cpp` | 不修改 |
| `src/wifi_manager.h/cpp` | 不修改 |
| `src/openwrt_client.h/cpp` | 不修改 |
| `platformio.ini` | 不修改 |

---

## 5. 视觉设计系统

### 5.1 调色板

```
深色背景        0x0000  (纯黑 BG)
面板底色        0x0145  (深蓝灰，模拟金属面板)
面板高光边      0x031F  (顶部/左边缘亮线 — 凸起效果)
面板阴影边      0x0002  (底部/右边缘暗线 — 凸起效果)
面板边框        0x3186  (中灰蓝描边)
活动色(Cyan)    0x07FF
正常(Green)     0x07E0
警告(Yellow)    0xFFE0
危险(Red)       0xF800
文字白          0xFFFF
文字灰          0x8410
文字暗          0x4208
进度条底色      0x2945  (深蓝)
状态栏底色      0x0126  (深蓝黑)
```

### 5.2 面板绘制规范

每个面板块遵循拟物规则：
1. 先画 2px 的深色阴影偏移 (panel 右下)
2. 画面板底色 fillRoundRect
3. 画顶部/左边缘 1px 亮线 (drawFastHLine / drawFastVLine，高光色)
4. 画底部/右边缘 1px 暗线 (阴影色)
5. 画面板边框 drawRoundRect

### 5.3 字体策略

- 大号百分比数值: `FreeSansBold12pt7b` (~16px 高) — 用于 CPU% / MEM%
- 中号标签: 内置 5×7，`setTextSize(1)`
- 小号注释: 内置 5×7，`setTextSize(1)`，灰色

---

## 6. 逐屏详细设计

### 6.1 主仪表盘 `update(status, wifiConnected)` — 240×240

```
┌──────────────────────────────────────┐ y=0
│ [状态栏: WiFi灯 + OWRT + UP时长 + 时间] │ h=14
├──────────────────────────────────────┤ y=14
│ ┌────────────────────────────────┐   │ y=16
│ │ CPU                    23%     │   │ h=58 (面板: 内边距8, 大数字)
│ │ ████████████████░░░░░░░░░░░░  │   │ 进度条 h=10
│ │ ╱╲╱╲╱╲ mini-graph (18px高)   │   │ 迷你趋势图
│ └────────────────────────────────┘   │ y=76
│ ┌────────────────────────────────┐   │ y=78
│ │ MEM             128 / 512 MB   │   │ h=58 (同上结构)
│ │ 25%                            │   │
│ │ ██████████░░░░░░░░░░░░░░░░░░  │   │
│ │ ╱╲╱╲╱╲ mini-graph             │   │
│ └────────────────────────────────┘   │ y=138
│ ┌────────────────────────────────┐   │ y=140
│ │ ↓ 1.2 MB/s    │    ↑ 340 KB/s │   │ h=36 (左右分栏)
│ └────────────────────────────────┘   │ y=178
│ Load 0.23 0.15 0.10    Clients 8    │ y=182
│ WAN  220.181.108.177               │ y=198
│──────────────────────────────────────│ y=228
│       ESP32 OWRT MON v1.0            │ y=230
└──────────────────────────────────────┘ y=240
```

**关键实现细节:**
- CPU/MEM 面板用大号 GFX 字体画百分比，`FreeSansBold12pt7b`
- 进度条高度从 8px 增加到 10px，带圆角
- 面板之间间距 2px，面板离边缘 4px
- 加载中状态 (status.valid==false): 面板区显示旋转指示器 + "Fetching..."

### 6.2 开机画面 `showBootScreen()`

```
┌──────────────────────────────────────┐
│                                      │
│          ┌──────────────────┐        │ 面板框
│          │                  │        │
│          │  OpenWrt Monitor │        │ 大号文字
│          │                  │        │
│          │  Starting up...  │        │ 小号文字
│          │                  │        │
│          └──────────────────┘        │
│                                      │
│         ● ESP32 OWRT MON             │  底部标注 + LED 点
└──────────────────────────────────────┘
```

- 屏幕中央一个凸起面板，内部显示品牌文字
- 底部小字 + LED 绿灯点
- 简洁、拟物、有品质感

### 6.3 WiFi 连接页面 `showConnecting(attempt, elapsed)`

```
┌──────────────────────────────────────┐
│                                      │
│          ┌──────────────────┐        │
│          │  ● Connecting... │        │ LED 动画点 + 文字
│          │                  │        │
│          │  2400MHz         │        │ SSID 名称
│          │  192.168.20.1:80 │        │ 路由器地址
│          │                  │        │
│          │  Attempt 1 / 3   │        │ 重试计数
│          │  Elapsed: 3s     │        │ 已用时间
│          └──────────────────┘        │
│                                      │
│        ████████░░░░░░░░░░░░░░        │ 宽进度条动画 (无实际百分比)
└──────────────────────────────────────┘
```

- 凸起面板中心放置所有连接信息
- LED 圆点与文字 "Connecting" 同行，圆点用动画闪烁
- 底部宽进度条纯动画（来回扫描），不与实际进度挂钩
- 重试时 Attempt 数字递增

### 6.4 错误页面 `showError(msg)`

```
┌──────────────────────────────────────┐
│                                      │
│              ╳                      │ 大号 X 符号 (drawLine 绘制)
│                                      │
│             ERROR                    │ 红色大字
│                                      │
│          WiFi Failed                 │ 具体错误消息
│                                      │
│        Check Router                  │ 提示文字
│                                      │
└──────────────────────────────────────┘
```

- 屏幕中央大号 X 符号（两条 drawLine 交叉）
- 红色 "ERROR" 大字
- 灰色错误消息
- 底部提示

### 6.5 诊断页面 `runDiagnostics()`

保持红绿蓝全屏闪烁 500ms 的结构不变，但闪烁后的信息展示改为面板式：
- 面板标题 "ST7789 Init OK"
- 面板内逐行显示引脚配置
- 底部显示分辨率 "240x240"

---

## 7. 实现步骤

### Step 1: 更新 `display_manager.h`
- 移除旧的 `_drawCpuCard` / `_drawMemCard` / `_drawNetworkCard` / `_drawInfoLines` 声明
- 新增拟物风格绘制方法声明:
  - `_drawPanel(int x, int y, int w, int h, int r)` — 通用凸起面板
  - `_drawLed(int cx, int cy, int r, uint16_t color, bool on)` — LED 指示灯
  - `_drawDashboard(const RouterStatus &s, bool wifiConnected)` — 主仪表盘
  - `_drawSparkline(int x, int y, int w, int h, float *data, ...)` — 保留迷你折线
  - `_formatBytes`, `_formatUptime`, `_barColor` — 保留
- 添加 `GFXfont *_titleFont` 字体指针成员

### Step 2: 完全重写 `display_manager.cpp`
1. **颜色宏** — 重定义为拟物面板系配色
2. **`begin()`** — 同现逻辑，增加字体初始化
3. **`_drawPanel()`** — 核心面板绘制函数（阴影+底色+高光+暗边+边框）
4. **`_drawLed()`** — LED 圆点（实心圆+外圈描边）
5. **主仪表盘** — 按 6.1 布局绘制
6. **开机画面** — 6.2
7. **WiFi 连接页面** — 6.3 (含动画进度条)
8. **错误页面** — 6.4
9. **诊断页面** — 6.5
10. **辅助方法** — `_formatBytes`, `_formatUptime`, `_barColor` 保持不变

### Step 3: 编译验证
- 执行 `pio run` 确保 0 error
- 检查 Flash 占用不超 75%

---

## 8. 不变项 (Constraints)

- `display_manager.h` 的 **public API 签名完全不变**
- `main.cpp` 零修改
- `config.h` 零修改
- 其他模块零修改
- 数据模型 `RouterStatus` 零修改
- 历史数据缓冲区 `_cpuHistory`/`_memHistory` 保持现有逻辑

---

## 9. 风险与应对

| 风险 | 应对 |
|---|---|
| GFX 字体增加 Flash 占用过大 | 仅引入 `FreeSansBold12pt7b` (~5KB)，如超标改用内置字体大 size |
| 拟物面板多层绘制导致闪烁 | 先 fillRect 清空区域，再一次性画全部面板，避免逐层重绘 |
| ST7789 240×240 下 textSize 2 太大 | 百分比数字用 GFX 字体，标签用 size=1 |
| `fillArc` 不存在 | 用 `fillCircle` + `fillRect` 遮罩模拟半圆弧 |

---

## 10. 验证清单

- [ ] `pio run` 编译成功，0 errors
- [ ] Flash < 75%
- [ ] 主仪表盘: CPU/MEM/网络/负载/WAN IP/Clients 全部可见
- [ ] 面板有凸起视觉效果（高光+阴影边）
- [ ] 大号百分比数字清晰可读
- [ ] 开机画面显示正确品牌信息
- [ ] WiFi 连接页面显示 SSID、Attempt 计数、动画
- [ ] 错误页面显示 X 图标 + 错误消息
- [ ] 进度条颜色随阈值变化（绿→黄→红）
