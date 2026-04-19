# 🏎️ BLE Steering Wheel Hub (OpenFFB / Sim Racing)

本项目是一个面向 Sim Racing 场景的无线方向盘控制盘面（Hub）系统，用于把方向盘上的按钮、拨片、编码器与电池管理整合到一套独立工作的无线终端中，并通过 **BLE HID Gamepad** 的方式直接接入 Windows。

系统基于 **nRF52840 SuperMini / Nice!Nano V2 兼容板** 开发，目标不是做一个“能亮就行”的实验板，而是做一套真正可以安装到方向盘内部、能够完成输入采集、无线通信、低功耗休眠与样机验证闭环的软硬件原型。

本项目的结构设计参考了开源社区已有的方向盘 Hub 方案，并在此基础上，围绕**双板架构、输入扩展、无线化、电池管理与后续外设拓展**做了针对性重构。当前仓库不仅包含固件代码，也包含当前版本的硬件制造文件和机械导出文件，便于完整展示这个项目从设计、实现到样机验证的过程。

---

## ✨ 核心工程亮点 (Engineering Highlights)

### 🪞 1. 单图纸双角色：双板复用架构 (Master / Slave via PCB Reuse)
为了降低打样成本并减少方向盘内部线束复杂度，本项目采用了**左主右从**的双板方案：

- **左板 (Master)**：焊接 nRF52840 MCU，负责 BLE 通信、本地按键读取、电池采样、蜂鸣器控制与系统电源管理
- **右板 (Slave)**：不焊 MCU，通过两片级联 `74HC165` 作为并入串出输入扩展板
- **板间连接**：右板原本分散的多路按键信号，被压缩为 `VCC / GND / SCK / MISO / PL` 五根线完成回传

这类设计的意义不只是“省几根线”，而是把方向盘内部最难处理的事情之一，也就是**空间受限条件下的布线复杂度与机械可靠性**，降到了一个可维护的范围。

### 🛡️ 2. 以抗干扰和可调试为前提的输入系统
方向盘工作环境本身就靠近直驱伺服系统，电磁环境并不友好。因此本项目在输入系统设计上，优先考虑的不是“引脚够不够”，而是：

- 输入链路是否可稳定去抖
- 编码器是否会在快速旋转时丢步或反跳
- 从板输入是否能通过原始位流进行独立诊断
- 出现飞线或映射调整后，固件是否能最小代价校准

为此，固件中保留了专门的硬件测试入口、BLE UART 调试命令、74HC165 位映射表与原始数据输出接口，便于从“按键现象”反推到“位序 / 时序 / 焊接 / 逻辑”的具体问题。

### ⚡ 3. 编码器与按钮混合输入的状态机处理
这个项目中并不是所有输入都适合按“普通按键”来处理：

- 左侧 EC11 编码器被处理为 **CW / CCW 两个脉冲按钮**
- 右侧 7-way 的旋转部分也通过 **正交解码状态机** 输出为两个脉冲按钮
- 普通按键和拨片则走稳定态按键逻辑与去抖流程

这背后体现的是一个很实际的工程判断：**旋转编码器的价值不在于读出某一时刻的电平，而在于正确恢复状态变化过程。**

### 🔋 4. 无线方向盘所必须面对的电源管理问题
无线方向盘项目真正和“普通按键盒”拉开差距的地方，通常不是按钮数量，而是：

- 设备是否能在空闲时自动休眠
- 是否能从按键事件安全唤醒
- 是否能在系统层面对电池电压做基本上报
- 是否为后续屏幕、灯效和无线充电预留接口

本项目当前已经实现 BLE 电池服务、120 秒空闲进入 `System OFF`、左侧直连按键唤醒，以及 I2C / LED 扩展引脚预留。无线充电、LED、OLED 则作为下一阶段继续完善。

---

## 🧰 硬件架构详解 (Hardware Architecture)

### 系统分工

| 模块 | 左板 (Master) | 右板 (Slave) |
| :--- | :--- | :--- |
| **主控核心** | nRF52840 SuperMini / Nice!Nano 兼容板 | 无 MCU |
| **本地输入** | 正面按钮 x6、左拨片 x1、EC11 编码器 x1 | 正面按钮 x6、右拨片 x1、7-Way x1 |
| **扩展逻辑** | 直接 GPIO + BLE 主控 | `74HC165 x2` 级联，经 SPI 回传 |
| **电源相关** | 电池、电压采样、蜂鸣器、休眠唤醒 | 由主板供电 |
| **扩展预留** | I2C 屏幕、LED 数据接口 | 无 |

