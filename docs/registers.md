# MAX31334 Registers and PSW Control Logic

Source: Analog Devices MAX31334 datasheet ([hardware/max31334.pdf](../hardware/max31334.pdf)).  
Page numbers refer to the datasheet footer `Analog Devices | N`.

This document is **datasheet-backed** register and state-machine reference for firmware on this board. For test procedures see [test-plan.md](./test-plan.md).

---

## 1. 寄存器在哪里

规格书集中位置：

| 内容 | PDF 位置 |
|------|----------|
| **Register Map（地址总表）** | **p.20–22**（标题 `Register Map` / `RC34_REGS`） |
| **Register Details（逐位说明）** | **p.22 起**（标题 `Register Details`，从 `STATUS (0x0)` 开始） |

I2C 从设备地址（规格书原文，p.10）：

> The address is **1101000** (or **0xD0**, left justified with LSB set to 0).

即：7-bit 地址 **`0x68`**；8-bit 写地址 `0xD0`、读地址 `0xD1`。  
本板已实测扫到 `0x68`（与上式一致）。

I2C 工作条件（p.10）：

> The I2C interface is guaranteed to operate when VCC is between **1.62V and 5.5V**.

时间/日历数据格式（p.10）：

> The contents of the time and calendar registers are in the **binary-coded decimal (BCD)** format.

---

## 2. 寄存器地图（按功能分组）

以下地址与位名均来自 **Register Map p.20–22**；位含义来自 **Register Details** 对应页。

### 2.1 状态 / 中断 / 复位 / 基础配置

| 地址 | 名称 | 位域（MSB→LSB） | 佐证 |
|------|------|-----------------|------|
| `0x00` | STATUS | PSDECT, OSF, PFAIL, VBATLOW, DIF, TIF, A2F, A1F | Map p.20；Details p.22 |
| `0x01` | INT_EN | –, DOSF, PFAILE, VBATLOWIE, DIE, TIE, A2IE, A1IE | Map p.20；Details p.23 |
| `0x02` | RTC_RESET | SWRST | Map p.20；Details p.23 |
| `0x03` | RTC_CONFIG1 | A1AC[1:0], **DIP**, I2C_TIMEOUT, **EN_OSC** | Map p.20；Details p.23–24 |
| `0x04` | RTC_CONFIG2 | **SLST**, **DSE**, ENCLKO, CLKO_HZ[1:0] | Map p.20；Details p.24 |
| `0x05` | TIMESTAMP_CONFIG | TSVLOW, TSPWM, TSDIN, TSOW, TSR, TSE | Map p.20；Details p.24–25 |
| `0x06` | TIMER_CONFIG | **TE**, TPAUSE, TRPT, **TFS[1:0]** | Map p.20；Details p.25–26 |
| `0x07` | SLEEP_CONFIG | **SLP**, **WSTO[2:0]**, **DWE**, **TWE**, **A2WE**, **A1WE** | Map p.20；Details p.26 |

### 2.2 时钟 / 日历（BCD）

| 地址 | 名称 | 说明 | 佐证 |
|------|------|------|------|
| `0x08` | SECONDS_1_128 | 亚秒 | Map p.20；Details p.26–27 |
| `0x09` | SECONDS | 秒 | Map p.20；Details p.27 |
| `0x0A` | MINUTES | 分 | Map p.20；Details p.27 |
| `0x0B` | HOURS | 时（含 12/24） | Map p.20；Details p.27–28 |
| `0x0C` | DAY | 星期 | Map p.20；Details p.28 |
| `0x0D` | DATE | 日 | Map p.20；Details p.28 |
| `0x0E` | MONTH | 月 + CENTURY | Map p.20；Details p.28 |
| `0x0F` | YEAR | 年 | Map p.20；Details p.28–29 |

Clock/Calendar 行为（p.10）：读写上述寄存器设置/读取时间；写任意 clock/calendar 寄存器后约 **3ms** 窗口更新。

### 2.3 闹钟

