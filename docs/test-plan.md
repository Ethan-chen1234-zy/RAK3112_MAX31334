# Test Plan

Firmware: `RAK3112_MAX31334.ino` (+ `max31334.*`, `test_levels.*`, `app_menu.*`)
  
PSW states (datasheet): **ACTIVE** → **WAIT** → **SLEEP** (PSW OFF).

## Summary

| Level | Objective | How | Result |
|-------|-----------|-----|--------|
| L0 | Flash / serial | USB | Pass |
| L1 | I2C + oscillator | Boot / `1` | Pass |
| L2 | Power gate | `s` / `c` / `a` | Pass |
| L3a | DIN-only wake | `d` | Pass |
| L3b | Timer-only wake | `t` | Pass |
| L3c | Alarm1-only wake | `m` | Pass |
| L4 | Sleep current | `4` + P1, LDO removed | Pass · **0.11–0.3 µA** |

## Common register → state

| Action | Reg | Value | Effect |
|--------|-----|-------|--------|
| Enable oscillator | `0x03` | `EN_OSC=1` | Required before sleep |
| DIN rising | `0x03` | `DIP=1` | Match schematic K1 |
| Sleep status | `0x04` | read `SLST` | 1 = SLEEP |
| Stay awake | `0x07` | `0x00` | Clear SLP / wake enables |
| Stop timer | `0x06` | `TE=0` | — |
| Enter sleep | `0x07` | `SLP=1` + ≥1 wake enable | → WAIT → SLEEP |

Wake enables in `0x07`: `DWE` bit3, `TWE` bit2, `A1WE` bit0. Firmware uses `WSTO=2` (~15.6 ms).

## L1 — I2C / RTC

| Step | Register | Action | Expect |
|------|----------|--------|--------|
| 1 | `0x68` | Probe | ACK |
| 2 | `0x03` | `EN_OSC=1` | Osc on |
| 3 | `0x00` | Read `OSF` | Ideally 0 |
| 4 | `0x09`–`0x0F` | Write/read time | Match |
| 5 | `0x09` | Poll seconds | Increments |

Remains ACTIVE (no `SLP`).

## L2 — Power gate (DIN + Timer)

| Step | Register | Write |
|------|----------|-------|
| 1 | `0x03` | `EN_OSC \| DIP` |
| 2 | `0x06`, `0x1B`/`0x1C` | TFS=16 Hz, `INIT=sec×16`, `TE=1` |
| 3 | `0x35` | `0x20` |
| 4 | `0x07` | `SLP \| WSTO \| DWE \| TWE` (e.g. `0xAC`) |

- `s`: one-shot (clear cycle arm)  
- `c`: set `0x34=0xA5`, re-sleep after safe window  
- `a`: clear arm, stop timer, `SLEEP_CONFIG=0`

**Accept:** serial drops; `3V3≈0`; `VCC≈3.3`; wake via timer or K1; cold boot log.

## L3 — Isolated wake sources

| Case | Key | `0x07` enables | Notes |
|------|-----|----------------|-------|
| L3a | `d` | `DWE` only | `TE=0`; must press K1 |
| L3b | `t` | `TWE` only | Countdown |
| L3c | `m` | `A1WE` only | Alarm1 @ `0x10`–`0x15` |

Last-test ids in `0x35`: `0x3A` / `0x3B` / `0x3C`.

## L4 — Current measurement

| Step | Action |
|------|--------|
| 1 | Send `4`; wait `L4_ARM_DELAY_SEC` (abort with `a` if USB still connected) |
| 2 | Unplug USB; remove AMS1117 for true sleep current |
| 3 | Meter on P1 only; auto `SLP` with `DWE\|TWE`; id `0x40` |
| 4 | Read I_sleep; confirm `3V3≈0` |

Full procedure and data: [power-measurement.md](./power-measurement.md).

## User RAM map

| Address | Content |
|---------|---------|
| `0x30`–`0x33` | Boot counter |
| `0x34` | Cycle arm (`0xA5`) |
| `0x35` | Last test id |
