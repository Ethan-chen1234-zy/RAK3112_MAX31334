/**
 * @file test_levels.cpp
 * @brief L1~L4 测试流程实现
 */

#include "test_levels.h"

#include <Arduino.h>
#include <stdio.h>

#include "max31334.h"

/* ---------- L0：烧录 / 串口 / 引脚冒烟 ---------- */

bool runL0(void)
{
  pinMode(PIN_BOOT, INPUT_PULLUP);

  Serial.println(F("========== L0 bring-up =========="));
  Serial.println(F("Board : RAK3112 + MAX31334"));
  Serial.println(F("Serial: 115200 8N1"));
  Serial.printf("I2C   : Wire1 SDA=%u SCL=%u addr=0x%02X\r\n",
                (unsigned)PIN_RTC_SDA, (unsigned)PIN_RTC_SCL, MAX31334_ADDR);
  Serial.printf("BOOT  : GPIO%u (held=%u)\r\n",
                (unsigned)PIN_BOOT,
                (digitalRead(PIN_BOOT) == LOW) ? 1u : 0u);

  /* 轻量总线探测：仅 ACK，不做完整时历（那是 L1） */
  const bool ack = rtcProbe();
  if (ack) {
    Serial.println(F("[PASS] I2C ACK at 0x68"));
  } else {
    Serial.println(F("[WARN] no I2C ACK yet (check wiring; L1 will retry)"));
  }

  Serial.println(F("[PASS] serial output OK"));
  Serial.println(F("========== L0 PASS =========="));
  /* L0 以串口可达为通过；I2C 失败只告警，不阻断菜单 */
  (void)ack;
  return true;
}

/* ---------- L1 ---------- */

static bool verifyWriteReadback(void)
{
  RtcTime setTime = {
      .seconds = 30,
      .minutes = 15,
      .hours   = 12,
      .day     = 1,
      .date    = 10,
      .month   = 8,
      .year    = 26,
  };

  Serial.println(F("--- write time + readback ---"));
  if (!rtcWriteTime(setTime)) {
    Serial.println(F("[FAIL] write time"));
    return false;
  }

  RtcTime got;
  if (!rtcReadTime(got)) {
    Serial.println(F("[FAIL] read after write"));
    return false;
  }
  printTime("wrote ", setTime);
  printTime("read  ", got);

  bool ok = (got.minutes == setTime.minutes) &&
            (got.hours == setTime.hours) &&
            (got.date == setTime.date) &&
            (got.month == setTime.month) &&
            (got.year == setTime.year) &&
            (got.seconds >= setTime.seconds) &&
            (got.seconds <= (uint8_t)(setTime.seconds + 2));

  if (!ok) {
    Serial.println(F("[FAIL] readback mismatch"));
    return false;
  }

  Serial.println(F("[PASS] write/readback"));
  return true;
}

static bool verifySecondsTick(void)
{
  Serial.println(F("--- crystal tick check ---"));

  RtcTime t0;
  if (!rtcReadTime(t0)) {
    Serial.println(F("[FAIL] read time before tick"));
    return false;
  }
  printTime("t0    ", t0);

  uint8_t lastSec = t0.seconds;
  uint8_t advances = 0;

  for (uint8_t i = 0; i < TICK_SAMPLES; i++) {
    delay(TICK_POLL_MS);
    RtcTime t;
    if (!rtcReadTime(t)) {
      Serial.println(F("[FAIL] read time during tick"));
      return false;
    }
    printTime("poll  ", t);

    if (t.seconds != lastSec) {
      advances++;
      lastSec = t.seconds;
    }
  }

  if (advances == 0) {
    Serial.println(F("[FAIL] seconds not advancing (check Xtal/X1/X2)"));
    return false;
  }

  Serial.printf("[PASS] seconds advanced %u times in %u polls\r\n",
                advances, (unsigned)TICK_SAMPLES);
  return true;
}

bool runL1(void)
{
  bool pass = true;

  Serial.println(F("========== L1 MAX31334 =========="));
  Serial.printf("Wire1 SDA=%u SCL=%u addr=0x%02X\r\n",
                (unsigned)PIN_RTC_SDA, (unsigned)PIN_RTC_SCL, MAX31334_ADDR);

  if (!rtcProbe()) {
    Serial.println(F("[FAIL] no ACK at 0x68"));
    return false;
  }
  Serial.println(F("[PASS] I2C probe 0x68"));

  if (!ensureOscillatorEnabled()) {
    return false;
  }
  if (!checkStatus()) {
    return false;
  }

  RtcTime now;
  if (!rtcReadTime(now)) {
    Serial.println(F("[FAIL] initial read time"));
    return false;
  }
  printTime("now   ", now);

  if (!verifyWriteReadback()) {
    pass = false;
  }
  if (!verifySecondsTick()) {
    pass = false;
  }

  Serial.println(pass ? F("========== L1 PASS ==========")
                      : F("========== L1 FAIL =========="));
  return pass;
}

