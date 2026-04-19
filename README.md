# BLE Steering Wheel Hub

这是一个面向 OpenFFB 直驱基座的无线方向盘 Hub 项目，核心基于 `nRF52840 SuperMini` / `Nice!Nano V2` 兼容开发板实现。

项目重点在于方向盘侧电子与固件集成，包括 BLE HID 游戏手柄通信、双板输入架构、74HC165 按键扩展、电池采样与低功耗管理。仓库同时收录了当前版本的 PCB 制造文件与机械外壳导出文件，便于完整展示从原型验证到可日常使用样机的工程过程。

## 项目概述

- `MCU`：nRF52840 SuperMini，使用 Nice!Nano 兼容的 PlatformIO 支持包
- `无线协议`：BLE HID Gamepad
- `供电`：单节 `3.7V` 标称、`4.2V` 满充的锂电池或锂聚合物电池
- `系统架构`：双板式方向盘 Hub
- `左板`：焊接 MCU，负责本地直连按键读取与 BLE 主控
- `右板`：不焊 MCU，通过两片级联 `74HC165` 将右侧输入经 SPI 回传到左板

## 当前状态

当前仓库对应的是一个可构建、可烧录、可日常测试使用的原型版本：

- PlatformIO 下可直接编译并上传 BLE Gamepad 固件
- 电池电压可通过 ADC 采样，并通过 BLE Battery Service 上报
- 左侧直连按钮、左侧编码器、右侧前面板按钮以及双拨片已完成集成
- 右侧 7-way 的旋转编码器功能已作为脉冲按钮接入
- 空闲超时休眠与 System OFF 唤醒逻辑已实现

当前 `daily-use` 固件中，右侧 `7-way` 的 `上/下/左/右/按压` 输入被显式屏蔽，仅保留其旋转编码器功能。这是基于当前硬件验证状态做出的工程性取舍，而不是文档层面的省略。

## 仓库结构

```text
.
+-- hardware/
|   +-- README.md
|   `-- release-2026-04-20/
+-- mechanical/
|   +-- README.md
|   `-- release-2026-04-20/
+-- src/
+-- include/
+-- lib/
+-- test/
+-- platformio.ini
`-- README.md
```

## 固件特性

- 左侧直连按键与拨片的 GPIO 扫描
- 右侧双 `74HC165` 级联输入的 SPI 读取与解析
- 左右两个旋转编码器的脉冲按钮抽象
- 基于 BLE HID 的 24 个逻辑按键打包
- 基于 BLE UART 的联调与诊断接口
- `P0.31` 经 `1M + 1M` 分压后的电池电压采样
- 空闲超时后关闭蓝牙并进入 System OFF
- 左侧直连输入作为多唤醒源

## 构建环境

`platformio.ini` 当前提供三个环境：

- `hub`：日常使用固件
- `hub_debug`：带更多调试输出的日常固件
- `hwtest`：硬件联调用测试固件

常用命令：

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& "$pio" run -e hub
& "$pio" run -e hub -t upload --upload-port COM6
```

## 硬件文件

当前硬件发布包包含：

- 原理图 PDF
- BOM 表
- Gerber 与钻孔文件

这些内容位于 [hardware/README.md](hardware/README.md) 所描述的版本化目录中，便于保留可追溯的制板输出。

## 机械文件

当前机械发布包包含最新的方向盘外壳 `3mf` 导出文件，用于结构验证、打印与装配适配。

目录说明见 [mechanical/README.md](mechanical/README.md)。

## 技术说明

- `P0.09` 与 `P0.10` 作为 NFC 默认复用脚，已通过 `CONFIG_NFCT_PINS_AS_GPIOS` 切换为 GPIO
- 固件中已处理 TinyUSB 与 Bluefruit 在 nRF52 平台上的初始化顺序
- `74HC165` 读取前先通过 `PL` 进行锁存，再执行 SPI 传输
- 当前电池百分比仍采用基于电压的简化估算模型，应视为近似值而非精准电量计

## 后续计划

后续工作会集中在下一版硬件与功能完善：

- 修正 PCB 中已知的封装与封装映射错误
- 完善并验证无线充电方案
- 增加 LED 支持
- 增加 OLED 屏幕支持
- 在下一版硬件基础上继续完善 7-way 方向输入

## 项目定位

这个仓库按工程项目而不是宣传项目来整理。目标不是把原型描述成成品，而是清楚展示一个自定义无线方向盘 Hub 从硬件打样、固件联调到可运行样机的完整实现过程：嵌入式固件、输入系统、低功耗、电池管理、制造输出与机械迭代。
