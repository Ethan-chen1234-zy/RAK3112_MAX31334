/**
 * @file test_levels.h
 * @brief L0~L4 测试入口声明；实现见 test_levels.cpp
 */

#ifndef TEST_LEVELS_H
#define TEST_LEVELS_H

bool runL0(void);
bool runL1(void);
bool runL2(void);
bool runL3a_DinOnly(void);
bool runL3b_TimerOnly(void);
bool runL3c_AlarmOnly(void);
bool runL4_Measure(void);

#endif /* TEST_LEVELS_H */
