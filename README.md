# RAK3112_MAX31334 — 休眠电源门控验证

基于 **MAX31334** 片外 RTC 的电源门控（power gating）验证工程：休眠时切断 RAK3112（ESP32-S3）供电，常开域仅保留 RTC，用于对比 ESP 片内 Deep-sleep。

| 项目 | 说明 |
|------|------|
| 工程名 | `RAK3112_MAX31334` |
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

- L0：串口 / 引脚 / I2C ACK 冒烟
- L1：I2C 探测、时历读写、晶振走时
- L2：PSW 电源门控（单次 / 循环）+ 防死循环菜单
- L3：唤醒源分项（DIN / Countdown / Alarm1）
- L4：测流专用进睡（发令后倒计时自动休眠，便于拔 USB）

## 给同事看什么

| 角色 / 目的 | 优先打开 |
|-------------|---------|
| 上手测试 | [docs/test_guide.md](docs/test_guide.md) |
| 写硬件报告（设计 / 电源域） | [docs/hardware.md](docs/hardware.md) + [hardware/](hardware/) 原理图与手册 |
| 运行原理（PSW / 唤醒） | [docs/registers.md](docs/registers.md) |
| 电流结论与测流方法 | [docs/power-measurement.md](docs/power-measurement.md) |
| 烧录与串口命令 | 本 README「编译与烧录」「串口命令」 |
| 文档总索引 | [docs/README.md](docs/README.md) |

固件实现细节一般不必先看；需要对照代码时从 `board_config.h`、`max31334.*`、`test_levels.*` 入手。

## 仓库结构

```
RAK3112_MAX31334/
├── README.md
├── RAK3112_MAX31334.ino      # setup / loop
├── board_config.h            # 引脚 / 时序宏
├── max31334_regs.h           # 寄存器 / 位掩码
├── max31334.h / .cpp         # RTC 驱动（声明 / 实现）
├── test_levels.h / .cpp      # L1~L4
├── app_menu.h / .cpp         # 串口菜单
├── hardware/                 # 原理图、数据手册 PDF
├── docs/
│   ├── test_guide.md         # 同事用测试流程
│   └── ...
└── .gitignore
```

时序与引脚改 `board_config.h`；寄存器定义见 `max31334_regs.h`。

## 环境要求

- Arduino IDE 2.x（或兼容环境）
- 开发板支持包：ESP32 + **RAKwireless RAK3112**
- USB 串口工具，波特率 **115200**

## 编译与烧录

1. 打开 `RAK3112_MAX31334.ino`
2. 开发板选择 **RAKwireless RAK3112**
3. 选择正确 COM 口，上传
4. 打开串口监视器（115200）；上电后自动执行 **L0 → L1**，随后进入菜单

时序宏见 `board_config.h`（如 `L2_COUNTDOWN_SEC`、`L4_ARM_DELAY_SEC`）。

## 串口命令

串口提示为 **英文 ASCII**（避免 SSCOM 默认 GBK 把 UTF-8 中文显示成乱码）。中文步骤见 [docs/test_guide.md](docs/test_guide.md)。

| 命令 | 功能 | 休眠后 K1 |
|------|------|-----------|
| `0` | L0 冒烟（串口 / 引脚 / I2C ACK） | 无关（不进睡） |
| `1` | L1 I2C + RTC 走时 | 无关（不进睡） |
| `s` | L2 单次休眠（DIN + Timer） | 可选（或等 ~15 s） |
| `c` | L2 循环休眠（下次用 `a` 或 BOOT 退出） | 可选（同 `s`） |
| `a` | 取消循环武装，保持上电 | 无关 |
| `d` | L3a 仅 DIN 唤醒 | **必须按**（无定时后备） |
| `t` | L3b 仅 Countdown 唤醒 | **不要按**（按了也无效；等 ~15 s） |
| `m` | L3c 仅 Alarm1 唤醒 | **不要按**（按了也无效；等 ~20 s） |
| `4` | L4 测流：约 20 s 后自动休眠 | 可选（或等 ~120 s） |
| `h` | 帮助 | 无关 |

K1 细则见 [docs/test_guide.md](docs/test_guide.md)「K1 使用规则」。

卡住无法烧录时：按 **DIN** 上电 → 按住 **BOOT** → 点 **RESET** → 擦除/重烧。

## 文档

- **测试**： [docs/test_guide.md](docs/test_guide.md)
- **硬件 PDF**： [hardware/](hardware/)
- **文档索引**： [docs/README.md](docs/README.md)

## 已知限制

- USB 路径经 AMS1117；**极限休眠测流必须隔离 LDO**，否则反灌淹没 nA 结果。
- L3a（仅 DIN）无定时后备，忘记按键将保持掉电直至 DIN 有效边沿。
- 循环模式（`c`）依赖 RTC RAM 武装位；安全窗内可用 `a` / BOOT 退出。

## 许可

内部测试工程，按项目约定使用。
