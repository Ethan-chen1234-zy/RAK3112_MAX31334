/**
 * @file max31334_regs.h
 * @brief MAX31334 寄存器地址 / 位掩码 / 本板测试编译开关
 *
 * 对照规格书 Register Map & Register Details。
 * 时序宏可在本文件修改，或在包含前 #define 覆盖。
 * 文档：README.md 、 docs/
 */

#ifndef MAX31334_REGS_H
#define MAX31334_REGS_H

#include <stdint.h>

/* ========== 编译开关（改这里调时序）========== */
#ifndef RUN_L1
#define RUN_L1 1                 /* 1=上电跑完整 L1（含约5s走时） */
#endif
#ifndef L2_AUTO_IF_ARMED
#define L2_AUTO_IF_ARMED 1       /* 1=仅当 cycle_arm=0xA5 时安全窗后自动 L2 */
#endif
#ifndef L2_COUNTDOWN_SEC
#define L2_COUNTDOWN_SEC 15u     /* L2/L3b 休眠时长（秒），TFS=16Hz 时 INIT=秒*16 */
#endif
#ifndef L3_ALARM_DELAY_SEC
#define L3_ALARM_DELAY_SEC 20u   /* L3c Alarm1：相对当前时刻延迟秒数后唤醒 */
#endif
#ifndef L4_SLEEP_SEC
#define L4_SLEEP_SEC 120u        /* L4：进睡后 PSW OFF 保持时长（秒）；可按 K1 提前醒 */
#endif
#ifndef L4_ARM_DELAY_SEC
#define L4_ARM_DELAY_SEC 20u     /* L4：发 '4' 后倒计时秒数，再自动 SLP（期间可拔 USB/看表） */
#endif
#ifndef SAFE_WINDOW_SEC
#define SAFE_WINDOW_SEC 10u      /* 循环模式下，每次醒来可中止的安全窗（秒） */
#endif
#ifndef BOOT_PIN
#define BOOT_PIN 0               /* 板载 BOOT；按住可中止循环 / 进下载模式 */
#endif

/* ========== MAX31334 寄存器（规格书 Register Map / Register Details）========== */
static const uint8_t MAX31334_ADDR     = 0x68; /* I2C 7-bit 地址：1101000（写字节 0xD0） */

/* --- 状态 / 配置 / 定时 / 休眠 --- */
static const uint8_t REG_STATUS        = 0x00; /* STATUS：中断/状态标志
                                                *   bit7 PSDECT 供电来源(0=VCC,1=VBAT)
                                                *   bit6 OSF    振荡器停振
                                                *   bit5 PFAIL  主电掉电
                                                *   bit4 VBATLOW 备份电过低
                                                *   bit3 DIF    DIN 中断
                                                *   bit2 TIF    定时器中断
                                                *   bit1 A2F    闹钟2
                                                *   bit0 A1F    闹钟1 */
static const uint8_t REG_RTC_CONFIG1   = 0x03; /* RTC_CONFIG1：基础配置
                                                *   bit5:4 A1AC  闹钟1自动清除
                                                *   bit3   DIP   DIN 极性(0下降沿/1上升沿)
                                                *   bit1   I2C_TIMEOUT
                                                *   bit0   EN_OSC 晶振使能(进睡前须为1) */
static const uint8_t REG_RTC_CONFIG2   = 0x04; /* RTC_CONFIG2：休眠相关状态/配置
                                                *   bit7   SLST  只读：1=已在 SLEEP
                                                *   bit4   DSE   DIN 可作为“进睡”触发
                                                *   bit2   ENCLKO / bit1:0 CLKO_HZ 方波输出 */
static const uint8_t REG_TIMESTAMP_CFG = 0x05; /* TIMESTAMP_CONFIG：时间戳/当 RAM 用
                                                *   bit0 TSE=0 时 0x30..0x4F 可作用户 RAM
                                                *   bit1 TSR  脉冲可清空时间戳/RAM */
static const uint8_t REG_TIMER_CONFIG  = 0x06; /* TIMER_CONFIG：倒计时控制
                                                *   bit4   TE      1=启动倒数
                                                *   bit3   TPAUSE  暂停
                                                *   bit2   TRPT    到0自动重装
                                                *   bit1:0 TFS     频率 00=1024/01=256/10=64/11=16Hz */
static const uint8_t REG_SLEEP_CONFIG  = 0x07; /* SLEEP_CONFIG：电源门控核心
                                                *   bit7   SLP     写1进入 WAIT→SLEEP（须已开唤醒源）
                                                *   bit6:4 WSTO    WAIT 时长(0=跳过 … 7≈54.6ms)
                                                *   bit3   DWE     DIN 唤醒使能
                                                *   bit2   TWE     定时唤醒使能
                                                *   bit1   A2WE    闹钟2唤醒
                                                *   bit0   A1WE    闹钟1唤醒 */

/* --- 时历（BCD）--- */
static const uint8_t REG_SECONDS       = 0x09; /* SECONDS：秒（BCD） */
static const uint8_t REG_MINUTES       = 0x0A; /* MINUTES：分（BCD） */
static const uint8_t REG_HOURS         = 0x0B; /* HOURS：时（BCD；bit6=12/24小时制） */
static const uint8_t REG_DAY           = 0x0C; /* DAY：星期 1~7（用户自定义含义，须连续） */
static const uint8_t REG_DATE          = 0x0D; /* DATE：日（BCD） */
static const uint8_t REG_MONTH         = 0x0E; /* MONTH：月（BCD）；bit7=CENTURY */
static const uint8_t REG_YEAR          = 0x0F; /* YEAR：年（BCD，00~99） */

