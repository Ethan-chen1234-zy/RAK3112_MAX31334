/**
 * @file max31334.h
 * @brief MAX31334 驱动 API（声明）；实现见 max31334.cpp
 */

#ifndef MAX31334_H
#define MAX31334_H

#include <stddef.h>
#include <stdint.h>

#include "board_config.h"
#include "max31334_regs.h"

/* ---------- 总线 ---------- */
void max31334Begin(void);
bool rtcProbe(void);
bool rtcWriteReg(uint8_t reg, uint8_t value);
bool rtcReadReg(uint8_t reg, uint8_t &value);
bool rtcReadRegs(uint8_t reg, uint8_t *buf, size_t len);

/* ---------- 时历 / 状态 ---------- */
bool rtcReadTime(RtcTime &t);
bool rtcWriteTime(const RtcTime &t);
void printTime(const char *tag, const RtcTime &t);
bool ensureOscillatorEnabled(void);
bool checkStatus(void);

/* ---------- 用户 RAM ---------- */
bool bootCountBump(uint32_t &countOut);
bool cycleArmRead(uint8_t &arm);
bool cycleArmWrite(uint8_t arm);
void printLastTestId(void);

/* ---------- 休眠相关配置 ---------- */
bool cfgDinRisingWake(void);
bool cfgCountdownSeconds(uint16_t seconds);
bool timerStop(void);
bool cfgAlarm1FromNow(uint16_t delaySec);
bool sleepPrepCommon(void);
bool enterPswSleep(uint8_t wakeBits, uint8_t testId, const char *hint);
bool forceStayAwake(const char *why);

#endif /* MAX31334_H */
