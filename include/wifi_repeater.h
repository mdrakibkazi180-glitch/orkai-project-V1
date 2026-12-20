#pragma once
#include <WiFi.h>

class WiFiRepeater {
private:
  String uplinkSSID = "";
  String apSSID = "ESP32C5_Repeater";
  String apPassword = "";

public:
  void begin() {
    WiFi.mode(WIFI_AP_STA);
  }

  bool setUplink(const char *ssid, const char *pass) {
    uplinkSSID = String(ssid);
    WiFi.begin(ssid, pass);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      attempts++;
    }
    return WiFi.status() == WL_CONNECTED;
  }

  bool startAP(const char *ssid, const char *pass) {
    apSSID = String(ssid);
    apPassword = String(pass);
    WiFi.softAP(ssid, pass);
    return true;
  }

  int getClientCount() { return WiFi.softAPgetStationNum(); }

  void update() {
    // Check connection and reconnect if needed
    if (WiFi.status() != WL_CONNECTED && !uplinkSSID.isEmpty()) {
      WiFi.begin(uplinkSSID.c_str(), "");
    }
  }

  String getUplinkSSID() { return uplinkSSID; }
  String getAPSSID() { return apSSID; }
};