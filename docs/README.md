# Documentation

本目录为工程技术文档。入口请先阅读仓库根目录 [README.md](../README.md)。

原理图与芯片手册 PDF 在仓库 [hardware/](../hardware/)，不在本目录。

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
| [release.md](./release.md) | Manual GitHub Release steps (no CI) |
| [../hardware/](../hardware/) | Schematics and datasheets (PDF) |

## Reading order

1. **test_guide.md** — 同事执行测试
2. Root **README** — build, flash, serial menu；「给同事看什么」表
3. **hardware.md** + **../hardware/** PDF — board design
4. **registers.md** — PSW / wake operating principle
5. **power-measurement.md** / **test-plan.md** — results and register-level steps
6. **firmware.md** — only if inspecting software architecture
