#pragma once
#include <Arduino.h>

#define BTN_UP 4
#define BTN_DOWN 5
#define BTN_ENTER 6

enum ButtonEvent { BTN_NONE, BTN_UP_PRESSED, BTN_DOWN_PRESSED, BTN_ENTER_PRESSED };

class ButtonController {
private:
  uint8_t lastUp, lastDown, lastEnter;
  unsigned long lastDebounce;
  const unsigned long debounceDelay = 50;

public:
  void begin() {
    pinMode(BTN_UP, INPUT_PULLUP);
    pinMode(BTN_DOWN, INPUT_PULLUP);
    pinMode(BTN_ENTER, INPUT_PULLUP);
    lastUp = lastDown = lastEnter = HIGH;
    lastDebounce = millis();
  }

  ButtonEvent update() {
    if (millis() - lastDebounce < debounceDelay) return BTN_NONE;
    
    bool up = digitalRead(BTN_UP);
    bool down = digitalRead(BTN_DOWN);
    bool enter = digitalRead(BTN_ENTER);
    ButtonEvent evt = BTN_NONE;

    if (up != lastUp && up == LOW) evt = BTN_UP_PRESSED;
    else if (down != lastDown && down == LOW) evt = BTN_DOWN_PRESSED;
    else if (enter != lastEnter && enter == LOW) evt = BTN_ENTER_PRESSED;

    if (up != lastUp || down != lastDown || enter != lastEnter) {
      lastDebounce = millis();
    }

    lastUp = up; lastDown = down; lastEnter = enter;
    return evt;
  }
};