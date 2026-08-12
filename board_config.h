/**
 * @file board_config.h
 * @brief 本板引脚、时序与测试编译开关（可在包含前 #define 覆盖）
 */

#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include <stdint.h>

/* ---------- 固件版本（发 Release 时与 git tag 对齐，如 v0.4.0）---------- */
#ifndef FW_VERSION
#define FW_VERSION "0.4.0"
#endif

/* ---------- I2C：本板 RTC 在 Wire1(GPIO17/18)，非默认 Wire(9/40) ---------- */
#ifndef PIN_RTC_SDA
#define PIN_RTC_SDA 17
#endif
#ifndef PIN_RTC_SCL
#define PIN_RTC_SCL 18
#endif

#ifndef PIN_BOOT
#define PIN_BOOT 0 /* 板载 BOOT；勿用 BOOT_PIN（与 ESP32 核心宏冲突） */
#endif

#ifndef RUN_L0
#define RUN_L0 1 /* 1=上电跑 L0（串口/引脚冒烟） */
#endif
#ifndef RUN_L1
#define RUN_L1 1 /* 1=上电跑完整 L1（含约5s走时） */
#endif
#ifndef L2_AUTO_IF_ARMED
#define L2_AUTO_IF_ARMED 1 /* 1=仅当 cycle_arm=0xA5 时安全窗后自动 L2 */
#endif
#ifndef L2_COUNTDOWN_SEC
#define L2_COUNTDOWN_SEC 15u /* L2/L3b 休眠时长（秒），TFS=16Hz 时 INIT=秒*16 */
#endif
#ifndef L3_ALARM_DELAY_SEC
#define L3_ALARM_DELAY_SEC 20u /* L3c Alarm1：相对当前时刻延迟秒数后唤醒 */
#endif
#ifndef L4_SLEEP_SEC
#define L4_SLEEP_SEC 120u /* L4：进睡后 PSW OFF 保持时长（秒）；可按 K1 提前醒 */
#endif
#ifndef L4_ARM_DELAY_SEC
#define L4_ARM_DELAY_SEC 20u /* L4：发 '4' 后倒计时秒数，再自动 SLP */
#endif
#ifndef SAFE_WINDOW_SEC
#define SAFE_WINDOW_SEC 10u /* 循环模式下，每次醒来可中止的安全窗（秒） */
#endif

static const uint32_t TICK_POLL_MS = 1000UL; /* L1 走时：每秒读一次 */
static const uint8_t TICK_SAMPLES = 5;       /* L1 走时：连续采样次数 */

#endif /* BOARD_CONFIG_H */
