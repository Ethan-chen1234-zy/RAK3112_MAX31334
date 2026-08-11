# 板卡与测试总览

板卡：`MAX31334_Test VA`（RAK3112 / ESP32-S3 + MAX31334 电源门控）  
原理图：`MAX31334_VA_260713.pdf`  
规格书：`max31334.pdf`

## 在做什么

休眠时不是 ESP Deep-sleep，而是 MAX31334 **PSW 切断 MCU（VDD/3V3）**，常开域只留 RTC（规格书约 70 nA typ）。

```
USB 5V → AMS1117 → VCC（常开：RTC）
                      └→ Q1 → VDD/3V3（可关：RAK3112）
```

I2C：Wire1 = GPIO17/18，地址 `0x68`。

## L0～L4 状态

| 层级 | 目的 | 操作 | 状态 |
|------|------|------|------|
| L0 | 烧录/串口 | USB | ✅ |
| L1 | I2C + 走时 | 上电 / `1` | ✅ |
| L2 | 电源门控 | `s` / `c` / `a` | ✅ |
| L3a | 仅 DIN | `d` + K1 | ✅ |
| L3b | 仅 Timer | `t` | ✅ |
| L3c | 仅 Alarm1 | `m` | ✅ |
| L4 | 真测流 | `4` 后倒计时自动睡 | 🔄 门控 OK；须隔离 LDO 再读 nA |

详细寄存器步骤见 [test-levels.md](./test-levels.md)。L4 接线见 [l4-measure.md](./l4-measure.md)。

## 串口菜单

| 键 | 功能 |
|----|------|
| `s` | L2 单次（DIN+Timer） |
| `c` | L2 循环（`a`/BOOT 退出） |
| `d` | L3a 仅 DIN |
| `t` | L3b 仅 Countdown |
| `m` | L3c 仅 Alarm1 |
| `4` | L4 测流（发后约 20s 自动睡，可拔 USB） |
| `a` | 取消循环，保持上电 |
| `1` | 再跑 L1 |
| `h` | 帮助 |

进睡写 RAM `0x35` 测试代号；醒来打印「上次进睡测试」。

## 进睡一句话

写 `SLEEP_CONFIG(0x07)`：`SLP=1` + 至少一个 `DWE|TWE|A1WE` → ACTIVE→WAIT→**SLEEP**（PSW OFF）。
