/**
 * @file RAK3112_MAX31334.ino
 * @brief RAK3112 + MAX31334 休眠电源门控验证固件（L1~L4 + 防死循环菜单）
 *
 * 工程：RAK3112_MAX31334
 * 文档：README.md 、 docs/test_guide.md 、 docs/
 * 串口日志：ASCII English（兼容 SSCOM 等默认 GBK 终端）
 * 常量/宏：max31334_regs.h
 */

#include <Arduino.h>
#include <Wire.h>
#include "max31334_regs.h" /* 编译开关、寄存器地址/位掩码、RtcTime */

/* ---------- BCD：时历寄存器为 BCD（规格书）---------- */

static uint8_t bcdToBin(uint8_t bcd)
{
  return (uint8_t)(((bcd >> 4) * 10u) + (bcd & 0x0Fu));
}

static uint8_t binToBcd(uint8_t bin)
{
  return (uint8_t)(((bin / 10u) << 4) | (bin % 10u));
}

/* ---------- I2C 原语（Wire1 → MAX31334）---------- */

static bool rtcWriteReg(uint8_t reg, uint8_t value)
{
  Wire1.beginTransmission(MAX31334_ADDR);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}

/* 连续读：先写寄存器指针，再 repeated-start 读出 */
static bool rtcReadRegs(uint8_t reg, uint8_t *buf, size_t len)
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

static bool rtcReadReg(uint8_t reg, uint8_t &value)
{
  return rtcReadRegs(reg, &value, 1);
}

static bool rtcProbe(void)
{
  Wire1.beginTransmission(MAX31334_ADDR);
  return Wire1.endTransmission() == 0;
}

/* ---------- 时间 / 状态 ---------- */

static bool rtcReadTime(RtcTime &t)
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

