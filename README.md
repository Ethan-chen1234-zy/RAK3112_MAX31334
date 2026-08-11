# RAK3112 + MAX31334 低功耗验证固件

基于 **MAX31334** 片外 RTC 的电源门控（power gating）验证工程：休眠时切断 RAK3112（ESP32-S3）供电，常开域仅保留 RTC，用于对比 ESP 片内 Deep-sleep。

| 项目 | 说明 |
|------|------|
| 硬件 | `MAX31334_Test VA` + RAK3112 |
| 固件 | Arduino（RAKwireless RAK3112） |
| I2C | Wire1 · GPIO17(SDA) / GPIO18(SCL) · 地址 `0x68` |
| 状态 | L0～L4 功能验证通过 |

## 主要结果

| 状态 | 电流（本板实测） | 备注 |
|------|------------------|------|
| ACTIVE（仅 P1） | ~41 mA | MCU 工作 |
| SLEEP（PSW OFF，拆除 AMS1117） | **0.11～0.3 µA** | 近 RTC 量级 |
| MAX31334 规格 typ | ~70 nA | 芯片守时电流 |
| ESP32-S3 Deep-sleep（规格） | ~µA 级 | 对照 |

> 若从 P1 供电且 AMS1117 仍接在 VCC 上，SLEEP 电流会虚高到 mA（LDO 输出反灌）。测极限休眠须隔离或拆除 LDO。详见 [docs/power-measurement.md](docs/power-measurement.md)。

## 功能特性

- L1：I2C 探测、时历读写、晶振走时
- L2：PSW 电源门控（单次 / 循环）+ 防死循环菜单
- L3：唤醒源分项（DIN / Countdown / Alarm1）
- L4：测流专用进睡（发令后倒计时自动休眠，便于拔 USB）

## 仓库结构

```
RAK3112_test/
├── README.md                 # 本文件
├── RAK3112_test.ino          # 应用固件
├── max31334_regs.h           # 寄存器与编译配置
├── .gitignore
└── docs/
    ├── README.md             # 文档索引
    ├── hardware.md           # 硬件与电源域
    ├── firmware.md           # 软件架构与配置
    ├── test-plan.md          # 测试计划与验收
    ├── power-measurement.md  # 功耗测量规程
    ├── registers.md          # MAX31334 寄存器（规格书）
    └── CHANGELOG.md          # 变更记录
```

## 环境要求

- Arduino IDE 2.x（或兼容环境）
- 开发板支持包：ESP32 + **RAKwireless RAK3112**
- USB 串口工具，波特率 **115200**

## 编译与烧录

1. 打开 `RAK3112_test.ino`
2. 开发板选择 **RAKwireless RAK3112**
3. 选择正确 COM 口，上传
4. 打开串口监视器（115200）；上电后自动执行 L1，随后进入菜单

时序宏见 `max31334_regs.h`（如 `L2_COUNTDOWN_SEC`、`L4_ARM_DELAY_SEC`）。

## 串口命令

| 命令 | 功能 |
|------|------|
| `s` | L2 单次休眠（DIN + Timer） |
| `c` | L2 循环休眠（下次用 `a` 或 BOOT 退出） |
| `a` | 取消循环武装，保持上电 |
| `d` | L3a 仅 DIN 唤醒 |
| `t` | L3b 仅 Countdown 唤醒 |
| `m` | L3c 仅 Alarm1 唤醒 |
| `4` | L4 测流：约 20 s 后自动休眠 |
| `1` | 重新执行 L1 |
| `h` | 帮助 |

卡住无法烧录时：按 **DIN** 上电 → 按住 **BOOT** → 点 **RESET** → 擦除/重烧。

## 文档

完整文档见 [docs/README.md](docs/README.md)。

| 文档 | 内容 |
|------|------|
| [hardware.md](docs/hardware.md) | 电源域、引脚、原理图要点 |
| [firmware.md](docs/firmware.md) | 软件流程、设计约束、配置宏 |
| [test-plan.md](docs/test-plan.md) | L0～L4 验收与寄存器步骤 |
| [power-measurement.md](docs/power-measurement.md) | 功耗测量方法与实测数据 |
| [registers.md](docs/registers.md) | MAX31334 寄存器与 PSW 状态机 |
| [CHANGELOG.md](docs/CHANGELOG.md) | 版本变更 |

## 已知限制

- USB 路径经 AMS1117；**极限休眠测流必须隔离 LDO**，否则反灌淹没 nA 结果。
- L3a（仅 DIN）无定时后备，忘记按键将保持掉电直至 DIN 有效边沿。
- 循环模式（`c`）依赖 RTC RAM 武装位；安全窗内可用 `a` / BOOT 退出。

## 许可

内部测试工程，按项目约定使用。
