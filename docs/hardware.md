# Hardware

## Board

| Item | Value |
|------|-------|
| Design | MAX31334_Test VA |
| MCU module | RAK3112 (ESP32-S3) |
| RTC | Analog Devices MAX31334 |
| Schematic | [hardware/MAX31334_VA_260713.pdf](../hardware/MAX31334_VA_260713.pdf) |
| Datasheet | [hardware/max31334.pdf](../hardware/max31334.pdf) |
| More PDFs | [hardware/](../hardware/) (module schematic, ESP32-S3 refs) |

## Purpose

Validate **board-level power gating**: MAX31334 PSW state machine disconnects MCU supply in sleep. Always-on domain keeps RTC (datasheet timekeeping ~70 nA typ), vs ESP on-chip Deep-sleep (~µA).

## Power domains

```
USB 5V ──► AMS1117 ──► VCC (always-on)
                         │
                         ├─► MAX31334 + 32.768 kHz (+ optional VBAT/supercap)
                         └─► Q1 (P-MOS) ──► VDD / 3V3 ──► RAK3112

External supply / meter: P1 (VCC, GND)
Wake button: K1 → DIN (rising edge per schematic note)
```

| Domain | Net | Contents |
|--------|-----|----------|
| Always-on | VCC | RTC, crystal, optional backup |
| Switchable | VDD / 3V3 | RAK3112 module |

I2C pull-ups are on **3V3** (switchable). Correct: no MCU-pin leakage into VCC when gated off.

## Interfaces

| Signal | Connection |
|--------|------------|
| I2C SDA / SCL | GPIO17 / GPIO18 (**Wire1**, not default Wire 9/40) |
| MAX31334 address | 7-bit `0x68` |
| DIN | K1, rising-edge wake (configure `DIP=1`) |
| BOOT / RESET | Board buttons; BOOT used for download / abort cycle |
| Debug UART | USB CDC or P2 header |

## Power gating behavior

| PSW | VCC | 3V3 / VDD | MCU |
|-----|-----|-----------|-----|
| ON (ACTIVE) | 3.3 V | 3.3 V | Running |
| OFF (SLEEP) | 3.3 V | ~0 V | Powered off (cold boot on wake) |

## Measurement note

`P1.VCC` and AMS1117 `VOUT` share **VCC**. Powering from P1 with USB unplugged reverse-biases the LDO and can add **mA**-class current. For nA-class sleep measurements, remove or disconnect the LDO. See [power-measurement.md](./power-measurement.md).
