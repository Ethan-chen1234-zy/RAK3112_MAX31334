# Power Measurement

## Purpose

Measure **VCC** current with MCU power-gated (PSW SLEEP, `3V3≈0`) and compare to MAX31334 timekeeping current (~70 nA typ) and ESP Deep-sleep (~µA).

## Accepted result (2026-08-11)

| Condition | Reading | Notes |
|-----------|---------|-------|
| USB + meter in parallel | 300–400 µA | Not valid (current sharing) |
| P1 only, ACTIVE | ~41 mA | Expected for ESP32-S3 |
| SLEEP, LDO still on VCC | ~3 mA, `3V3=0` | Gate OK; **AMS1117 reverse bias** |
| **SLEEP, AMS1117 removed** | **0.11–0.3 µA** | **Accepted** |

Board sleep current (~110–300 nA) includes RTC, crystal, PCB leakage, and meter noise. Versus 70 nA typ: about **1.4×–4×**, same order of magnitude; still well below ESP Deep-sleep µA class.

## Procedure

1. Firmware idle at serial menu; note ACTIVE current if desired.  
2. Send **`4`** once (no further serial required).  
3. Within ~**20 s** (`L4_ARM_DELAY_SEC`):  
   - Unplug USB  
   - **Remove or disconnect AMS1117** from VCC  
   - Supply **P1** from the meter only  
4. After auto-sleep: read **I_sleep**; verify **`3V3≈0`**.  
5. Wake with **K1** or wait ~`L4_SLEEP_SEC` (default 120 s).  
6. Optional abort during arm window (USB still connected): send **`a`**.

```
Send '4'
  ├─ 0 … L4_ARM_DELAY_SEC   prepare supply / remove LDO
  ▼
SLEEP (PSW OFF)             read I_sleep
  ├─ up to L4_SLEEP_SEC
  └─ or K1
Cold boot
```

## Critical: isolate AMS1117

Schematic: `USB 5V → AMS1117 → VCC`, and **P1 also ties to VCC**.

With USB removed and P1 powered:

```
Meter → P1.VCC = VCC = LDO.VOUT → reverse into AMS1117 → often mA
```

**For nA-class results:** desolder LDO or cut VOUT↔VCC before measuring.

## Reference levels

| State | Expected order |
|-------|----------------|
| ACTIVE (P1) | tens of mA |
| SLEEP + LDO reverse path | mA (invalid setup) |
| SLEEP + LDO removed | ~0.1–0.3 µA (this board) |
| MAX31334 timekeeping typ | ~70 nA |

## Record template

| Field | Value |
|-------|-------|
| I_active (P1) | |
| I_sleep | |
| AMS1117 | removed / present |
| Supply | P1 + meter |
| Date | |
| `3V3` in sleep | must be ~0 V |