### nRF52840 引脚映射表 (Pinout Definition)

以下引脚表直接对应当前仓库中的 [src/pin_map.h](src/pin_map.h)：

#### SPI 总线（用于读取右板 74HC165）
- `SCK`: `P0.06`
- `MISO / DATA`: `P0.17`
- `PL / Latch`: `P0.08`

#### 扩展接口
- `SDA`: `P0.09`
- `SCL`: `P0.10`
- `LED_DATA`: `P1.11`

#### 左板本地输入
- `BAT_ADC`: `P0.31`
- `BUZZER`: `P0.20`
- `PADDLE_L`: `P0.29`
- `ENC_SW`: `P0.02`
- `ENC_A`: `P1.15`
- `ENC_B`: `P1.13`
- `BTN_L1 ~ L6`: `P0.22, P0.24, P1.00, P0.11, P1.04, P1.06`

### 当前已知硬件说明

- `P0.09 / P0.10` 是 nRF52 的 NFC 复用脚，固件通过 `CONFIG_NFCT_PINS_AS_GPIOS` 将其释放为普通 GPIO
- 右板输入顺序并不是“天然稳定”的，因此当前固件显式保留了一层 `bit -> signal` 映射表
- 当前 `daily-use` 固件中，右侧 7-way 的方向与按压输入已被屏蔽，只保留其旋转编码器功能

---

## 💻 固件架构与代码详解 (Firmware Architecture & Code Walkthrough)

这一部分是当前 README 相比普通项目介绍额外加强的重点：不仅说明“实现了什么”，还说明**代码是如何工作的**。

### 1. 固件分层概览

当前源码位于 `src/`，主逻辑拆分为以下几个模块：

- [src/pin_map.h](src/pin_map.h)：统一定义全部引脚与唤醒源
- [src/gpio_inputs.cpp](src/gpio_inputs.cpp)：左板直连按键扫描与 5ms 去抖
- [src/encoder.cpp](src/encoder.cpp)：左右编码器的正交查表解码
- [src/shift165.cpp](src/shift165.cpp)：两片级联 `74HC165` 的 SPI 读取与位映射
- [src/battery.cpp](src/battery.cpp)：电池 ADC 采样与百分比估算
- [src/power_mgmt.cpp](src/power_mgmt.cpp)：超时休眠与 System OFF 唤醒
- [src/app_gamepad.cpp](src/app_gamepad.cpp)：BLE Gamepad 主程序
- [src/app_hwtest.cpp](src/app_hwtest.cpp)：硬件联调测试程序

这个拆分方式的价值在于：硬件问题、协议问题、输入问题、电源问题可以**分模块定位**，而不是全部堆进一个 `main.cpp`。

### 2. 主循环是如何组织的

BLE Gamepad 主程序入口在 [src/app_gamepad.cpp](src/app_gamepad.cpp)。其运行逻辑可以概括为四层：

#### A. 初始化阶段
`setup()` 中依次完成：

- `batteryInit()`
- `directInputsInit()`
- `encoderLeftInit()`
- `shift165Init()` 与 `encoderRightInitFromShift()`
- 初始按键状态同步
- `Bluefruit.begin()`、`BLEBas.begin()`、`BLEHidGamepad.begin()`、`BLEUart.begin()`
- 启动广播

这里最关键的一点是：**BLE 服务初始化在输入系统之后，广播在服务注册之后开始**，避免出现 HID 服务尚未准备好就开始被主机发现的时序问题。

#### B. 1ms 级输入扫描
主循环通过 `kScanIntervalMs = 1` 控制扫描节拍，每次循环中完成：

- 读取左板直连按键稳定态
- 更新左编码器状态
- 读取右板 `74HC165` 原始输入
- 更新右编码器状态
- 应用去抖与脉冲按钮逻辑

换句话说，这套系统的“感知层”是按 1ms 节拍运行的。

#### C. 按键组合与 HID 打包
所有输入最终被统一映射到一个 `uint32_t buttons` 中，再打包到 `hid_gamepad_report_t`：

- `bit0 ~ bit7`：左板状态型按键
- `bit8 ~ bit9`：左编码器 `CW / CCW`
- `bit10 ~ bit21`：右板状态型按键
- `bit22 ~ bit23`：右编码器 `CW / CCW`

当前代码中，`hat` 和各个轴值固定为零，仅把盘面作为一组纯按钮设备暴露给主机。

#### D. 上报节流与电池更新

