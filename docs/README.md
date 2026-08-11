# Documentation

本目录为工程技术文档。入口请先阅读仓库根目录 [README.md](../README.md)。

## Contents

| Document | Description |
|----------|-------------|
| [hardware.md](./hardware.md) | Hardware overview, power domains, I2C |
| [firmware.md](./firmware.md) | Firmware architecture and configuration |
| [test-plan.md](./test-plan.md) | Test plan L0–L4, acceptance, register steps |
| [power-measurement.md](./power-measurement.md) | Sleep current measurement procedure & results |
| [registers.md](./registers.md) | MAX31334 register map (datasheet-backed) |
| [CHANGELOG.md](./CHANGELOG.md) | Release / change history |

## Reading order

1. Root **README** — build, flash, serial menu  
2. **hardware** → **firmware** — how the board and code work  
3. **test-plan** — what was verified  
4. **power-measurement** — how to measure sleep current correctly  
5. **registers** — when implementing or debugging RTC / PSW  