static bool rtcWriteTime(const RtcTime &t)
{
  /* 规格书：写时历后约 3ms 窗口更新，稍作延时再读 */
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

static void printTime(const char *tag, const RtcTime &t)
{
  Serial.printf("%s %02u-%02u-%02u %02u:%02u:%02u (dow=%u)\r\n",
                tag, t.year, t.month, t.date, t.hours, t.minutes, t.seconds, t.day);
}

/*
 * 冷启动计数放在 MAX31334 RAM(0x30)：
 * 因为 VDD 掉电后 ESP 片内 RTC 记忆会丢；片外 RTC 常开域仍在。
 * 注意：不要每次 boot 脉冲 TSR，否则会清掉计数。
 */
static bool bootCountRead(uint32_t &count)
{
  uint8_t b[4];
  if (!rtcReadRegs(REG_BOOT_CNT0, b, sizeof(b))) {
    return false;
  }
  count = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) |
          ((uint32_t)b[3] << 24);
  if (count == 0xFFFFFFFFu) { /* 未初始化常见为全 1 */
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

static bool bootCountBump(uint32_t &countOut)
{
  static bool ramReady = false;
  if (!ramReady) {
    /* 仅确保 TSE=0（时间戳当 RAM）；不清 TSR */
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

/* 确保晶振使能：进 SLEEP 要求振荡器正常（OSF 不能为 1） */
static bool ensureOscillatorEnabled(void)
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
    delay(1000); /* 规格书：起振通常 <1s */
  }
  return true;
}

static bool checkStatus(void)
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

/* ========== L1：I2C + 时历读写 + 晶振走时 ========== */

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

  /* 允许读写间隙内秒针走 0~2 秒 */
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

/* 连续采样秒寄存器，证明 32.768k 晶振在跑 */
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

static bool runL1(void)
{
  bool pass = true;

  Serial.println(F("========== L1 MAX31334 =========="));
  Serial.printf("Wire1 SDA=%u SCL=%u addr=0x%02X\r\n",
                (unsigned)SDA1, (unsigned)SCL1, MAX31334_ADDR);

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

/* ========== L2 / L3 电源门控与唤醒分项 ========== */

/* DIP=1：DIN 上升沿；与原理图「按键上升沿唤醒」一致 */
static bool cfgDinRisingWake(void)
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

/*
 * 倒计时：规格书 Table 5
 *   Step1 TE=0 可写 INIT → Step2 TE=1 开始倒数
 * 时长 ≈ TIMER_INIT / 16（TFS=16Hz）
 */
static bool cfgCountdownSeconds(uint16_t seconds)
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

/* 停倒计时（TE=0），避免误开 TWE 路径 */
static bool timerStop(void)
{
  return rtcWriteReg(REG_TIMER_CONFIG, TMR_TFS_16HZ);
}

/*
 * L2/L3 共用：按唤醒掩码写 SLEEP_CONFIG 进入 PSW SLEEP。
 * wakeBits：DWE / TWE / A1WE 等组合（规格书：至少一个非 0 才能进睡）。
 * testId：写入 RTC RAM，冷启动后打印，确认是哪条唤醒路径。
 */
static bool enterPswSleep(uint8_t wakeBits, uint8_t testId, const char *hint)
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

static bool sleepPrepCommon(void)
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

/* 相对当前时刻加 delaySec，简单进位（用于 L3c 短延时闹钟） */
static void rtcTimeAddSeconds(RtcTime &t, uint16_t delaySec)
{
  uint32_t sec = (uint32_t)t.seconds + delaySec;
  t.seconds = (uint8_t)(sec % 60u);
  uint32_t min = (uint32_t)t.minutes + (sec / 60u);
  t.minutes = (uint8_t)(min % 60u);
  uint32_t hrs = (uint32_t)t.hours + (min / 60u);
  t.hours = (uint8_t)(hrs % 24u);
  /* 跨日不改 date：短延时测试足够；长延时请改日历匹配 */
}

/*
 * Alarm1：时/分/秒匹配（屏蔽日/月/年）。
 * Table 3：A1M6=1 A1M5=1 A1M4=1 A1M3=0 A1M2=0 A1M1=0
 * → Alarm when hours, minutes, and seconds match
 */
static bool cfgAlarm1FromNow(uint16_t delaySec)
{
  RtcTime now;
  if (!rtcReadTime(now)) {
    return false;
  }
  printTime("now   ", now);

  RtcTime alm = now;
  rtcTimeAddSeconds(alm, delaySec);
  printTime("alarm ", alm);

  /* 先保证 24h 制（清 F_24_12） */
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
  if (!rtcWriteReg(REG_ALM1_DAY_DATE, A1M4)) { /* 屏蔽日 */
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_MON, (uint8_t)(A1M5 | A1M6))) { /* 屏蔽月/年 */
    return false;
  }
  if (!rtcWriteReg(REG_ALM1_YEAR, 0x00)) {
    return false;
  }

  Serial.printf("Alarm1 @ +%u s (H:M:S match)\r\n", (unsigned)delaySec);
  return true;
}

/*
 * L2：DIN + Countdown 同时使能（综合门控冒烟）。
 */
static bool runL2(void)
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

/* L3a：仅 DWE — 必须按 K1，定时器关闭 */
static bool runL3a_DinOnly(void)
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

/* L3b：仅 TWE — 不要按键干扰；不使能 DWE */
static bool runL3b_TimerOnly(void)
{
  Serial.println(F("========== L3b Countdown-only wake =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  /* 仍置 EN_OSC；DIN 极性无关紧要，因 DWE=0 */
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

/* L3c：仅 A1WE — Alarm1 相对当前 +L3_ALARM_DELAY_SEC */
static bool runL3c_AlarmOnly(void)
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

/*
 * L4：真低功耗测流专用进睡。
 *
 * 为何发完 '4' 就倒计时自动睡、不再等 'y'：
 *   拔掉 USB 后串口无法再发命令。所以必须「先发指令，再自行接线/看表」。
 * L4_ARM_DELAY_SEC：给你拔 USB、切电源计、盯表的时间。
 * L4_SLEEP_SEC：进 SLEEP 后保持多久（可读稳态功耗），可按 K1 提前醒。
 */
static bool runL4_Measure(void)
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

  /* 倒计时：允许中途 'a' 取消；不依赖后续串口 */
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

static void printLastTestId(void)
{
  uint8_t id = 0;
  if (!rtcReadReg(REG_LAST_TEST, id)) {
    return;
  }
  Serial.printf("[INFO] last sleep test: 0x%02X (%s)\r\n", id, testIdName(id));
}

/* ========== 防死循环 / 恢复 ========== */

static bool cycleArmRead(uint8_t &arm)
{
  return rtcReadReg(REG_CYCLE_ARM, arm);
}

static bool cycleArmWrite(uint8_t arm)
{
  return rtcWriteReg(REG_CYCLE_ARM, arm);
}

/* 清循环武装，并尽量把 PSW 状态机拉回可配置的清醒态 */
static bool forceStayAwake(const char *why)
{
  Serial.printf("[SAFE] stay awake (%s)\r\n", why);

  (void)cycleArmWrite(0x00);
  (void)timerStop();

  uint8_t cfg2 = 0;
  if (rtcReadReg(REG_RTC_CONFIG2, cfg2)) {
    cfg2 = (uint8_t)(cfg2 & (uint8_t)~(1u << 4)); /* 清 DSE */
    (void)rtcWriteReg(REG_RTC_CONFIG2, cfg2);
  }
  (void)rtcWriteReg(REG_SLEEP_CONFIG, 0x00); /* SLP=0，关闭唤醒使能 */

  return true;
}

static bool bootPinHeld(void)
{
  pinMode(BOOT_PIN, INPUT_PULLUP);
  delay(1);
  return digitalRead(BOOT_PIN) == LOW;
}

static void printMenu(void)
{
  Serial.println(F("---------- MENU ----------"));
  Serial.println(F("  s  L2  one-shot sleep (DIN+Timer)"));
  Serial.println(F("  c  L2  cycle sleep (armed; a/BOOT exit)"));
  Serial.println(F("  d  L3a DIN-only sleep (must press K1)"));
  Serial.println(F("  t  L3b Countdown-only sleep"));
  Serial.println(F("  m  L3c Alarm1-only sleep"));
  Serial.println(F("  4  L4  measure: auto-sleep after arm delay (unplug USB OK)"));
  Serial.println(F("  a  clear cycle arm, stay powered"));
  Serial.println(F("  1  rerun L1"));
  Serial.println(F("  h  help"));
  Serial.println(F("Flash recovery: wake via DIN -> hold BOOT -> tap RESET"));
  Serial.println(F("--------------------------"));
}

/*
 * 安全窗：仅循环模式（arm=0xA5）在自动再睡前调用。
 * 返回 true=可以继续进 L2；false=用户已中止。
 */
static bool waitSafeWindow(void)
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
  return true; /* 窗口结束，允许再睡 */
}

static void handleSerialCommand(void)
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

/* ========== Arduino 入口 ========== */

void setup()
{
  pinMode(BOOT_PIN, INPUT_PULLUP);

  Serial.begin(115200);
  uint32_t timeout = millis();
  while (!Serial && (millis() - timeout) < 3000) {
    delay(10);
  }

  /* 本板 RTC 在 Wire1(GPIO17/18)，不是默认 Wire(9/40) */
  Wire1.begin(SDA1, SCL1);
  Wire1.setClock(100000);

  uint32_t boot = 0;
  if (bootCountBump(boot)) {
    Serial.printf("\r\n========== BOOT #%lu ==========\r\n",
                  (unsigned long)boot);
  } else {
    Serial.println(F("\r\n========== BOOT =========="));
  }
  Serial.println(F("RAK3112_MAX31334 sleep gate test (L1~L4 + safe menu)"));
  Serial.printf("L1=%d AUTO=%d Timer=%us Alarm=%us L4arm=%us L4sleep=%us SAFE=%us\r\n",
                RUN_L1, L2_AUTO_IF_ARMED, (unsigned)L2_COUNTDOWN_SEC,
                (unsigned)L3_ALARM_DELAY_SEC, (unsigned)L4_ARM_DELAY_SEC,
                (unsigned)L4_SLEEP_SEC, (unsigned)SAFE_WINDOW_SEC);

  /* 上电若已按住 BOOT：直接禁止自动睡，方便进下载/调试 */
  if (bootPinHeld()) {
    if (rtcProbe()) {
      forceStayAwake("BOOT held at power-up");
    } else {
      Serial.println(F("[SAFE] BOOT held (RTC NACK; still skip auto-sleep)"));
    }
  }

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
    Serial.println(F("[INFO] idle: no auto-sleep. Send s/c/d/t/m/4 when needed."));
  }
#else
  Serial.println(F("[INFO] L2_AUTO_IF_ARMED=0; sleep only via serial cmds."));
  (void)arm;
#endif
}

void loop()
{
  /* 空闲时处理菜单；每 5s 打一次 RTC 时间证明仍清醒 */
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
