#pragma once
#include <Arduino.h>
#include <U8g2lib.h>

class Display {
private:
  U8G2_SH1106_128X64_NONAME_F_HW_I2C *oled;
  String currentPage = "MAIN_MENU";
  int menuIndex = 0;
  const char *mainMenu[] = {
    "Wi-Fi Scanner", "WPS Pixie Dust", "Deauth Attack",
    "Evil Twin", "AP Generator", "MAC Config",
    "BT/BLE Scanner", "BadBLE Check", "Wi-Fi Repeater", "OTA Update",
    "Web Admin", "Settings"
  };
  int menuCount = 12;

public:
  void begin() {
    oled = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
    oled->begin();
    oled->setBusClock(400000);
    oled->clearBuffer();
    oled->setFont(u8g2_font_6x12_tf);
    oled->drawStr(0, 12, "ESP32-C5 Toolkit");
    oled->drawHLine(0, 14, 128);
    oled->sendBuffer();
  }

  void showMenu() {
    oled->clearBuffer();
    oled->drawStr(0, 12, "Main Menu");
    oled->drawHLine(0, 14, 128);
    
    int visibleStart = max(0, menuIndex - 2);
    for (int i = visibleStart; i < min(visibleStart + 5, menuCount); i++) {
      int y = 26 + (i - visibleStart) * 12;
      if (i == menuIndex) oled->drawStr(0, y, "> ");
      oled->drawStr(12, y, mainMenu[i]);
    }
    oled->sendBuffer();
  }

  void showStatus(const char *title, const char *msg) {
    oled->clearBuffer();
    oled->drawStr(0, 12, title);
    oled->drawHLine(0, 14, 128);
    oled->drawStr(0, 28, msg);
    oled->sendBuffer();
  }

  void showResults(const char *title, const char **items, int count) {
    oled->clearBuffer();
    oled->drawStr(0, 12, title);
    oled->drawHLine(0, 14, 128);
    int visible = min(count, 4);
    for (int i = 0; i < visible; i++) {
      oled->drawStr(0, 26 + i * 12, items[i]);
    }
    oled->sendBuffer();
  }

  void handleNavigation(ButtonEvent evt) {
    if (evt == BTN_UP_PRESSED) {
      menuIndex = (menuIndex - 1 + menuCount) % menuCount;
      showMenu();
    } else if (evt == BTN_DOWN_PRESSED) {
      menuIndex = (menuIndex + 1) % menuCount;
      showMenu();
    }
  }

  int getSelectedIndex() { return menuIndex; }
  String getSelectedName() { return String(mainMenu[menuIndex]); }
};