| 地址 | 名称 | 佐证 |
|------|------|------|
| `0x10`–`0x15` | Alarm1（SEC…YEAR） | Map p.20–21；Alarms 叙述 p.17；Table 3 p.17 |
| `0x16`–`0x18` | Alarm2（MIN…DAY/DATE） | Map p.21；Table 4 p.18 |

### 2.4 Countdown Timer

| 地址 | 名称 | 读写 | 佐证 |
|------|------|------|------|
| `0x19` | TIMER_COUNT2 | 只读，当前计数高字节 | Map p.21；Details p.32 |
| `0x1A` | TIMER_COUNT1 | 只读，当前计数低字节 | Map p.21；Details p.32 |
| `0x1B` | TIMER_INIT2 | 可写，初值高字节 | Map p.21；Details p.32 |
| `0x1C` | TIMER_INIT1 | 可写，初值低字节 | Map p.21；Details p.32–33 |

配置在 `TIMER_CONFIG (0x06)`：TE / TPAUSE / TRPT / TFS（Countdown Timer 节 p.18；Details p.25–26）。

**TFS 频率选择（Details p.26，原文 decode）：**

| TFS[1:0] | 频率 |
|----------|------|
| `0b00` | 1024 Hz |
| `0b01` | 256 Hz |
| `0b10` | 64 Hz |
| `0b11` | 16 Hz |

产品亮点给出可编程范围（封面 Product Highlights）：

> Countdown Timer **(100ms to 1hr)** and Alarms **(1s Resolution)**

定时时长由 `TIMER_INIT` 与 `TFS` 共同决定（初值装载与倒计时行为见 Countdown Timer p.18 + TIMER_INIT Details p.32–33）。

### 2.5 电源管理 / 涓流 / 晶振补偿 / 时间戳 RAM

| 地址 | 名称 | 佐证 |
|------|------|------|
| `0x1D` | PWR_MGMT | Map p.21；Details p.33；Power Management p.12–13；Table 1 p.13 |
| `0x1E` | TRICKLE_REG | Map p.21；Details p.33；Trickle Charger p.14 |
| `0x20` / `0x21` | OFFSET_HIGH / OFFSET_LOW | Map p.21；Details p.34；Oscillator 校准步骤 p.12 |
| `0x30`–`0x4F` | TS0–TS3（时间戳 / 可作 RAM） | Map p.21–22；Timestamps p.19 |

---

## 3. PSW 引脚电气行为（规格书）

Pin Descriptions（p.8）：

> **PSW** — Power switch output. **VCC is output through a 57mΩ switch when turned on.** This pin is **pulled down to 0V when the switch is turned off.**

即：芯片内部是高边开关；ON 时 PSW≈VCC，OFF 时 PSW 被拉到 GND。

---

## 4. PSW 状态机控制逻辑（规格书 Figure 4 + 正文）

出处：**Power Switch (PSW) State Machine**，p.14–16；**Figure 4** p.15。

### 4.1 三个状态

| 状态 | PSW | SLST | 规格书原文要点 |
|------|-----|------|----------------|
| **ACTIVE** | ON | 0 | 默认态；VCC 上 POR 进入 ACTIVE；**开关相关配置必须在此状态完成**（p.16） |
| **WAIT** | ON | 0 | 中间态，给 MCU 掉电前做事；时长由 **WSTO** 决定，最长约 **55ms**；`WSTO=0` 则跳过 WAIT 直接进 SLEEP（p.16） |
| **SLEEP** | OFF | 1 | PSW 拉到 GND，切断下游供电；正常不从 SLEEP 进 WAIT（p.16） |

`SLST` 位在 `RTC_CONFIG2 (0x04)` bit7，只读（Details p.24）：

- `SLST=0`：不在 SLEEP  
- `SLST=1`：在 SLEEP  

### 4.2 进入 WAIT/SLEEP 的条件

正文（p.16）写明，离开 ACTIVE 进入下一态的两种方式：

1. **I2C 写 `SLP = 1`**（`SLEEP_CONFIG` bit7）  
2. **DIN 有效跳变 且 `DSE == 1`**

