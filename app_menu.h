/**
 * @file app_menu.h
 * @brief 串口菜单 / 安全窗声明；实现见 app_menu.cpp
 */

#ifndef APP_MENU_H
#define APP_MENU_H

bool bootPinHeld(void);
void printMenu(void);
bool waitSafeWindow(void);
void handleSerialCommand(void);

#endif /* APP_MENU_H */