- HID 报告最小发送间隔：`5ms`
- 电池服务刷新周期：`30s`
- 空闲超时：`120000ms`

这意味着系统并不是每扫一次就狂发蓝牙包，而是做了最基本的节流控制，避免无意义刷包。

### 3. 直连 GPIO 按键是怎么处理的

左板直连输入的逻辑在 [src/gpio_inputs.cpp](src/gpio_inputs.cpp)。

核心思路很直接：

- 每个按键维护 `raw / stable / changedAt`
- 一旦原始电平变化，记录变化时间
- 只有在 `5ms` 去抖窗口后，才更新稳定态
- 最终把所有稳定态组合成一个 bitmask 返回

这里还保留了一个有意的例外：**左拨片当前被配置为“常态按下、松开触发”**，因此它的读法与普通 `INPUT_PULLUP` 按键相反。

### 4. 74HC165 是怎么读取的

右板输入读取在 [src/shift165.cpp](src/shift165.cpp)。

当前代码的读取过程是：

1. 将 `PL` 拉低
2. 延时约 `2us`
3. 将 `PL` 拉高，锁存并行输入
4. 使用 `SPI_MODE0`、`MSBFIRST`、`250kHz` 读取两个字节
5. 组合成 `raw16`
6. 对 `raw16` 取反，得到 active-low 语义下的 `pressed16`

这部分代码有两个重要工程点：

- **位序不是写死在业务代码里的**：`shift165DecodeSignals()` 通过 `g_signalBitIndex[]` 将原始 bit 解析为 `up/down/left/right/press/encA/encB/paddle/btn1..btn6`
- **映射可在线校准**：BLE UART 提供了 `map` / `map set` / `map def` 命令，可在飞线或样机调整后快速重映射

也正因为有这层映射，硬件连接与逻辑语义之间被刻意解耦了。

### 5. 编码器为什么不用“普通按键判断”

编码器逻辑在 [src/encoder.cpp](src/encoder.cpp)。

当前实现不是靠“某相拉低就算一步”这种简化逻辑，而是采用**正交状态查表法**：

- 先把 `A/B` 两相信号组合成 2-bit 状态
- 用 `prevState << 2 | currentState` 形成 4-bit 索引
- 通过 `kTransitionTable[16]` 判断状态变化方向
- 用 `accumulator` 累加变化
- 只有累计达到 `+4 / -4` 时，才记作一步 `CW / CCW`

这种设计的好处是：

- 不依赖某个静态电平
- 对半步 / 全步类型编码器都有更好的兼容性
- 更适合处理带机械定位感的高频旋转输入

左编码器来自直连 GPIO，右编码器来自 `74HC165` 解码后的 `encA / encB`，但两者最终走的是同一套状态机逻辑。

### 6. 电池采样是怎么实现的

电池采样逻辑位于 [src/battery.cpp](src/battery.cpp)。

当前实现流程如下：

- ADC 12-bit
- 采样时间 `40`
- 过采样 `8`
- 每次再取 `8` 个样本做平均
- 按 `1M + 1M` 分压，乘以 `2` 还原电池电压
- 电量百分比用 `3.30V -> 0%`、`4.20V -> 100%` 的线性模型估算

需要特别说明的是：**这不是电量计（fuel gauge），只是基于电压的简化估算。**  
因此它足以用于低电提醒和系统状态显示，但并不适合被当作高精度剩余容量预测。

### 7. 低功耗与唤醒逻辑如何工作

这部分位于 [src/power_mgmt.cpp](src/power_mgmt.cpp)。

当前逻辑是：

- 任意输入活动后调用 `powerRecordActivity()`
- 如果连续 `120000ms` 无活动，则：
  - 断开 BLE 连接
  - 停止广播
  - 配置左板直连按键为 `SENSE_LOW`
  - 进入 `System OFF`

唤醒源仅来自左板直连输入，不包含编码器 A/B 相位，从而避免旋转抖动造成误唤醒。

### 8. 调试固件和 BLE UART 调试接口有什么用

本项目保留了两条调试路径：

#### `hwtest` 固件
对应 [src/app_hwtest.cpp](src/app_hwtest.cpp)，用于：

- 串口打印电池电压
- 测试蜂鸣器
- 观察左侧直连按键边沿
- 单次读取 `74HC165` 原始数据

#### `hub_debug` + BLE UART
对应 [src/app_gamepad.cpp](src/app_gamepad.cpp) 内的 UART 命令系统，可通过蓝牙发送：

