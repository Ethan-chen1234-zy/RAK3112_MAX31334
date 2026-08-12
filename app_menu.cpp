/**
 * @file app_menu.cpp
 * @brief 串口菜单、安全窗、防死循环恢复
 */

#include "app_menu.h"

#include <Arduino.h>

#include "board_config.h"
#include "max31334.h"
#include "max31334_regs.h"
#include "test_levels.h"

bool bootPinHeld(void)
{
  pinMode(PIN_BOOT, INPUT_PULLUP);
  delay(1);
  return digitalRead(PIN_BOOT) == LOW;
}

void printMenu(void)
{
  Serial.println(F("---------- MENU ----------"));
  Serial.println(F("  0  L0  bring-up (serial / pins / I2C ACK)"));
  Serial.println(F("  1  L1  I2C + RTC tick"));
  Serial.println(F("  s  L2  one-shot sleep (DIN+Timer)"));
  Serial.println(F("  c  L2  cycle sleep (armed; a/BOOT exit)"));
  Serial.println(F("  d  L3a DIN-only sleep (must press K1)"));
  Serial.println(F("  t  L3b Countdown-only sleep"));
  Serial.println(F("  m  L3c Alarm1-only sleep"));
  Serial.println(F("  4  L4  measure: auto-sleep after arm delay (unplug USB OK)"));
  Serial.println(F("  a  clear cycle arm, stay powered"));
  Serial.println(F("  h  help"));
  Serial.println(F("Flash recovery: wake via DIN -> hold BOOT -> tap RESET"));
  Serial.println(F("--------------------------"));
}

bool waitSafeWindow(void)
{
  Serial.printf("[SAFE] %u s window: send 'a' or hold BOOT to cancel cycle\r\n",
                (unsigned)SAFE_WINDOW_SEC);
  Serial.flush();

  const uint32_t deadline = millis() + (SAFE_WINDOW_SEC * 1000UL);
  while ((int32_t)(millis() - deadline) < 0) {
    if (bootPinHeld()) {
      forceStayAwake("hold BOOT");
      return false;
    }
    if (Serial.available()) {
      const int ch = Serial.read();
      if (ch == 'a' || ch == 'A' || ch == 'x' || ch == 'X') {
        forceStayAwake("serial abort");
        return false;
      }
    }
    delay(20);
  }
  return true;
}

void handleSerialCommand(void)
{
  while (Serial.available()) {
    const int ch = Serial.read();
    switch (ch) {
      case 'h':
      case 'H':
      case '?':
        printMenu();
        break;
      case 'a':
      case 'A':
        forceStayAwake("serial a");
        break;
      case '0':
        (void)runL0();
        printMenu();
        break;
      case '1':
        (void)runL1();
        printMenu();
        break;
      case 's':
      case 'S':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L2] one-shot sleep (DIN+Timer)"));
        delay(300);
        (void)runL2();
        break;
      case 'c':
      case 'C':
        (void)cycleArmWrite(CYCLE_ARM_MAGIC);
        Serial.println(F("[L2] cycle armed — will re-sleep after each wake"));
        Serial.println(F("     next boot: send 'a' or hold BOOT in safe window to exit"));
        delay(300);
        (void)runL2();
        break;
      case 'd':
      case 'D':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L3a] DIN-only — press K1 after power-off"));
        delay(300);
        (void)runL3a_DinOnly();
        break;
      case 't':
      case 'T':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L3b] Countdown-only"));
        delay(300);
        (void)runL3b_TimerOnly();
        break;
      case 'm':
      case 'M':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L3c] Alarm1-only"));
        delay(300);
        (void)runL3c_AlarmOnly();
        break;
      case '4':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L4] measure flow"));
        (void)runL4_Measure();
        break;
      default:
        break;
    }
  }
}
