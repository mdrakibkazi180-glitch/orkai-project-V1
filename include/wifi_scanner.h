#pragma once
#include <WiFi.h>
#include <vector>

struct WiFiNetwork {
  String ssid;
  int rssi;
  int channel;
  uint8_t bssid[6];
  String encryption;
};

class WiFiScanner {
private:
  vector<WiFiNetwork> networks;

public:
  void begin() {
    WiFi.mode(WIFI_STA);
  }

  int scan() {
    networks.clear();
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) {
      WiFiNetwork net;
      net.ssid = WiFi.SSID(i);
      net.rssi = WiFi.RSSI(i);
      net.channel = WiFi.channel(i);
      memcpy(net.bssid, WiFi.BSSID(i), 6);
      int auth = WiFi.encryptionType(i);
      net.encryption = (auth == WIFI_AUTH_OPEN) ? "Open" : 
                       (auth == WIFI_AUTH_WEP) ? "WEP" :
                       (auth == WIFI_AUTH_WPA_PSK) ? "WPA" :
                       (auth == WIFI_AUTH_WPA2_PSK) ? "WPA2" :
                       (auth == WIFI_AUTH_WPA_WPA2_PSK) ? "WPA/WPA2" : "Other";
      networks.push_back(net);
    }
    return n;
  }

  const vector<WiFiNetwork>& getNetworks() { return networks; }

  bool connect(const char *ssid, const char *pass) {
    WiFi.begin(ssid, pass);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      attempts++;
    }
    return WiFi.status() == WL_CONNECTED;
  }

  void disconnect() { WiFi.disconnect(); }
};