并且：

> Transition to the next state **does not occur if the oscillator is disabled or OSF = 1**.

`SLEEP_CONFIG.SLP` Details（p.26）进一步约束：

> Write SLP = 1 to initiate entry into SLEEP (through WAIT). This transition … **only happens when at least one wakeup source (DWE, TWE, A1WE, A2WE) is enabled.**

Figure 4 边上的逻辑符号（p.15）：

- `WE = A1WE | A2WE | TWE | DWE`  
- `WTG = A1F | A2F | TIF | DIF`  
- 进入下一态相关条件含：`(SLP | (DIN & DSE)) & WE & (WSTO != 0)` 等（见 Figure 4）

### 4.3 从 SLEEP（或 WAIT）回到 ACTIVE

规格书列出四条对等唤醒源（p.16，SLEEP 与 WAIT 退出列表相同）：

1. Countdown 到 0 **且 `TWE==1`**  
2. DIN 有效跳变 **且 `DWE==1`**  
3. Alarm1 匹配 **且 `A1WE==1`**  
4. Alarm2 匹配 **且 `A2WE==1`**  

多源使能时：**最先发生的事件**触发回到 ACTIVE（p.16）。

特殊条件（p.17 Special Conditions）：

1. 振荡器关闭（`EN_OSC=0`）或停振（`OSF=1`）  
2. I2C 写 **`SLP=0`**  

注意（p.17）：

> When **DSE = 1**, writing SLP = 0 through I2C **does not** bring the SM back to ACTIVE. … write **DSE = 0** to bring the SM back to ACTIVE.

### 4.4 唤醒源配置（必须在 ACTIVE 完成）

出处 p.16「Four possible wakeup sources」：

| 唤醒源 | 使能位 | 还需配置 |
|--------|--------|----------|
| Countdown | `TWE=1` | `Timer_Init (1Bh,1Ch)` + `Timer_Config (06h)`，再 **`TE=1`** 开始计数 |
| Alarm1 | `A1WE=1` | Alarm1 寄存器 `10h–15h` |
| Alarm2 | `A2WE=1` | Alarm2 寄存器 `16h–18h` |
| DIN | `DWE=1` | 极性 **`DIP`**（`RTC_CONFIG1` bit3） |

DIN 还可作为 **进睡触发**：`DSE=1`（p.16；`RTC_CONFIG2` Details p.24）。

**DIP**（Details p.24）：

- `0`：DIN **下降沿**触发  
- `1`：DIN **上升沿**触发  

（本板原理图备注“DIN 设置为上升沿触发”与 `DIP=1` 一致；备注属原理图，配置位定义属规格书。）

### 4.5 WSTO（WAIT 时长）

`SLEEP_CONFIG.WSTO[2:0]` Details（p.26）：

| WSTO | 时长 |
|------|------|
| 0 | 0 ms（跳过 WAIT） |
| 1 | 7.8 ms |
| 2 | 15.6 ms |
| 3 | 23.4 ms |
| 4 | 31.2 ms |
| 5 | 39.0 ms |
| 6 | 46.8 ms |
| 7 | 54.6 ms |

规格书要求（p.26）：若需要有限 WAIT，**必须在写 `SLP=1` 之前**设好 WSTO。

### 4.6 Countdown 启停顺序（Table 5，p.18）

| 步骤 | TE | TPAUSE | 动作 |
|------|----|--------|------|
| Step 1 | 0 | 0 | 定时器复位；可写 `Timer_Init` |
| Step 2 | 1 | 0 | 从 `Timer_Init` 开始倒计时 |
| Step 3a | 1 | 1 | 暂停（可选） |
| Step 3b | 1 | 0 | 从暂停值继续 |
| — | 0 | 1 | **Not allowed** |

---

## 5. 推荐控制序列（仅由规格书步骤拼装）

下列顺序只组合规格书已写明的要求，不引入未文档化步骤。

### 5.1 Countdown 唤醒后关断 MCU 供电

