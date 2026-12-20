#pragma once
#include <WiFi.h>

class MACChanger {
public:
  void setMAC(const char *mac) {
    uint8_t b[6];
    int len = strlen(mac);
    for (int i = 0; i < 6; i++) {
      char hex[3] = {mac[i*3], mac[i*3+1], '\0'};
      b[i] = strtoul(hex, NULL, 16);
    }
    esp_wifi_set_mac(WIFI_IF_STA, b);
  }

  String getMAC() {
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    char buf[18];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(buf);
  }

  void randomize() {
    uint8_t mac[6];
    esp_efuse_mac_get_default(mac);
    mac[0] = random(256);
    mac[1] = random(256);
    mac[2] = random(256);
    mac[3] = mac[3] & 0xBF; // locally administered
    mac[4] = random(256);
    mac[5] = random(256);
    esp_wifi_set_mac(WIFI_IF_STA, mac);
  }
};