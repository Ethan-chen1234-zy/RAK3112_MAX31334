# Firmware

## Sources

| File | Role |
|------|------|
| `RAK3112_MAX31334.ino` | Sleep power-gate test app: L1–L4, serial menu, anti-brick guards |
| `max31334_regs.h` | Register addresses, bit masks, timing macros, `RtcTime` |

## Design constraints

| Constraint | Rationale |
|------------|-----------|
| Use `Wire1` (GPIO17/18) | Board RTC is not on default Wire (GPIO9/40) |
| Enable at least one wake source before `SLP=1` | Datasheet: sleep entry requires `DWE\|TWE\|A1WE\|A2WE` |
| No automatic sleep every boot | Prevents unflashable power-gate loops |
| L4 arms then auto-sleeps after delay | USB may be unplugged; no further serial |

## Boot flow

```
Cold start (DIN / timer / alarm / POR)
  → Serial 115200, Wire1 @ 100 kHz
  → Boot counter++ (RTC RAM 0x30)
  → Optional L1 (RUN_L1)
  → If cycle_arm == 0xA5: safe window → L2 again (or abort)
  → Else: idle menu (serial commands)
```

## Configuration (`max31334_regs.h`)

| Macro | Default | Meaning |
|-------|---------|---------|
| `RUN_L1` | 1 | Run L1 at boot |
| `L2_AUTO_IF_ARMED` | 1 | Auto L2 when cycle arm set |
| `L2_COUNTDOWN_SEC` | 15 | L2 / L3b sleep duration |
| `L3_ALARM_DELAY_SEC` | 20 | L3c alarm delay |
| `L4_ARM_DELAY_SEC` | 20 | Delay after `4` before sleep |
| `L4_SLEEP_SEC` | 120 | L4 sleep hold time |
| `SAFE_WINDOW_SEC` | 10 | Abort window in cycle mode |
| `BOOT_PIN` | 0 | BOOT strap GPIO |

## RTC user RAM (TSE=0)

| Address | Use |
|---------|-----|
| `0x30`–`0x33` | Boot count (LE u32) |
| `0x34` | Cycle arm (`0xA5` = armed) |
| `0x35` | Last test id (`0x20`/`0x3A`/`0x3B`/`0x3C`/`0x40`) |

## Serial command map

See root [README.md](../README.md). Register-level steps: [test-plan.md](./test-plan.md).
