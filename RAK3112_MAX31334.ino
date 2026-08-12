/**
 * @file RAK3112_MAX31334.ino
 * @brief RAK3112 + MAX31334 休眠电源门控验证（入口）
 *
 * 模块划分：
 *   board_config.h      引脚 / 时序宏
 *   max31334_regs.h     寄存器与位掩码
 *   max31334.h/.cpp     RTC 驱动
 *   test_levels.h/.cpp  L1~L4 测试
 *   app_menu.h/.cpp     串口菜单与安全窗
 * 文档：README.md 、 docs/test_guide.md
 */

#include <Arduino.h>

#include "app_menu.h"
#include "board_config.h"
#include "max31334.h"
#include "test_levels.h"

void setup()
{
  pinMode(PIN_BOOT, INPUT_PULLUP);

  Serial.begin(115200);
  uint32_t timeout = millis();
  while (!Serial && (millis() - timeout) < 3000) {
    delay(10);
  }

  max31334Begin();

  uint32_t boot = 0;
  if (bootCountBump(boot)) {
    Serial.printf("\r\n========== BOOT #%lu ==========\r\n",
                  (unsigned long)boot);
  } else {
    Serial.println(F("\r\n========== BOOT =========="));
  }
  Serial.println(F("RAK3112_MAX31334 sleep gate test (L0~L4 + safe menu)"));
  Serial.printf("FW %s\r\n", FW_VERSION);
  Serial.printf("L0=%d L1=%d AUTO=%d Timer=%us Alarm=%us L4arm=%us L4sleep=%us SAFE=%us\r\n",
                RUN_L0, RUN_L1, L2_AUTO_IF_ARMED, (unsigned)L2_COUNTDOWN_SEC,
                (unsigned)L3_ALARM_DELAY_SEC, (unsigned)L4_ARM_DELAY_SEC,
                (unsigned)L4_SLEEP_SEC, (unsigned)SAFE_WINDOW_SEC);

  if (bootPinHeld()) {
    if (rtcProbe()) {
      forceStayAwake("BOOT held at power-up");
    } else {
      Serial.println(F("[SAFE] BOOT held (RTC NACK; still skip auto-sleep)"));
    }
  }

#if RUN_L0
  (void)runL0();
#endif

#if RUN_L1
  if (!runL1()) {
    Serial.println(F("[WARN] L1 failed; menu still usable if bus recovers"));
  }
#else
  if (!rtcProbe() || !ensureOscillatorEnabled()) {
    Serial.println(F("[WARN] RTC not ready"));
  }
#endif

  printLastTestId();

  uint8_t arm = 0;
  (void)cycleArmRead(arm);
  Serial.printf("[INFO] cycle_arm=0x%02X (%s)\r\n",
                arm, (arm == CYCLE_ARM_MAGIC) ? "cycle armed" : "idle");

  printMenu();

#if L2_AUTO_IF_ARMED
  if (arm == CYCLE_ARM_MAGIC) {
    Serial.println(F("[INFO] cycle armed — safe window, then L2 (or abort)"));
    if (waitSafeWindow()) {
      (void)runL2();
    }
  } else {
    Serial.println(F("[INFO] idle: no auto-sleep. Send 0/1/s/c/d/t/m/4 when needed."));
  }
#else
  Serial.println(F("[INFO] L2_AUTO_IF_ARMED=0; sleep only via serial cmds."));
  (void)arm;
#endif
}

void loop()
{
  handleSerialCommand();

  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > 5000UL) {
    lastBeat = millis();
    RtcTime t;
    if (rtcReadTime(t)) {
      printTime("idle  ", t);
    }
  }
  delay(10);
}