/* --- Alarm1（L3c；规格书 0x10~0x15 + Table 3）--- */
static const uint8_t REG_ALM1_SEC      = 0x10; /* A1M1 | 秒 BCD；A1M1=0 参与匹配 */
static const uint8_t REG_ALM1_MIN      = 0x11; /* A1M2 | 分 BCD */
static const uint8_t REG_ALM1_HRS      = 0x12; /* A1M3 | 时 BCD */
static const uint8_t REG_ALM1_DAY_DATE = 0x13; /* A1M4 | 日/星期 */
static const uint8_t REG_ALM1_MON      = 0x14; /* A1M5 | A1M6 | 月；A1M6 屏蔽年 */
static const uint8_t REG_ALM1_YEAR     = 0x15; /* 年 BCD */

/* --- 倒计时初值（16-bit，先高后低）--- */
static const uint8_t REG_TIMER_INIT2   = 0x1B; /* TIMER_INIT[15:8] 倒计时初值高字节 */
static const uint8_t REG_TIMER_INIT1   = 0x1C; /* TIMER_INIT[7:0]  倒计时初值低字节
                                                * 时长≈INIT/TFS；本固件 TFS=16Hz → INIT=秒*16 */

/* --- 用户 RAM（TSE=0；本工程自定义用途，非芯片固定功能）--- */
static const uint8_t REG_BOOT_CNT0     = 0x30; /* 冷启动计数小端起始（占 0x30~0x33 共4字节）
                                                * 放片外 RTC：MCU VDD 掉电后计数仍在 */
static const uint8_t REG_CYCLE_ARM     = 0x34; /* 循环休眠武装字节；=CYCLE_ARM_MAGIC 则醒来后还会再睡 */
static const uint8_t CYCLE_ARM_MAGIC   = 0xA5; /* 循环武装魔数（串口 'c' 写入，'a'/BOOT 清 0） */
static const uint8_t REG_LAST_TEST     = 0x35; /* 上次进睡测试代号，冷启动后打印以便确认唤醒路径 */

/* 写入 REG_LAST_TEST，便于唤醒后对照是哪次测试 */
static const uint8_t TEST_ID_NONE      = 0x00;
static const uint8_t TEST_ID_L2        = 0x20; /* L2：DIN+Timer */
static const uint8_t TEST_ID_L3A       = 0x3A; /* L3a：仅 DIN */
static const uint8_t TEST_ID_L3B       = 0x3B; /* L3b：仅 Timer */
static const uint8_t TEST_ID_L3C       = 0x3C; /* L3c：仅 Alarm1 */
static const uint8_t TEST_ID_L4        = 0x40; /* L4：P1 真测流进睡 */

/* --- STATUS / RTC_CONFIG1 位掩码 --- */
static const uint8_t STATUS_OSF        = (1u << 6); /* STATUS.OSF：振荡器停振 */
static const uint8_t CFG1_DIP          = (1u << 3); /* CONFIG1.DIP：1=DIN 上升沿触发 */
static const uint8_t CFG1_EN_OSC       = (1u << 0); /* CONFIG1.EN_OSC：晶振使能 */
static const uint8_t TS_CFG_TSE        = (1u << 0); /* TIMESTAMP_CONFIG.TSE：时间戳功能；0=当 RAM */

/* --- TIMER_CONFIG 位：TE | TPAUSE | TRPT | TFS[1:0] --- */
static const uint8_t TMR_TE            = (1u << 4); /* 启动倒计时 */
static const uint8_t TMR_TFS_16HZ      = 0x03;      /* TFS=0b11 → 16 Hz（规格书 decode） */

/* --- SLEEP_CONFIG 位：SLP | WSTO[2:0] | DWE | TWE | A2WE | A1WE --- */
static const uint8_t SLP_SLP           = (1u << 7); /* 写1请求进入休眠（电源门控） */
static const uint8_t SLP_DWE           = (1u << 3); /* 允许 DIN 从 SLEEP 唤醒 */
static const uint8_t SLP_TWE           = (1u << 2); /* 允许倒计时到0唤醒 */
static const uint8_t SLP_A2WE          = (1u << 1); /* 允许 Alarm2 唤醒 */
static const uint8_t SLP_A1WE          = (1u << 0); /* 允许 Alarm1 唤醒 */
static const uint8_t SLP_WSTO_15_6MS   = (2u << 4); /* WSTO=2 → WAIT≈15.6ms 再切 PSW OFF */

/* Alarm1 屏蔽位：写在各闹钟寄存器 bit7（ALM1_MON 的 A1M6 在 bit6） */
static const uint8_t A1M1              = (1u << 7); /* 屏蔽秒 */
static const uint8_t A1M2              = (1u << 7); /* 屏蔽分 */
static const uint8_t A1M3              = (1u << 7); /* 屏蔽时 */
static const uint8_t A1M4              = (1u << 7); /* 屏蔽日/星期 */
static const uint8_t A1M5              = (1u << 7); /* 屏蔽月（在 REG_ALM1_MON） */
static const uint8_t A1M6              = (1u << 6); /* 屏蔽年（在 REG_ALM1_MON） */

static const uint32_t TICK_POLL_MS     = 1000UL;    /* L1 走时：每秒读一次 */
static const uint8_t  TICK_SAMPLES     = 5;         /* L1 走时：连续采样 5 次 */

/** 时历缓存（从 0x09..0x0F 读出并转成二进制） */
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