依据：ACTIVE 内配置（p.16）+ Table 5（p.18）+ `SLP`/`TWE`（p.26）。

1. 确认处于 ACTIVE（上电后默认；或读 `SLST==0`）。  
2. `EN_OSC=1`，且避免 `OSF=1`（否则不能进睡，p.16）。  
3. `TE=0, TPAUSE=0`，写 `TIMER_INIT2/1`。  
4. 写 `TIMER_CONFIG`：选 `TFS`，`TE=1` 启动倒计时。  
5. `SLEEP_CONFIG`：置 `TWE=1`（及可选 `DWE` 等），设 `WSTO`，最后写 **`SLP=1`**。  
6. 状态机 → WAIT（若 WSTO≠0）→ SLEEP：`PSW` OFF。  

### 5.2 按键 DIN 唤醒

依据：`DWE` + `DIP`（p.16、p.24、p.26）。

1. `RTC_CONFIG1.DIP` 设上升沿或下降沿。  
2. `SLEEP_CONFIG.DWE=1`，并可同时使能其他唤醒源。  
3. 写 `SLP=1` 进入 SLEEP。  
4. DIN 按 `DIP` 极性跳变 → 回到 ACTIVE，`PSW` ON。  

### 5.3 Alarm 唤醒

依据：p.16 + Alarms p.17 + Table 3/4。

1. 写 Alarm1/`A1WE` 或 Alarm2/`A2WE`。  
2. 写 `SLP=1`（且至少一唤醒源使能）。  
3. 匹配发生 → ACTIVE。  

---

## 6. 与本验证板的接口关系（规格书 vs 原理图）

| 项目 | 规格书说法 | 本板原理图（[MAX31334_VA_260713.pdf](../hardware/MAX31334_VA_260713.pdf)） |
|------|------------|----------------------------------------|
| PSW | 内部高边开关，ON 输出 VCC，OFF 拉到 0V（p.8） | `PSW` 作为 `PSW-CONTROL` 驱动 Q2→Q1，再切换 `VCC→VDD` |
| DIN | Schmitt 输入；可唤醒/可进睡（p.8、p.16） | K1 → DIN，备注上升沿唤醒 |
| I2C | SDA/SCL，地址 1101000（p.8、p.10） | GPIO17/18 = Wire1，上拉到 3V3 |
| VBAT | 备份供电 / 涓流（p.12–14） | CON3 / 超级电容 |

规格书描述的是 **芯片 PSW 引脚行为与寄存器状态机**；板级用外部 MOSFET 放大/隔离供电，属于原理图实现，不改变上述寄存器控制逻辑。

---

## 7. 本板测试固件应操作的最小寄存器集

完成「配定时 → 关电 → 再上电」至少需要：

| 寄存器 | 用途 |
|--------|------|
| `0x00` STATUS | 读 OSF / TIF / DIF 等 |
| `0x03` RTC_CONFIG1 | `EN_OSC`, `DIP` |
| `0x04` RTC_CONFIG2 | 读 `SLST`；可选 `DSE` |
| `0x06` TIMER_CONFIG | `TFS`, `TE`, … |
| `0x07` SLEEP_CONFIG | `TWE`/`DWE`/`WSTO`/`SLP` |
| `0x09`–`0x0F` | （L1b）读时间验证晶振 |
| `0x1B`/`0x1C` | `TIMER_INIT` |

闹钟路径再加 `0x10`–`0x18` 与 `A1WE`/`A2WE`。

---

## 8. 出处索引（快速跳转）

| 主题 | PDF |
|------|-----|
| I2C 地址、时钟寄存器概述 | p.10 |
| Power Management / Table 1 | p.12–13 |
| PSW State Machine / Figure 4 | p.14–16 |
| Interrupt Table 2 | p.17 |
| Alarms Table 3/4 | p.17–18 |
| Countdown Timer / Table 5 | p.18 |
| **Register Map** | **p.20–22** |
| **Register Details** | **p.22 起** |
| SLEEP_CONFIG / TIMER_CONFIG / DIP 等位定义 | p.24–26 |