/* ---------- L2 / L3 / L4 ---------- */

bool runL2(void)
{
  Serial.println(F("========== L2 power gate (DIN+Timer) =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  if (!cfgDinRisingWake()) {
    Serial.println(F("[FAIL] DIP/EN_OSC config"));
    return false;
  }
  if (!cfgCountdownSeconds(L2_COUNTDOWN_SEC)) {
    Serial.println(F("[FAIL] countdown config"));
    return false;
  }

  char hint[96];
  snprintf(hint, sizeof(hint),
           "Wake: wait ~%u s, or press K1 (DIN rising)",
           (unsigned)L2_COUNTDOWN_SEC);
  return enterPswSleep((uint8_t)(SLP_DWE | SLP_TWE), TEST_ID_L2, hint);
}

bool runL3a_DinOnly(void)
{
  Serial.println(F("========== L3a DIN-only wake =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  (void)timerStop();
  if (!cfgDinRisingWake()) {
    Serial.println(F("[FAIL] DIP config"));
    return false;
  }

  return enterPswSleep(
      SLP_DWE, TEST_ID_L3A,
      "Wake: press K1 only (DIN rising). No timer; stays off until key");
}

bool runL3b_TimerOnly(void)
{
  Serial.println(F("========== L3b Countdown-only wake =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  if (!ensureOscillatorEnabled()) {
    return false;
  }
  if (!cfgCountdownSeconds(L2_COUNTDOWN_SEC)) {
    Serial.println(F("[FAIL] countdown config"));
    return false;
  }

  char hint[80];
  snprintf(hint, sizeof(hint),
           "Wake: timer ~%u s only (do not rely on key; DWE=0)",
           (unsigned)L2_COUNTDOWN_SEC);
  return enterPswSleep(SLP_TWE, TEST_ID_L3B, hint);
}

bool runL3c_AlarmOnly(void)
{
  Serial.println(F("========== L3c Alarm1-only wake =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  (void)timerStop();
  if (!cfgAlarm1FromNow(L3_ALARM_DELAY_SEC)) {
    Serial.println(F("[FAIL] Alarm1 config"));
    return false;
  }

  char hint[80];
  snprintf(hint, sizeof(hint),
           "Wake: Alarm1 only, ~%u s (DWE=0 TWE=0)",
           (unsigned)L3_ALARM_DELAY_SEC);
  return enterPswSleep(SLP_A1WE, TEST_ID_L3C, hint);
}

bool runL4_Measure(void)
{
  Serial.println(F("========== L4 sleep-current measure =========="));
  Serial.println(F("Flow (command first, then rewire yourself):"));
  Serial.println(F("  A. USB powered: note I_active on meter"));
  Serial.printf("  B. Within ~%u s: unplug USB / move meter to P1\r\n",
                (unsigned)L4_ARM_DELAY_SEC);
  Serial.println(F("  C. Auto SLP after countdown (no more serial) -> read I_sleep"));
  Serial.printf("  D. Wake after ~%u s sleep, or press K1 early\r\n",
                (unsigned)L4_SLEEP_SEC);
  Serial.println(F("Note: with USB+AMS1117, I_sleep includes LDO; delta only;"));
  Serial.println(F("      for nA-class: unplug USB, supply VCC from P1/meter only."));
  Serial.println(F("Send 'a' during countdown to abort."));
  Serial.flush();

  for (uint16_t left = L4_ARM_DELAY_SEC; left > 0; left--) {
    Serial.printf("[L4] auto-sleep in %u s...\r\n", (unsigned)left);
    Serial.flush();
    const uint32_t sliceEnd = millis() + 1000UL;
    while ((int32_t)(millis() - sliceEnd) < 0) {
      if (Serial.available()) {
        const int ch = Serial.read();
        if (ch == 'a' || ch == 'A') {
          Serial.println(F("[L4] aborted"));
          return false;
        }
      }
      delay(20);
    }
  }

  Serial.println(F("[L4] time up -> config wake + SLP (serial optional after)"));
  Serial.flush();

  if (!sleepPrepCommon()) {
    return false;
  }
  if (!cfgDinRisingWake()) {
    Serial.println(F("[FAIL] DIP config"));
    return false;
  }
  if (!cfgCountdownSeconds(L4_SLEEP_SEC)) {
    Serial.println(F("[FAIL] long timer config"));
    return false;
  }

  char hint[96];
  snprintf(hint, sizeof(hint),
           "Measuring while off: ~%u s or press K1 to wake",
           (unsigned)L4_SLEEP_SEC);
  return enterPswSleep((uint8_t)(SLP_DWE | SLP_TWE), TEST_ID_L4, hint);
}
