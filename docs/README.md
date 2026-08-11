# Documentation

本目录为工程技术文档。入口请先阅读仓库根目录 [README.md](../README.md)。

## Contents

| Document | Description |
|----------|-------------|
| [test_guide.md](./test_guide.md) | 独立测试步骤与流程（交接用） |
| [hardware.md](./hardware.md) | Hardware overview, power domains, I2C |
| [firmware.md](./firmware.md) | Firmware architecture and configuration |
| [test-plan.md](./test-plan.md) | Test plan L0–L4, acceptance, register steps |
| [power-measurement.md](./power-measurement.md) | Sleep current measurement procedure & results |
| [registers.md](./registers.md) | MAX31334 register map (datasheet-backed) |
| [CHANGELOG.md](./CHANGELOG.md) | Release / change history |

## Reading order

1. **test_guide.md** — 同事执行测试
2. Root **README** — build, flash, serial menu
3. **hardware** → **firmware** — how the board and code work
4. **test-plan** / **power-measurement** — engineering detail
5. **registers** — when implementing or debugging RTC / PSW
