# RAK3112 + MAX31334 低功耗验证

用片外 RTC（MAX31334）做 **电源门控**：休眠时切断 RAK3112 供电，对比 ESP Deep-sleep。

## 快速开始

1. Arduino IDE：开发板选 **RAKwireless RAK3112**，打开本目录 `RAK3112_test.ino`
2. USB 烧录，串口 **115200**
3. 上电跑 L1 后进入菜单；常用键：

| 键 | 作用 |
|----|------|
| `s` / `c` / `a` | L2 单次 / 循环 / 取消 |
| `d` / `t` / `m` | L3 仅按键 / 仅定时 / 仅闹钟 |
| `4` | L4 测流（约 20s 后自动睡，可拔 USB 看表） |
| `1` / `h` | 再测 L1 / 帮助 |

I2C：**Wire1 = GPIO17/18**，器件地址 **`0x68`**。

## 目录

```
RAK3112_test/
├── RAK3112_test.ino      # 固件
├── max31334_regs.h       # 宏与寄存器定义
├── README.md
├── .gitignore
└── docs/
    ├── overview.md       # 板卡说明、菜单、测试状态
    ├── software.md       # 软件流程与宏
    ├── test-levels.md    # L0～L4 寄存器→状态（主留档）
    ├── registers.md      # 规格书寄存器详解
    ├── l4-measure.md     # L4 测流步骤与 AMS1117 注意
    └── changelog.md      # 变更摘要
```

## 文档怎么读

| 需求 | 文档 |
|------|------|
| 菜单与通过状态 | [docs/overview.md](docs/overview.md) |
| 软件流程 / 改时序 | [docs/software.md](docs/software.md) |
| 某层写哪些寄存器 | [docs/test-levels.md](docs/test-levels.md) |
| 规格书位域 | [docs/registers.md](docs/registers.md) |
| 测电流偏高 | [docs/l4-measure.md](docs/l4-measure.md) |

原分散的 `TEST_PLAN` / `SOFTWARE` / `VERSION_ARCHIVE` 等已合并进上述文件，避免重复。

## L4 测流提示

发 `4` → 倒计时内拔 USB，**拆掉 AMS1117**，仅功耗仪供 **P1**。  
**实测 SLEEP：0.11～0.3 µA**（详见 [docs/l4-measure.md](docs/l4-measure.md)）。带 LDO 反灌时会虚高到 mA，属测法问题。

## 许可证

测试工程，按需使用。
