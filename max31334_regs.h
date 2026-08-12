/**
 * @file max31334_regs.h
 * @brief MAX31334 寄存器地址 / 位掩码 / RtcTime（规格书 Register Map）
 */

#ifndef MAX31334_REGS_H
#define MAX31334_REGS_H

#include <stdint.h>

static const uint8_t MAX31334_ADDR = 0x68; /* I2C 7-bit：1101000 */

/* --- 状态 / 配置 / 定时 / 休眠 --- */
static const uint8_t REG_STATUS        = 0x00;
static const uint8_t REG_RTC_CONFIG1   = 0x03;
static const uint8_t REG_RTC_CONFIG2   = 0x04;
static const uint8_t REG_TIMESTAMP_CFG = 0x05;
static const uint8_t REG_TIMER_CONFIG  = 0x06;
static const uint8_t REG_SLEEP_CONFIG  = 0x07;

/* --- 时历（BCD）--- */
static const uint8_t REG_SECONDS = 0x09;
static const uint8_t REG_MINUTES = 0x0A;
static const uint8_t REG_HOURS   = 0x0B;
static const uint8_t REG_DAY     = 0x0C;
static const uint8_t REG_DATE    = 0x0D;
static const uint8_t REG_MONTH   = 0x0E;
static const uint8_t REG_YEAR    = 0x0F;

/* --- Alarm1（0x10~0x15 + Table 3）--- */
static const uint8_t REG_ALM1_SEC      = 0x10;
static const uint8_t REG_ALM1_MIN      = 0x11;
static const uint8_t REG_ALM1_HRS      = 0x12;
static const uint8_t REG_ALM1_DAY_DATE = 0x13;
static const uint8_t REG_ALM1_MON      = 0x14;
static const uint8_t REG_ALM1_YEAR     = 0x15;

/* --- 倒计时初值（16-bit，先高后低）--- */
static const uint8_t REG_TIMER_INIT2 = 0x1B;
static const uint8_t REG_TIMER_INIT1 = 0x1C;

/* --- 用户 RAM（TSE=0；本工程自定义）--- */
static const uint8_t REG_BOOT_CNT0   = 0x30; /* 冷启动计数 LE u32 */
static const uint8_t REG_CYCLE_ARM   = 0x34;
static const uint8_t CYCLE_ARM_MAGIC = 0xA5;
static const uint8_t REG_LAST_TEST   = 0x35;

static const uint8_t TEST_ID_NONE = 0x00;
static const uint8_t TEST_ID_L2   = 0x20;
static const uint8_t TEST_ID_L3A  = 0x3A;
static const uint8_t TEST_ID_L3B  = 0x3B;
static const uint8_t TEST_ID_L3C  = 0x3C;
static const uint8_t TEST_ID_L4   = 0x40;

/* --- 位掩码 --- */
static const uint8_t STATUS_OSF  = (1u << 6);
static const uint8_t CFG1_DIP    = (1u << 3);
static const uint8_t CFG1_EN_OSC = (1u << 0);
static const uint8_t TS_CFG_TSE  = (1u << 0);

static const uint8_t TMR_TE       = (1u << 4);
static const uint8_t TMR_TFS_16HZ = 0x03;

static const uint8_t SLP_SLP         = (1u << 7);
static const uint8_t SLP_DWE         = (1u << 3);
static const uint8_t SLP_TWE         = (1u << 2);
static const uint8_t SLP_A2WE        = (1u << 1);
static const uint8_t SLP_A1WE        = (1u << 0);
static const uint8_t SLP_WSTO_15_6MS = (2u << 4);

static const uint8_t A1M1 = (1u << 7);
static const uint8_t A1M2 = (1u << 7);
static const uint8_t A1M3 = (1u << 7);
static const uint8_t A1M4 = (1u << 7);
static const uint8_t A1M5 = (1u << 7);
static const uint8_t A1M6 = (1u << 6);

/** 时历（0x09..0x0F 读出并转二进制） */
struct RtcTime {
  uint8_t seconds;
  uint8_t minutes;
  uint8_t hours;
  uint8_t day;
  uint8_t date;
  uint8_t month;
  uint8_t year;
};

#endif /* MAX31334_REGS_H */
