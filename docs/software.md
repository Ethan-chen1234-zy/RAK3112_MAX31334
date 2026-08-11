# 软件说明

固件：`RAK3112_test.ino` + `max31334_regs.h`  
菜单与层级状态见 [overview.md](./overview.md)。

## 为何这样设计

| 点 | 原因 |
|----|------|
| 用 Wire1 不用 Wire | 板级 Wire=9/40；本板 RTC 在 17/18 |
| 进睡前必须开唤醒源 | 规格书：无 `DWE/TWE/A1WE/A2WE` 则 `SLP=1` 不进 SLEEP |
| 默认不自动 SLP | 避免关电死循环导致无法烧录 |
| L4 倒计时自动睡 | 拔 USB 后无法再发串口 |

## 运行流程

```
冷启动 → Wire1 → BOOT计数++ → [可选 L1]
       → 读 cycle_arm
       → arm≠0xA5：菜单空闲（s/c/d/t/m/4/a/1）
       → arm=0xA5：安全窗 → 再 L2（或 a/BOOT 取消）
```

## 默认时序（`max31334_regs.h`）

| 宏 | 默认 | 含义 |
|----|------|------|
| `RUN_L1` | 1 | 上电跑 L1（约 5s 走时） |
| `L2_COUNTDOWN_SEC` | 15 | L2/L3b 休眠秒 |
| `L3_ALARM_DELAY_SEC` | 20 | L3c 闹钟延迟 |
| `L4_ARM_DELAY_SEC` | 20 | 发 `4` 后多久自动睡 |
| `L4_SLEEP_SEC` | 120 | L4 睡多久 |
| `SAFE_WINDOW_SEC` | 10 | 循环模式可中止窗 |
| `BOOT_PIN` | 0 | BOOT 键 |

## 源码结构

```
RAK3112_test.ino     测试逻辑 / 菜单 / L1~L4
max31334_regs.h      宏、寄存器地址、位掩码、RtcTime
```

用户 RAM（`TSE=0`）：`0x30` boot 计数；`0x34` cycle_arm；`0x35` last_test。
