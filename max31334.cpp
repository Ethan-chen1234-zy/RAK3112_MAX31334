/**
 * @file max31334.cpp
 * @brief MAX31334 驱动实现（I2C / 时历 / 定时 / PSW 休眠）
 */

#include "max31334.h"

#include <Arduino.h>
#include <Wire.h>

/* ---------- BCD ---------- */

static uint8_t bcdToBin(uint8_t bcd)
{
  return (uint8_t)(((bcd >> 4) * 10u) + (bcd & 0x0Fu));
}

static uint8_t binToBcd(uint8_t bin)
{
  return (uint8_t)(((bin / 10u) << 4) | (bin % 10u));
}

/* ---------- 总线 ---------- */

void max31334Begin(void)
{
  Wire1.begin(PIN_RTC_SDA, PIN_RTC_SCL);
  Wire1.setClock(100000);
}

bool rtcWriteReg(uint8_t reg, uint8_t value)
{
  Wire1.beginTransmission(MAX31334_ADDR);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}

bool rtcReadRegs(uint8_t reg, uint8_t *buf, size_t len)
{
  Wire1.beginTransmission(MAX31334_ADDR);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) {
    return false;
  }

  size_t got = Wire1.requestFrom((int)MAX31334_ADDR, (int)len);
  if (got != len) {
    return false;
  }

  for (size_t i = 0; i < len; i++) {
    buf[i] = (uint8_t)Wire1.read();
  }
  return true;
}

bool rtcReadReg(uint8_t reg, uint8_t &value)
{
  return rtcReadRegs(reg, &value, 1);
}

bool rtcProbe(void)
{
  Wire1.beginTransmission(MAX31334_ADDR);
  return Wire1.endTransmission() == 0;
}

/* ---------- 时历 / 状态 ---------- */

bool rtcReadTime(RtcTime &t)
{
  uint8_t raw[7];
  if (!rtcReadRegs(REG_SECONDS, raw, sizeof(raw))) {
    return false;
  }

  t.seconds = bcdToBin(raw[0] & 0x7F);
  t.minutes = bcdToBin(raw[1] & 0x7F);
  t.hours   = bcdToBin(raw[2] & 0x3F);
  t.day     = bcdToBin(raw[3] & 0x07);
  t.date    = bcdToBin(raw[4] & 0x3F);
  t.month   = bcdToBin(raw[5] & 0x1F);
  t.year    = bcdToBin(raw[6]);
  return true;
}

bool rtcWriteTime(const RtcTime &t)
{
  if (!rtcWriteReg(REG_SECONDS, binToBcd(t.seconds) & 0x7F)) {
    return false;
  }
  if (!rtcWriteReg(REG_MINUTES, binToBcd(t.minutes) & 0x7F)) {
    return false;
  }
  if (!rtcWriteReg(REG_HOURS, binToBcd(t.hours) & 0x3F)) {
    return false;
  }
  if (!rtcWriteReg(REG_DAY, t.day & 0x07)) {
    return false;
  }
  if (!rtcWriteReg(REG_DATE, binToBcd(t.date) & 0x3F)) {
    return false;
  }
  if (!rtcWriteReg(REG_MONTH, binToBcd(t.month) & 0x1F)) {
    return false;
  }
  if (!rtcWriteReg(REG_YEAR, binToBcd(t.year))) {
    return false;
  }
  delay(5);
  return true;
}

void printTime(const char *tag, const RtcTime &t)
{
  Serial.printf("%s %02u-%02u-%02u %02u:%02u:%02u (dow=%u)\r\n",
                tag, t.year, t.month, t.date, t.hours, t.minutes, t.seconds, t.day);
}

static bool bootCountRead(uint32_t &count)
{
  uint8_t b[4];
  if (!rtcReadRegs(REG_BOOT_CNT0, b, sizeof(b))) {
    return false;
  }
  count = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) |
          ((uint32_t)b[3] << 24);
  if (count == 0xFFFFFFFFu) {
    count = 0;
  }
  return true;
}

static bool bootCountWrite(uint32_t count)
{
  if (!rtcWriteReg(REG_BOOT_CNT0, (uint8_t)(count & 0xFFu))) {
    return false;
  }
  if (!rtcWriteReg((uint8_t)(REG_BOOT_CNT0 + 1), (uint8_t)((count >> 8) & 0xFFu))) {
    return false;
  }
  if (!rtcWriteReg((uint8_t)(REG_BOOT_CNT0 + 2), (uint8_t)((count >> 16) & 0xFFu))) {
    return false;
  }
  return rtcWriteReg((uint8_t)(REG_BOOT_CNT0 + 3), (uint8_t)((count >> 24) & 0xFFu));
}

