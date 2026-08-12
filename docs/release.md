# Release 操作说明（手动，无 CI）

流程：**改代码 → 提交 → 打 tag → 建 Release**。本仓库不依赖 GitHub Actions。

## 1. 改代码（含版本宏）

1. 修改功能 / 文档。
2. 更新 `board_config.h` 中 `FW_VERSION`（与即将打的 tag 一致，如 `"0.4.0"` ↔ `v0.4.0`）。
3. 更新 `docs/CHANGELOG.md`：把变更写入对应版本节。
4. 本地烧录确认：串口启动行含 `FW 0.4.0`。

## 2. 提交并推送

```bash
git add -A
git status
git commit -m "Release v0.4.0: modular firmware, hardware PDFs, K1 rules."
git push origin master
```

## 3. 打 tag 并推送

```bash
git tag -a v0.4.0 -m "v0.4.0 — modular firmware + handoff docs"
git push origin v0.4.0
```

## 4. 建 GitHub Release

**网页：** Repo → **Releases** → **Draft a new release**

| 项 | 填法 |
|----|------|
| Choose tag | `v0.4.0`（已推送则可选；否则 Create new tag） |
| Target | `master`（对应该提交） |
| Release title | `v0.4.0` |
| Describe | 见下方「Release 描述模板」 |
| Attach binaries | 可选；本工程可只发源码 tag，不挂 `.bin` |
| Set as the latest release | 勾选 |

**或 CLI：**

```bash
gh release create v0.4.0 --title "v0.4.0" --notes-file - <<'EOF'
（粘贴下方描述正文）
EOF
```

## Release 描述模板（v0.4.0）

```markdown
## Summary

RAK3112 + MAX31334 sleep power-gating validation firmware.
MCU supply is cut in sleep; always-on RTC wakes via DIN / Timer / Alarm1.

## What's in this release

- Modular firmware: `board_config`, `max31334`, `test_levels`, `app_menu`
- `FW_VERSION` printed at boot (this tag: **0.4.0**)
- Hardware PDFs under `hardware/` (schematic + datasheets)
- Colleague handoff: `docs/test_guide.md`, K1 must/must-not rules
- L0–L4 verified; sleep current **0.11–0.3 µA** (AMS1117 removed, P1)

## For testers / HW report

1. Start: root `README.md`
2. Run tests: `docs/test_guide.md` (**read K1 rules before `t` / `m`**)
3. Design / principle: `docs/hardware.md`, `docs/registers.md`, `hardware/*.pdf`
4. Current data: `docs/power-measurement.md`

## Build

- Board: **RAKwireless RAK3112**
- Serial: **115200**
- Open `RAK3112_MAX31334.ino`, flash, then use menu `0/1/s/c/d/t/m/4`

## Notes

- `t` / `m`: do **not** press K1 (DIN wake disabled by design)
- L4 nA measurement requires isolating AMS1117
```

## 版本约定

| 项 | 约定 |
|----|------|
| Tag | `vMAJOR.MINOR.PATCH`（如 `v0.4.0`） |
| `FW_VERSION` | 无 `v` 前缀字符串（如 `"0.4.0"`） |
| Changelog | `docs/CHANGELOG.md` 同号章节 |
