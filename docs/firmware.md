# Firmware

## Sources

| File | Role |
|------|------|
| `RAK3112_MAX31334.ino` | `setup` / `loop` only |
| `board_config.h` | Pins, timing macros, compile switches |
| `max31334_regs.h` | Register map, bit masks, `RtcTime` |
| `max31334.h` / `max31334.cpp` | RTC / PSW driver (API in `.h`, impl in `.cpp`) |
| `test_levels.h` / `test_levels.cpp` | L0–L4 test flows |
| `app_menu.h` / `app_menu.cpp` | Serial menu, safe window, BOOT abort |

Convention: **declarations in `.h`**, **definitions in `.cpp`**. Adjust timing in `board_config.h`.

## Design constraints

| Constraint | Rationale |
|------------|-----------|
| Use Wire1 on `PIN_RTC_SDA/SCL` (17/18) | Board RTC is not on default Wire (GPIO9/40) |
| Enable at least one wake source before `SLP=1` | Datasheet: sleep entry requires `DWE\|TWE\|A1WE\|A2WE` |
| No automatic sleep every boot | Prevents unflashable power-gate loops |
| L4 arms then auto-sleeps after delay | USB may be unplugged; no further serial |

## Boot flow

```
Cold start (DIN / timer / alarm / POR)
  → Serial 115200, max31334Begin()
  → Boot counter++ (RTC RAM 0x30)
  → Optional L0 (RUN_L0) then L1 (RUN_L1)
  → If cycle_arm == 0xA5: safe window → L2 again (or abort)
  → Else: idle menu (serial commands)
```

## Configuration (`board_config.h`)

| Macro | Default | Meaning |
|-------|---------|---------|
| `FW_VERSION` | `"0.4.0"` | Firmware string; print at boot; keep in sync with git tag |
| `PIN_RTC_SDA` / `PIN_RTC_SCL` | 17 / 18 | Wire1 pins |
| `RUN_L0` | 1 | Run L0 at boot |
| `RUN_L1` | 1 | Run L1 at boot |
| `L2_AUTO_IF_ARMED` | 1 | Auto L2 when cycle arm set |
| `L2_COUNTDOWN_SEC` | 15 | L2 / L3b sleep duration |
| `L3_ALARM_DELAY_SEC` | 20 | L3c alarm delay |
| `L4_ARM_DELAY_SEC` | 20 | Delay after `4` before sleep |
| `L4_SLEEP_SEC` | 120 | L4 sleep hold time |
| `SAFE_WINDOW_SEC` | 10 | Abort window in cycle mode |
| `PIN_BOOT` | 0 | BOOT strap GPIO（勿用名 `BOOT_PIN`，与 ESP32 核心冲突） |

## RTC user RAM (TSE=0)

| Address | Use |
|---------|-----|
| `0x30`–`0x33` | Boot count (LE u32) |
| `0x34` | Cycle arm (`0xA5` = armed) |
| `0x35` | Last test id (`0x20`/`0x3A`/`0x3B`/`0x3C`/`0x40`) |

## Serial command map

See root [README.md](../README.md). Register-level steps: [test-plan.md](./test-plan.md).