bool bootCountBump(uint32_t &countOut)
{
  static bool ramReady = false;
  if (!ramReady) {
    uint8_t cfg = 0;
    if (!rtcReadReg(REG_TIMESTAMP_CFG, cfg)) {
      return false;
    }
    if ((cfg & TS_CFG_TSE) != 0) {
      if (!rtcWriteReg(REG_TIMESTAMP_CFG, (uint8_t)(cfg & (uint8_t)~TS_CFG_TSE))) {
        return false;
      }
    }
    ramReady = true;
  }

  uint32_t count = 0;
  if (!bootCountRead(count)) {
    return false;
  }
  count++;
  if (!bootCountWrite(count)) {
    return false;
  }
  countOut = count;
  return true;
}

bool ensureOscillatorEnabled(void)
{
  uint8_t cfg1 = 0;
  if (!rtcReadReg(REG_RTC_CONFIG1, cfg1)) {
    Serial.println(F("[FAIL] read RTC_CONFIG1"));
    return false;
  }

  Serial.printf("RTC_CONFIG1=0x%02X (EN_OSC=%u DIP=%u)\r\n",
                cfg1, (cfg1 & CFG1_EN_OSC) ? 1 : 0, (cfg1 & CFG1_DIP) ? 1 : 0);

  if ((cfg1 & CFG1_EN_OSC) == 0) {
    cfg1 |= CFG1_EN_OSC;
    if (!rtcWriteReg(REG_RTC_CONFIG1, cfg1)) {
      Serial.println(F("[FAIL] write EN_OSC=1"));
      return false;
    }
    Serial.println(F("EN_OSC was 0, now set"));
    delay(1000);
  }
  return true;
}

bool checkStatus(void)
{
  uint8_t st = 0;
  if (!rtcReadReg(REG_STATUS, st)) {
    Serial.println(F("[FAIL] read STATUS"));
    return false;
  }

  Serial.printf("STATUS=0x%02X OSF=%u PFAIL=%u\r\n",
                st, (st & STATUS_OSF) ? 1 : 0, (st >> 5) & 0x01);

  if (st & STATUS_OSF) {
    Serial.println(F("[WARN] OSF=1 oscillator stop flag set"));
  }
  return true;
}

bool cfgDinRisingWake(void)
{
  uint8_t cfg1 = 0;
  if (!rtcReadReg(REG_RTC_CONFIG1, cfg1)) {
    return false;
  }
  cfg1 |= CFG1_EN_OSC;
  cfg1 |= CFG1_DIP;
  if (!rtcWriteReg(REG_RTC_CONFIG1, cfg1)) {
    return false;
  }
  Serial.printf("RTC_CONFIG1<=0x%02X (DIP=1 rising, EN_OSC=1)\r\n", cfg1);
  return true;
}

bool cfgCountdownSeconds(uint16_t seconds)
{
  uint16_t ticks = (uint16_t)(seconds * 16u);

  if (!rtcWriteReg(REG_TIMER_CONFIG, TMR_TFS_16HZ)) {
    return false;
  }
  if (!rtcWriteReg(REG_TIMER_INIT2, (uint8_t)((ticks >> 8) & 0xFFu))) {
    return false;
  }
  if (!rtcWriteReg(REG_TIMER_INIT1, (uint8_t)(ticks & 0xFFu))) {
    return false;
  }
  if (!rtcWriteReg(REG_TIMER_CONFIG, (uint8_t)(TMR_TE | TMR_TFS_16HZ))) {
    return false;
  }

  Serial.printf("TIMER_INIT=%u (~%u s @16Hz), TE=1\r\n",
                (unsigned)ticks, (unsigned)seconds);
  return true;
}

bool timerStop(void)
{
  return rtcWriteReg(REG_TIMER_CONFIG, TMR_TFS_16HZ);
}

