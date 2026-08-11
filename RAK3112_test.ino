/**
 * @file RAK3112_test.ino
 * @brief MAX31334 + RAK3112 低功耗验证板测试固件（L1 / L2 + 防死循环菜单）
 *
 * 文档：README.md 、 docs/（hardware / firmware / test-plan / power-measurement / registers）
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
    Serial.println(F("[FAIL] 读 RTC_CONFIG1 失败"));
    return false;
  }

  Serial.printf("RTC_CONFIG1=0x%02X (EN_OSC=%u DIP=%u)\r\n",
                cfg1, (cfg1 & CFG1_EN_OSC) ? 1 : 0, (cfg1 & CFG1_DIP) ? 1 : 0);

  if ((cfg1 & CFG1_EN_OSC) == 0) {
    cfg1 |= CFG1_EN_OSC;
    if (!rtcWriteReg(REG_RTC_CONFIG1, cfg1)) {
      Serial.println(F("[FAIL] 写 EN_OSC=1 失败"));
      return false;
    }
    Serial.println(F("EN_OSC 原为0，已置1"));
    delay(1000); /* 规格书：起振通常 <1s */
  }
  return true;
}

static bool checkStatus(void)
{
  uint8_t st = 0;
  if (!rtcReadReg(REG_STATUS, st)) {
    Serial.println(F("[FAIL] 读 STATUS 失败"));
    return false;
  }

  Serial.printf("STATUS=0x%02X OSF=%u PFAIL=%u\r\n",
                st, (st & STATUS_OSF) ? 1 : 0, (st >> 5) & 0x01);

  if (st & STATUS_OSF) {
    Serial.println(F("[WARN] OSF=1 振荡器停振标志置位"));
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

  Serial.println(F("--- 写时间并读回 ---"));
  if (!rtcWriteTime(setTime)) {
    Serial.println(F("[FAIL] 写时间失败"));
    return false;
  }

  RtcTime got;
  if (!rtcReadTime(got)) {
    Serial.println(F("[FAIL] 写后读时间失败"));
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
    Serial.println(F("[FAIL] 读回不匹配"));
    return false;
  }

  Serial.println(F("[PASS] 写读回"));
  return true;
}

/* 连续采样秒寄存器，证明 32.768k 晶振在跑 */
static bool verifySecondsTick(void)
{
  Serial.println(F("--- 晶振走时检测 ---"));

  RtcTime t0;
  if (!rtcReadTime(t0)) {
    Serial.println(F("[FAIL] 走时前读时间失败"));
    return false;
  }
  printTime("t0    ", t0);

  uint8_t lastSec = t0.seconds;
  uint8_t advances = 0;

  for (uint8_t i = 0; i < TICK_SAMPLES; i++) {
    delay(TICK_POLL_MS);
    RtcTime t;
    if (!rtcReadTime(t)) {
      Serial.println(F("[FAIL] 走时中读时间失败"));
      return false;
    }
    printTime("poll  ", t);

    if (t.seconds != lastSec) {
      advances++;
      lastSec = t.seconds;
    }
  }

  if (advances == 0) {
    Serial.println(F("[FAIL] 秒未递增（查晶振/X1/X2）"));
    return false;
  }

  Serial.printf("[PASS] %u 秒内秒针前进 %u 次\r\n",
                (unsigned)TICK_SAMPLES, advances);
  return true;
}

static bool runL1(void)
{
  bool pass = true;

  Serial.println(F("========== L1 MAX31334 =========="));
  Serial.printf("Wire1 SDA=%u SCL=%u addr=0x%02X\r\n",
                (unsigned)SDA1, (unsigned)SCL1, MAX31334_ADDR);

  if (!rtcProbe()) {
    Serial.println(F("[FAIL] 0x68 无 ACK"));
    return false;
  }
  Serial.println(F("[PASS] I2C 探测 0x68"));

  if (!ensureOscillatorEnabled()) {
    return false;
  }
  if (!checkStatus()) {
    return false;
  }

  RtcTime now;
  if (!rtcReadTime(now)) {
    Serial.println(F("[FAIL] 初始读时间失败"));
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
  Serial.printf("RTC_CONFIG1<=0x%02X (DIP=1 上升沿, EN_OSC=1)\r\n", cfg1);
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

  Serial.printf("[INFO] 关断后请测 3V3：期望约 0 V\r\n");
  Serial.printf("[INFO] %s\r\n", hint);
  Serial.println(F("[INFO] 写 SLP=1（先 WAIT 再 SLEEP，PSW OFF）..."));
  Serial.flush();

  const uint8_t sleepCfg =
      (uint8_t)(SLP_SLP | SLP_WSTO_15_6MS | wakeBits);

  if (!rtcWriteReg(REG_SLEEP_CONFIG, sleepCfg)) {
    Serial.println(F("[FAIL] 写 SLEEP_CONFIG 失败"));
    return false;
  }

  Serial.printf("SLEEP_CONFIG<=0x%02X (wake=0x%02X test=0x%02X)\r\n",
                sleepCfg, wakeBits, testId);
  Serial.flush();

  delay(100);
  Serial.println(F("[FAIL] 写 SLP 后仍在运行 — PSW 未切断 VDD"));
  Serial.println(F("       请查 Q1/Q2、PSW-CONTROL、唤醒使能位"));
  return false;
}

static bool sleepPrepCommon(void)
{
  if (!rtcProbe()) {
    Serial.println(F("[FAIL] 0x68 无 ACK"));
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
    Serial.printf("RTC_CONFIG2=0x%02X SLST=%u (0=未睡)\r\n",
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

  Serial.printf("Alarm1 @ +%u s（时分秒匹配）\r\n", (unsigned)delaySec);
  return true;
}

/*
 * L2：DIN + Countdown 同时使能（综合门控冒烟）。
 */
static bool runL2(void)
{
  Serial.println(F("========== L2 电源门控 (DIN+Timer) =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  if (!cfgDinRisingWake()) {
    Serial.println(F("[FAIL] DIP/EN_OSC 配置失败"));
    return false;
  }
  if (!cfgCountdownSeconds(L2_COUNTDOWN_SEC)) {
    Serial.println(F("[FAIL] 倒计时配置失败"));
    return false;
  }

  char hint[96];
  snprintf(hint, sizeof(hint),
           "唤醒：等约 %u s，或按 K1(DIN 上升沿)",
           (unsigned)L2_COUNTDOWN_SEC);
  return enterPswSleep((uint8_t)(SLP_DWE | SLP_TWE), TEST_ID_L2, hint);
}

/* L3a：仅 DWE — 必须按 K1，定时器关闭 */
static bool runL3a_DinOnly(void)
{
  Serial.println(F("========== L3a 仅 DIN 唤醒 =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  (void)timerStop();
  if (!cfgDinRisingWake()) {
    Serial.println(F("[FAIL] DIP 配置失败"));
    return false;
  }

  return enterPswSleep(
      SLP_DWE, TEST_ID_L3A,
      "唤醒：只能按 K1（DIN 上升沿）。无定时，不按键则保持掉电");
}

/* L3b：仅 TWE — 不要按键干扰；不使能 DWE */
static bool runL3b_TimerOnly(void)
{
  Serial.println(F("========== L3b 仅 Countdown 唤醒 =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  /* 仍置 EN_OSC；DIN 极性无关紧要，因 DWE=0 */
  if (!ensureOscillatorEnabled()) {
    return false;
  }
  if (!cfgCountdownSeconds(L2_COUNTDOWN_SEC)) {
    Serial.println(F("[FAIL] 倒计时配置失败"));
    return false;
  }

  char hint[80];
  snprintf(hint, sizeof(hint),
           "唤醒：仅定时约 %u s（请勿依赖按键；DWE=0）",
           (unsigned)L2_COUNTDOWN_SEC);
  return enterPswSleep(SLP_TWE, TEST_ID_L3B, hint);
}

/* L3c：仅 A1WE — Alarm1 相对当前 +L3_ALARM_DELAY_SEC */
static bool runL3c_AlarmOnly(void)
{
  Serial.println(F("========== L3c 仅 Alarm1 唤醒 =========="));

  if (!sleepPrepCommon()) {
    return false;
  }
  (void)timerStop();
  if (!cfgAlarm1FromNow(L3_ALARM_DELAY_SEC)) {
    Serial.println(F("[FAIL] Alarm1 配置失败"));
    return false;
  }

  char hint[80];
  snprintf(hint, sizeof(hint),
           "唤醒：仅 Alarm1，约 %u s 后（DWE=0 TWE=0）",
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
  Serial.println(F("========== L4 真低功耗测流 =========="));
  Serial.println(F("推荐流程（先发指令，再自己动手）："));
  Serial.println(F("  A. 现已 USB 供电：先看电源计上的 I_active（清醒功耗）"));
  Serial.printf( "  B. 发完本命令后约 %u s 内：可拔 USB / 改接电源计到 P1\r\n",
                (unsigned)L4_ARM_DELAY_SEC);
  Serial.println(F("  C. 倒计时结束自动 SLP（无需再发串口）→ 看 I_sleep"));
  Serial.printf( "  D. 休眠约 %u s 后自动醒，或按 K1 提前醒\r\n",
                (unsigned)L4_SLEEP_SEC);
  Serial.println(F("注意：USB+AMS1117 下 I_sleep 仍含 LDO，只能看「掉电前后差值」；"));
  Serial.println(F("      要近 nA 真值须拔 USB，仅 P1/电源计供 VCC。"));
  Serial.println(F("倒计时期间发 'a' 可取消。"));
  Serial.flush();

  /* 倒计时：允许中途 'a' 取消；不依赖后续串口 */
  for (uint16_t left = L4_ARM_DELAY_SEC; left > 0; left--) {
    Serial.printf("[L4] %u s 后自动进睡...\r\n", (unsigned)left);
    Serial.flush();
    const uint32_t sliceEnd = millis() + 1000UL;
    while ((int32_t)(millis() - sliceEnd) < 0) {
      if (Serial.available()) {
        const int ch = Serial.read();
        if (ch == 'a' || ch == 'A') {
          Serial.println(F("[L4] 已取消"));
          return false;
        }
      }
      delay(20);
    }
  }

  Serial.println(F("[L4] 时间到 → 配置唤醒并写 SLP（此后可无串口）"));
  Serial.flush();

  if (!sleepPrepCommon()) {
    return false;
  }
  if (!cfgDinRisingWake()) {
    Serial.println(F("[FAIL] DIP 配置失败"));
    return false;
  }
  if (!cfgCountdownSeconds(L4_SLEEP_SEC)) {
    Serial.println(F("[FAIL] 长定时配置失败"));
    return false;
  }

  char hint[96];
  snprintf(hint, sizeof(hint),
           "已掉电测流：约 %u s 或按 K1 唤醒",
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
  Serial.printf("[INFO] 上次进睡测试: 0x%02X (%s)\r\n", id, testIdName(id));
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
  Serial.printf("[SAFE] 保持清醒（%s）\r\n", why);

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
  Serial.println(F("---------- 菜单 ----------"));
  Serial.println(F("  s  L2  单次休眠 (DIN+Timer)"));
  Serial.println(F("  c  L2  循环休眠 (武装；a/BOOT 退出)"));
  Serial.println(F("  d  L3a 仅 DIN 唤醒后休眠 (必须按 K1)"));
  Serial.println(F("  t  L3b 仅 Countdown 唤醒后休眠"));
  Serial.println(F("  m  L3c 仅 Alarm1 唤醒后休眠"));
  Serial.println(F("  4  L4  测流：发4后倒计时自动睡(可拔USB看表)"));
  Serial.println(F("  a  取消循环武装，保持上电"));
  Serial.println(F("  1  再跑一遍 L1"));
  Serial.println(F("  h  帮助"));
  Serial.println(F("烧录恢复: DIN上电 -> 按住BOOT -> 点RESET"));
  Serial.println(F("--------------------------"));
}

/*
 * 安全窗：仅循环模式（arm=0xA5）在自动再睡前调用。
 * 返回 true=可以继续进 L2；false=用户已中止。
 */
static bool waitSafeWindow(void)
{
  Serial.printf("[SAFE] %u 秒窗口：发 'a' 或按住 BOOT 可取消循环休眠\r\n",
                (unsigned)SAFE_WINDOW_SEC);
  Serial.flush();

  const uint32_t deadline = millis() + (SAFE_WINDOW_SEC * 1000UL);
  while ((int32_t)(millis() - deadline) < 0) {
    if (bootPinHeld()) {
      forceStayAwake("按住 BOOT");
      return false;
    }
    if (Serial.available()) {
      const int ch = Serial.read();
      if (ch == 'a' || ch == 'A' || ch == 'x' || ch == 'X') {
        forceStayAwake("串口中止");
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
        forceStayAwake("串口 a");
        break;
      case '1':
        (void)runL1();
        printMenu();
        break;
      case 's':
      case 'S':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L2] 单次休眠 (DIN+Timer)"));
        delay(300);
        (void)runL2();
        break;
      case 'c':
      case 'C':
        (void)cycleArmWrite(CYCLE_ARM_MAGIC);
        Serial.println(F("[L2] 已武装循环 — 每次唤醒后还会再睡"));
        Serial.println(F("     下次启动安全窗内发 'a' 或按住 BOOT 退出"));
        delay(300);
        (void)runL2();
        break;
      case 'd':
      case 'D':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L3a] 仅 DIN — 掉电后请按 K1"));
        delay(300);
        (void)runL3a_DinOnly();
        break;
      case 't':
      case 'T':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L3b] 仅 Countdown"));
        delay(300);
        (void)runL3b_TimerOnly();
        break;
      case 'm':
      case 'M':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L3c] 仅 Alarm1"));
        delay(300);
        (void)runL3c_AlarmOnly();
        break;
      case '4':
        (void)cycleArmWrite(0x00);
        Serial.println(F("[L4] 真测流流程"));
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
  Serial.println(F("RAK3112 + MAX31334 测试 (L1~L4 + 安全菜单)"));
  Serial.printf("L1=%d AUTO=%d Timer=%us Alarm=%us L4arm=%us L4sleep=%us SAFE=%us\r\n",
                RUN_L1, L2_AUTO_IF_ARMED, (unsigned)L2_COUNTDOWN_SEC,
                (unsigned)L3_ALARM_DELAY_SEC, (unsigned)L4_ARM_DELAY_SEC,
                (unsigned)L4_SLEEP_SEC, (unsigned)SAFE_WINDOW_SEC);

  /* 上电若已按住 BOOT：直接禁止自动睡，方便进下载/调试 */
  if (bootPinHeld()) {
    if (rtcProbe()) {
      forceStayAwake("上电按住 BOOT");
    } else {
      Serial.println(F("[SAFE] 按住 BOOT（RTC 无应答，仍跳过自动睡）"));
    }
  }

#if RUN_L1
  if (!runL1()) {
    Serial.println(F("[WARN] L1 失败；若总线恢复仍可用菜单"));
  }
#else
  if (!rtcProbe() || !ensureOscillatorEnabled()) {
    Serial.println(F("[WARN] RTC 未就绪"));
  }
#endif

  printLastTestId();

  uint8_t arm = 0;
  (void)cycleArmRead(arm);
  Serial.printf("[INFO] cycle_arm=0x%02X (%s)\r\n",
                arm, (arm == CYCLE_ARM_MAGIC) ? "已武装循环" : "空闲");

  printMenu();

#if L2_AUTO_IF_ARMED
  if (arm == CYCLE_ARM_MAGIC) {
    Serial.println(F("[INFO] 循环已武装 — 先安全窗，再 L2（或中止）"));
    if (waitSafeWindow()) {
      (void)runL2();
    }
  } else {
    Serial.println(F("[INFO] 空闲：不自动休眠。需要时发 s/c/d/t/m/4。"));
  }
#else
  Serial.println(F("[INFO] L2_AUTO_IF_ARMED=0；仅串口命令可休眠。"));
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
