# Changelog

All notable changes to this project are documented in this file.

Format follows [Keep a Changelog](https://keepachangelog.com/)-style sections.

## [Unreleased]

## [0.4.0] — 2026-08-12

### Added

- `FW_VERSION` in `board_config.h` (printed at boot); align with git tag on release
- `hardware/` PDFs: board schematic, MAX31334 datasheet, RAK3112 / ESP32-S3 references
- Root README section「给同事看什么」for GitHub handoff
- K1 must / must-not table in README and `docs/test_guide.md`

### Changed

- Split firmware into modules: `board_config.h`, `max31334.h/.cpp`, `test_levels.h/.cpp`, `app_menu.h/.cpp`
- Docs link to `hardware/` paths for schematic and datasheet

## [0.3.0] — 2026-08-11

### Changed

- Rename project to `RAK3112_MAX31334` (sleep power-gate validation)
- Serial UI strings switched to ASCII English for SSCOM / GBK terminals
- Colleague test procedure lives in `docs/test_guide.md`

## [0.2.0] — 2026-08-11

### Changed

- Restructured documentation to a standard engineering layout:
  - Root `README.md` as project front page (results, build, serial menu)
  - `docs/hardware.md`, `firmware.md`, `test-plan.md`, `power-measurement.md`
  - `docs/registers.md` kept as datasheet-backed reference
  - Removed duplicated `overview` / `software` / `test-levels` / `l4-measure` docs

### Added

- L4 power-measurement pass recorded: SLEEP **0.11–0.3 µA** at P1 after removing AMS1117
- Documented AMS1117 reverse-bias pitfall when measuring with LDO still on VCC

## [0.1.0] — 2026-08

### Added

- Initial firmware: L0–L4 bring-up for RAK3112 + MAX31334 PSW power gating
- Serial menu: `s`/`c`/`a`, `d`/`t`/`m`, `4`, `1`, `h`
- Safe window + RTC RAM cycle arm to avoid flash brick on auto-sleep
- Register header `max31334_regs.h` and consolidated docs set