bool enterPswSleep(uint8_t wakeBits, uint8_t testId, const char *hint)
{
  (void)rtcWriteReg(REG_LAST_TEST, testId);

  Serial.printf("[INFO] after cut, measure 3V3: expect ~0 V\r\n");
  Serial.printf("[INFO] %s\r\n", hint);
  Serial.println(F("[INFO] write SLP=1 (WAIT then SLEEP, PSW OFF)..."));
  Serial.flush();

  const uint8_t sleepCfg =
      (uint8_t)(SLP_SLP | SLP_WSTO_15_6MS | wakeBits);

  if (!rtcWriteReg(REG_SLEEP_CONFIG, sleepCfg)) {
    Serial.println(F("[FAIL] write SLEEP_CONFIG"));
    return false;
  }

  Serial.printf("SLEEP_CONFIG<=0x%02X (wake=0x%02X test=0x%02X)\r\n",
                sleepCfg, wakeBits, testId);
  Serial.flush();

  delay(100);
  Serial.println(F("[FAIL] still running after SLP — PSW did not cut VDD"));
  Serial.println(F("       check Q1/Q2, PSW-CONTROL, wake enables"));
  return false;
}

bool sleepPrepCommon(void)
{
  if (!rtcProbe()) {
    Serial.println(F("[FAIL] no ACK at 0x68"));
    return false;
  }
  if (!ensureOscillatorEnabled()) {
    return false;
  }
  if (!checkStatus()) {
    return false;
  }

  uint8_t slst = 0;
  if (rtcReadReg(REG_RTC_CONFIG2, slst)) {
    Serial.printf("RTC_CONFIG2=0x%02X SLST=%u (0=not sleep)\r\n",
                  slst, (slst >> 7) & 0x01);
  }
  return true;
}

static void rtcTimeAddSeconds(RtcTime &t, uint16_t delaySec)
{
  uint32_t sec = (uint32_t)t.seconds + delaySec;
  t.seconds = (uint8_t)(sec % 60u);
  uint32_t min = (uint32_t)t.minutes + (sec / 60u);
  t.minutes = (uint8_t)(min % 60u);
  uint32_t hrs = (uint32_t)t.hours + (min / 60u);
  t.hours = (uint8_t)(hrs % 24u);
}

bool cfgAlarm1FromNow(uint16_t delaySec)
{
  RtcTime now;
  if (!rtcReadTime(now)) {
    return false;
  }
  printTime("now   ", now);

  RtcTime alm = now;
  rtcTimeAddSeconds(alm, delaySec);
  printTime("alarm ", alm);

  uint8_t hoursReg = 0;
  if (!rtcReadReg(REG_HOURS, hoursReg)) {
    return false;
  }
  if ((hoursReg & (1u << 6)) != 0) {
    hoursReg = (uint8_t)(hoursReg & (uint8_t)~(1u << 6));
    if (!rtcWriteReg(REG_HOURS, hoursReg)) {
      return false;
    }
  }

  if (!rtcWriteReg(REG_ALM1_SEC, binToBcd(alm.seconds) & 0x7F)) {
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_MIN, binToBcd(alm.minutes) & 0x7F)) {
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_HRS, binToBcd(alm.hours) & 0x3F)) {
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_DAY_DATE, A1M4)) {
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_MON, (uint8_t)(A1M5 | A1M6))) {
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_YEAR, 0x00)) {
    return false;
  }

  Serial.printf("Alarm1 @ +%u s (H:M:S match)\r\n", (unsigned)delaySec);
  return true;
}

bool cycleArmRead(uint8_t &arm)
{
  return rtcReadReg(REG_CYCLE_ARM, arm);
}

bool cycleArmWrite(uint8_t arm)
{
  return rtcWriteReg(REG_CYCLE_ARM, arm);
}

bool forceStayAwake(const char *why)
{
  Serial.printf("[SAFE] stay awake (%s)\r\n", why);

  (void)cycleArmWrite(0x00);
  (void)timerStop();

  uint8_t cfg2 = 0;
  if (rtcReadReg(REG_RTC_CONFIG2, cfg2)) {
    cfg2 = (uint8_t)(cfg2 & (uint8_t)~(1u << 4));
    (void)rtcWriteReg(REG_RTC_CONFIG2, cfg2);
  }
  (void)rtcWriteReg(REG_SLEEP_CONFIG, 0x00);

  return true;
}

static const char *testIdName(uint8_t id)
{
  switch (id) {
    case TEST_ID_L2:  return "L2 DIN+Timer";
    case TEST_ID_L3A: return "L3a DIN-only";
    case TEST_ID_L3B: return "L3b Timer-only";
    case TEST_ID_L3C: return "L3c Alarm1-only";
    case TEST_ID_L4:  return "L4 P1 current";
    default:          return "unknown/none";
  }
}

void printLastTestId(void)
{
  uint8_t id = 0;
  if (!rtcReadReg(REG_LAST_TEST, id)) {
    return;
  }
  Serial.printf("[INFO] last sleep test: 0x%02X (%s)\r\n", id, testIdName(id));
}