- `bat`
- `keys`
- `shift`
- `shiftbits`
- `map`
- `encstat`
- `pulse`
- `beep`

这套调试接口的价值在于：即使 USB 串口条件不稳定，也依然可以在 BLE 连接下直接观察输入、映射和电池状态。

---

## 🧪 当前固件状态与已知限制 (Current Status)

当前仓库中的 `daily-use` 固件已经完成：

- 左板直连按键与左编码器输入
- 右板 6 个正面按钮与右拨片输入
- 右侧旋转编码器脉冲按钮输出
- BLE HID Gamepad 上报
- BLE Battery Service 上报
- BLE UART 调试接口
- 空闲休眠与左侧按键唤醒

当前已知限制：

- 右侧 `7-way` 的 `上 / 下 / 左 / 右 / 按压` 在 `daily-use` 固件中被刻意屏蔽
- 电池百分比是线性估算，不是精准电量计
- 当前仓库包含的是硬件制造输出和结构导出文件，不是完整 PCB 源工程

---

## 🧰 固件构建与部署 (Firmware Setup)

本项目基于 **Arduino Framework + PlatformIO** 构建，当前 [platformio.ini](platformio.ini) 提供三个环境：

- `hub`：日用固件
- `hub_debug`：带 BLE UART 调试输出的固件
- `hwtest`：硬件测试固件

### 1. 开发环境
1. 安装 **Visual Studio Code**
2. 安装 **PlatformIO IDE**
3. 使用 VS Code 打开本项目根目录

### 2. 当前构建配置说明

当前仓库直接使用：

- `platform = nordicnrf52`
- `board = nicenano`
- `framework = arduino`

并通过以下宏启用对应能力：

- `USE_TINYUSB`
- `CONFIG_NFCT_PINS_AS_GPIOS`
- `ENABLE_SHIFT_SLAVE=1`

### 3. 编译与烧录

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& "$pio" run -e hub
& "$pio" run -e hub -t upload --upload-port COM6
```

如果需要进入 DFU 模式，可双击开发板 `RST`。

---

## 🔧 装配与调试说明 (Assembly & Troubleshooting)

### 1. 74HC165 无响应时优先查什么

如果右侧输入完全无响应，优先检查：

- `P0.08` 是否确实接到了 `PL`
- `P0.17` 是否确实接到了 `DATA / Q7`
- `P0.06` 是否接到了时钟
- 右板是否共地

当前固件读取时序以 `PL 低 -> 高 -> SPI 读取` 为准，SPI 模式为 `MODE0`。

### 2. 右侧输入错位或飞线改动后如何校准

不要急着改业务代码，优先使用调试命令：

- `shift`
- `shiftbits`
- `map`
- `map set <sig> <bit>`
- `map def`

这套命令就是为“样机飞线后位序变化”准备的。

### 3. 为什么某些拨片是“松开触发”

当前固件中左右拨片都采用了“常态按下、松开触发”的策略，以适配当前样机的人机操作习惯和信号定义。因此如果在测试工具中看到拨片默认处于按下态，这是当前逻辑设计的一部分，而不是必然故障。

---

## 🚀 后续计划 (Roadmap)

- 修正 PCB 中已知的封装错误
- 完善无线充电方案
- 增加 LED 支持
- 增加 OLED 屏幕支持
- 在下一版硬件基础上恢复并完善 7-way 方向输入

---

## 🙏 致谢与说明 (Credits)

- 外壳设计思路、部分结构布局以及 PCB 轮廓设计受开源项目 **TiHub V2 by Tinybox** 启发：`https://oshwhub.com/tinybox/tihubv2`
- 感谢 `Adafruit TinyUSB`、`Bluefruit nRF52`、`PlatformIO` 等开源工具链
- 本项目当前更适合作为一个**持续迭代中的软硬件一体化工程样机**来看待，而不是已经定版量产的商业产品

这份仓库希望清楚说明两件事：

- 我不仅实现了一个 BLE 方向盘 Hub
- 我也把它拆成了可以维护、调试、迭代和继续扩展的系统

## 📜 许可说明 (License)

本仓库采用分离许可策略：

- 代码部分：MIT License，见 [LICENSE-CODE](LICENSE-CODE)
- 硬件制造文件、机械导出文件与文档：`CC BY-NC-SA 4.0`，见 [LICENSE-HARDWARE](LICENSE-HARDWARE)

这样处理的目的很直接：

- 固件代码保持开放，便于学习、移植和继续开发
- 硬件与文档部分保留署名、非商业和相同方式共享约束
