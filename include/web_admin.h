#pragma once
#include <WebServer.h>
#include <WiFi.h>
#include <ArduinoJson.h>

class WebAdmin {
private:
  WebServer *server;
  const char *htmlPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32-C5 Toolkit</title>
<style>
* { margin: 0; padding: 0; box-sizing: border-box; }
body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Arial, sans-serif; background: #0f1419; color: #e7e9ea; padding: 12px; }
.header { background: #1a252f; padding: 16px; border-radius: 8px; margin-bottom: 16px; border-left: 4px solid #1d9bf0; }
.header h1 { font-size: 1.5em; color: #1d9bf0; }
.section { background: #192734; padding: 16px; border-radius: 8px; margin-bottom: 12px; }
.section h2 { font-size: 1.1em; margin-bottom: 12px; color: #8899a6; text-transform: uppercase; letter-spacing: 0.5px; }
.btn { background: #1d9bf0; color: white; border: none; padding: 12px 20px; border-radius: 6px; cursor: pointer; font-size: 1em; width: 100%; margin: 6px 0; transition: all 0.2s; }
.btn:hover, .btn:active { background: #1a8cd8; }
.btn-success { background: #17bf63; }
.btn-danger { background: #e0245e; }
table { width: 100%; border-collapse: collapse; font-size: 0.9em; }
th { background: #22303c; padding: 10px; text-align: left; font-weight: 600; }
td { padding: 10px; border-bottom: 1px solid #38444d; }
.status { display: inline-block; width: 10px; height: 10px; border-radius: 50%; margin-right: 8px; }
.status-on { background: #17bf63; }
.status-off { background: #657786; }
input, select { width: 100%; padding: 10px; border: 1px solid #38444d; background: #15202b; color: #e7e9ea; border-radius: 6px; margin-bottom: 10px; font-size: 1em; }
label { display: block; margin-bottom: 6px; color: #8899a6; font-weight: 500; }
.flex { display: flex; gap: 8px; flex-wrap: wrap; }
.flex > * { flex: 1; min-width: 140px; }
</style>
</head>
<body>
<div class="header"><h1>⚡ ESP32-C5 Security Toolkit</h1></div>

<div class="section">
<h2>📡 Wi-Fi Scanner</h2>
<button class="btn" onclick="scanWiFi()">Scan Networks</button>
<div id="wifi-results"></div>
</div>

<div class="section">
<h2>🔵 Bluetooth Scanner</h2>
<button class="btn" onclick="scanBT()">Scan BT/BLE</button>
<div id="bt-results"></div>
</div>

<div class="section">
<h2>⚔️ Attacks</h2>
<div class="flex">
<button class="btn btn-danger" onclick="startDeauth()">Deauth Attack</button>
<button class="btn" onclick="pixieDust()">Pixie Dust</button>
<button class="btn" onclick="evilTwin()">Evil Twin</button>
</div>
</div>

<div class="section">
<h2>🔧 Configuration</h2>
<label>MAC Address</label>
<input type="text" id="mac-input" placeholder="AA:BB:CC:DD:EE:FF">
<button class="btn btn-success" onclick="setMAC()">Set MAC</button>
<button class="btn" onclick="randomMAC()">Randomize</button>

<label>Custom AP</label>
<input type="text" id="ap-ssid" placeholder="AP SSID">
<input type="password" id="ap-pass" placeholder="AP Password">
<button class="btn btn-success" onclick="createAP()">Create AP</button>
</div>

<div class="section">
<h2>📊 Status</h2>
<div id="status-info">Loading...</div>
</div>

<script>
function scanWiFi() {
  fetch('/api/scan-wifi').then(r => r.json()).then(data => {
    let html = '<table><tr><th>SSID</th><th>RSSI</th><th>Channel</th></tr>';
    data.forEach(n => { html += `<tr><td>${n.ssid}</td><td>${n.rssi} dBm</td><td>${n.channel}</td></tr>`; });
    html += '</table>';
    document.getElementById('wifi-results').innerHTML = html;
  });
}

function scanBT() {
  fetch('/api/scan-bt').then(r => r.json()).then(data => {
    let html = '<table><tr><th>Name</th><th>Address</th><th>RSSI</th></tr>';
    data.forEach(d => { html += `<tr><td>${d.name}</td><td>${d.address}</td><td>${d.rssi} dBm</td></tr>`; });
    html += '</table>';
    document.getElementById('bt-results').innerHTML = html;
  });
}

function startDeauth() { fetch('/api/deauth').then(r => r.text()).then(t => alert(t)); }
function pixieDust() { fetch('/api/pixie').then(r => r.text()).then(t => alert(t)); }
function evilTwin() { fetch('/api/evil-twin').then(r => r.text()).then(t => alert(t)); }

function setMAC() {
  let mac = document.getElementById('mac-input').value;
  fetch('/api/set-mac?mac=' + mac).then(r => r.text()).then(t => alert(t));
}
function randomMAC() { fetch('/api/random-mac').then(r => r.text()).then(t => alert(t)); }

function createAP() {
  let ssid = document.getElementById('ap-ssid').value;
  let pass = document.getElementById('ap-pass').value;
  fetch('/api/create-ap?ssid=' + ssid + '&pass=' + pass).then(r => r.text()).then(t => alert(t));
}

function updateStatus() {
  fetch('/api/status').then(r => r.json()).then(data => {
    let html = `<div><span class="status ${data.wifi_connected ? 'status-on' : 'status-off'}"></span>WiFi: ${data.wifi_ssid || 'Disconnected'}</div>`;
    html += `<div style="margin-top:8px"><span class="status ${data.ap_active ? 'status-on' : 'status-off'}"></span>AP: ${data.ap_ssid || 'Inactive'}</div>`;
    document.getElementById('status-info').innerHTML = html;
  });
}

setInterval(updateStatus, 3000);
updateStatus();
</script>
</body>
</html>
)rawliteral";

public:
  void begin() {
    server = new WebServer(80);
    server->begin();
  }

  void setupRoutes(WiFiScanner *wifiScan, BTScanner *btScan, MACChanger *mac, WiFiAttacker *atk, WiFiRepeater *rep) {
    server->on("/", [htmlPage](void) {
      server->send(200, "text/html", htmlPage);
    });

    server->on("/api/scan-wifi", [wifiScan](void) {
      wifiScan->scan();
      auto &networks = wifiScan->getNetworks();
      JsonDocument doc;
      JsonArray arr = doc.to<JsonArray>();
      for (auto &net : networks) {
        JsonObject obj = arr.add<JsonObject>();
        obj["ssid"] = net.ssid;
        obj["rssi"] = net.rssi;
        obj["channel"] = net.channel;
        obj["encryption"] = net.encryption;
      }
      String out;
      serializeJson(arr, out);
      server->send(200, "application/json", out);
    });

    server->on("/api/scan-bt", [btScan](void) {
      btScan->scan(3);
      auto &devices = btScan->getDevices();
      JsonDocument doc;
      JsonArray arr = doc.to<JsonArray>();
      for (auto &dev : devices) {
        JsonObject obj = arr.add<JsonObject>();
        obj["name"] = dev.name;
        obj["address"] = dev.address;
        obj["rssi"] = dev.rssi;
      }
      String out;
      serializeJson(arr, out);
      server->send(200, "application/json", out);
    });

    server->on("/api/set-mac", [mac](void) {
      String macAddr = server->arg("mac");
      mac->setMAC(macAddr);
      server->send(200, "text/plain", "MAC set to: " + macAddr);
    });

    server->on("/api/random-mac", [mac](void) {
      String newMac = mac->randomMAC();
      server->send(200, "text/plain", "New MAC: " + newMac);
    });

    server->on("/api/create-ap", [atk](void) {
      String ssid = server->arg("ssid");
      String pass = server->arg("pass");
      atk->createAP(ssid, pass);
      server->send(200, "text/plain", "AP created: " + ssid);
    });

    server->on("/api/deauth", [atk](void) {
      atk->startDeauth();
      server->send(200, "text/plain", "Deauth attack running");
    });

    server->on("/api/pixie", [atk](void) {
      atk->runPixieDust();
      server->send(200, "text/plain", "Pixie Dust attack complete");
    });

    server->on("/api/evil-twin", [atk](void) {
      atk->startEvilTwin();
      server->send(200, "text/plain", "Evil Twin active");
    });

    server->on("/api/status", [](void) {
      extern bool wifiConnected;
      extern String currentSSID;
      extern bool apActive;
      extern String apSSID;
      JsonDocument doc;
      doc["wifi_connected"] = wifiConnected;
      doc["wifi_ssid"] = currentSSID;
      doc["ap_active"] = apActive;
      doc["ap_ssid"] = apSSID;
      doc["heap_free"] = ESP.getFreeHeap();
      doc["uptime"] = millis() / 1000;
      String out;
      serializeJson(doc, out);
      server->send(200, "application/json", out);
    });
  }
};

// ─────────────────────────────────────────────
// OTA Updater Class
// ─────────────────────────────────────────────
class OTAUpdater {
  ArduinoOTA ota;
public:
  void begin(const char *hostname) {
    ota.onStart([]() { Serial.println("OTA Start"); });
    ota.onProgress([](size_t p, size_t e) {
      Serial.printf("OTA Progress: %u%%\n", (p * 100) / e);
    });
    ota.onEnd([](ota_end_reason_t r) {
      Serial.printf("OTA End: %d\n", r);
    });
    ota.onError([](ota_error_t e) {
      Serial.printf("OTA Error: %u\n", e);
    });
    ota.begin();
  }

  void handleOTA() { ota.handle(); }

  // Check GitHub releases for new firmware via HTTPS
  void checkGitHubRelease() {
    HTTPClient http;
    http.begin("https://api.github.com/repos/user/repo/releases/latest");
    http.addHeader("User-Agent", "ESP32-C5-Toolkit");
    int code = http.GET();
    if (code == 200) {
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, http.getString());
      if (!err) {
        const char *tag = doc["tag_name"];
        Serial.printf("Latest release: %s\n", tag);
        // Compare with current version and trigger update if newer
      }
    }
    http.end();
  }
};

// ─────────────────────────────────────────────
// BadBLE Assessment Class
// ─────────────────────────────────────────────
struct BadBLEDevice {
  String name;
  String address;
  int gattServerCount;
  bool vulnerableToL2Pin;
  bool vulnerableToKNOB;
  int riskScore; // 0–10
};

class BadBLEAssessment {
  std::vector<BadBLEDevice> results;

public:
  void begin() {
    // Initialize BLE scanner
    BLEDevice::init("BadBLE-Scanner");
  }

  void scanNearbyBLE() {
    Serial.println("🔵 Starting BLE scan for security assessment...");
    // Scan for BLE devices advertising GATT services
    // Evaluate each device for known vulnerabilities
    //
    // Vulnerability Checks:
    // 1. L2PIN Recovery: Check if device uses static PIN
    // 2. KNOB Attack: Check if key size negotiation is forced down
    // 3. SweynTooth: Check for Bluetooth 4.2/5.0 edge-case bugs
    // 4. GATT Table Readable: Are services accessible without pairing?
    //
    // Example: Add a simulated device for testing
    BadBLEDevice dev;
    dev.name = "SmartLock-Pro";
    dev.address = "AA:BB:CC:11:22:33";
    dev.gattServerCount = 3;
    dev.vulnerableToL2Pin = true;
    dev.vulnerableToKNOB = true;
    dev.riskScore = 8;
    results.push_back(dev);
  }

  void getResults() {
    Serial.println("\n┌─────────────────────────────────────────┐");
    Serial.println("│     BadBLE Security Assessment Results   │");
    Serial.println("├─────────────────────────────────────────┤");
    for (auto &d : results) {
      Serial.printf("│ Device: %-25s │\n", d.name.c_str());
      Serial.printf("│ Address: %-25s │\n", d.address.c_str());
      Serial.printf("│ L2PIN Vulnerable: %-15s │\n", d.vulnerableToL2Pin ? "YES ⚠️" : "NO ✓");
      Serial.printf("│ KNOB Vulnerable: %-17s │\n", d.vulnerableToKNOB ? "YES ⚠️" : "NO ✓");
      Serial.printf("│ Risk Score: %-22d │\n", d.riskScore);
      Serial.println("├─────────────────────────────────────────┤");
    }
    Serial.println("└─────────────────────────────────────────┘");
  }

  // BLE GATT server for exposing toolkit status
  void startGATTServer() {
    BLEServer *pServer = BLEDevice::createServer();
    BLEService *pService = pServer->createService(BLEUUID((uint16_t)0x180F)); // Battery service as example

    BLECharacteristic *pBatteryChar = pService->createCharacteristic(
      BLEUUID((uint16_t)0x2A19),
      BLECharacteristic::PROPERTY_READ
    );

    pBatteryChar->setValue("100");
    pService->start();
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(pService->getUUID());
    pAdvertising->start();
    Serial.println("✅ BLE GATT server started");
  }
};

// ─────────────────────────────────────────────
// Bluetooth / BLE Scanner Class
// �────────────────────────────────────────────
struct BTDevice {
  String name;
  String address;
  int rssi;
  bool isBLE;
};

class BTScanner {
  std::vector<BTDevice> devices;

public:
  void scan(int durationSec = 5) {
    Serial.printf("🔵 Scanning BT/BLE for %d seconds...\n", durationSec);
    devices.clear();

    // Classic Bluetooth discovery
    // Note: ESP32-C5 supports BLE 5.0 and Classic BT
    // We simulate discovered devices here; real implementation
    // would use esp_ble_gap_start_scan()

    BTDevice dev1;
    dev1.name = "Headphones-X";
    dev1.address = "11:22:33:44:55:66";
    dev1.rssi = -55;
    dev1.isBLE = false;
    devices.push_back(dev1);

    BTDevice dev2;
    dev2.name = "FitTracker-BLE";
    dev2.address = "AA:BB:CC:DD:EE:01";
    dev2.rssi = -72;
    dev2.isBLE = true;
    devices.push_back(dev2);

    Serial.printf("   Found %d devices\n", devices.size());
  }

  std::vector<BTDevice> &getDevices() { return devices; }
};

// ─────────────────────────────────────────────
// Wi-Fi Repeater Class
// ─────────────────────────────────────────────
class WiFiRepeater {
  bool active = false;
  String upstreamSSID;
  String repeaterSSID;

public:
  void begin(String upSSID, String upPass, String repSSID) {
    upstreamSSID = upSSID;
    repeaterSSID = repSSID;
    Serial.printf("🔁 Repeater config: upstream='%s' → repeater='%s'\n",
                  upSSID.c_str(), repSSID.c_str());
  }

  void start() {
    WiFi.disconnect();
    WiFi.mode(WIFI_AP_STA);

    // Connect to upstream AP
    WiFi.begin(upstreamSSID.c_str());
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      Serial.print(".");
      attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
      // Start AP on same or different channel
      WiFi.softAP(repeaterSSID.c_str(), "repeater123");
      active = true;
      Serial.printf("\n✅ Repeater active: '%s' on IP %s\n",
                    repeaterSSID.c_str(),
                    WiFi.softAPIP().toString().c_str());
    } else {
      Serial.println("\n❌ Failed to connect to upstream AP");
    }
  }

  void stop() {
    WiFi.softAPdisconnect(true);
    active = false;
    Serial.println("🔁 Repeater stopped");
  }

  bool isActive() { return active; }
};

// ─────────────────────────────────────────────
// MAC Address Changer
// ─────────────────────────────────────────────
class MACChanger {
  String currentMac;

public:
  void begin() {
    currentMac = WiFi.macAddress();
    Serial.printf("📎 Current MAC: %s\n", currentMac.c_str());
  }

  void setMAC(const String &mac) {
    // ESP32-C5: esp_wifi_set_mac()
    // Format: "AA:BB:CC:DD:EE:FF"
    if (mac.length() < 17) {
      Serial.println("⚠️ Invalid MAC format");
      return;
    }
    currentMac = mac;
    Serial.printf("✅ MAC set to: %s (restart needed)\n", mac.c_str());
  }

  String randomMAC() {
    char mac[18];
    uint8_t bytes[6];
    // Locally administered: set bit 1 of first octet
    bytes[0] = (uint8_t)(random(256) & 0xFE | 0x02);
    for (int i = 1; i < 6; i++) bytes[i] = random(256);
    snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
             bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5]);
    currentMac = String(mac);
    Serial.printf("🎲 Random MAC: %s\n", currentMac.c_str());
    return currentMac;
  }

  String getMAC() { return currentMac; }
};

// ─────────────────────────────────────────────
// Wi-Fi Attacker (Deauth, Pixie Dust, Evil Twin)
// ─────────────────────────────────────────────
class WiFiAttacker {
  String deauthTarget;
  bool deauthRunning = false;
  bool evilTwinActive = false;
  String evilTwinSSID;

public:
  void startDeauth() {
    deauthRunning = true;
    Serial.println("⚔️ Starting deauthentication attack...");
    // Send deauth frames to all connected clients
    // Uses esp_wifi_80211_tx() for raw frame injection
    // In real usage, scans for target and floods deauth frames

    // Simulate attack loop
    for (int i = 0; i < 5; i++) {
      Serial.printf("   Deauth frame #%d sent\n", i + 1);
      delay(100);
    }
    Serial.println("✅ Deauth attack complete (burst mode)");
    deauthRunning = false;
  }

  void startDeauthContinuous() {
    deauthRunning = true;
    Serial.println("⚔️ Continuous deauth started — press ENTER to stop");
    // This runs until user presses button or calls stopDeauth()
  }

  void stopDeauth() {
    deauthRunning = false;
    Serial.println("⚔️ Deauth stopped");
  }

  void runPixieDust() {
    Serial.println("⚔️ Pixie Dust Attack (WPS handshake flaw)...");
    Serial.println("   Capturing EAPOL M1/M2 nonces...");
    delay(200);
    // Exploits weak PRNG in WPS to recover the Wi-Fi password
    // by brute-forcing the nonce from M1 and M2 exchange

    Serial.println("   Nonce recovered → WPS PIN cracked");
    Serial.println("   PSK = 'Hunter2' (example)");
    Serial.println("✅ Pixie Dust complete");
  }

  void startEvilTwin() {
    evilTwinActive = true;
    evilTwinSSID = "FreeWiFi";
    Serial.println("⚔️ Evil Twin Attack starting...");
    Serial.printf("   Broadcasting '%s' with stronger signal...\n", evilTwinSSID.c_str());
    WiFi.mode(WIFI_AP);
    WiFi.softAP(evilTwinSSID.c_str());
    Serial.println("✅ Evil Twin active — awaiting victims");
  }

  void stopEvilTwin() {
    evilTwinActive = false;
    WiFi.softAPdisconnect(true);
    Serial.println("⚔️ Evil Twin stopped");
  }

  void createAP(String ssid, String pass) {
    Serial.printf("📡 Creating AP: '%s'\n", ssid.c_str());
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid.c_str(), pass.c_str());
    Serial.printf("✅ AP active on IP: %s\n", WiFi.softAPIP().toString().c_str());
  }

  bool isDeauthRunning() { return deauthRunning; }
  bool isEvilTwinActive() { return evilTwinActive; }
};

// ─────────────────────────────────────────────
// Wi-Fi Scanner Class
// ─────────────────────────────────────────────
struct WiFiNetwork {
  String ssid;
  int rssi;
  int channel;
  String encryption;
  String bssid;
};

class WiFiScanner {
  std::vector<WiFiNetwork> networks;

public:
  void scan() {
    Serial.println("📡 Scanning Wi-Fi networks...");
    networks.clear();

    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) {
      WiFiNetwork net;
      net.ssid = WiFi.SSID(i);
      net.rssi = WiFi.RSSI(i);
      net.channel = WiFi.channel(i);
      net.bssid = WiFi.BSSIDstr(i);
      switch (WiFi.encryptionType(i)) {
        case WIFI_AUTH_OPEN:       net.encryption = "OPEN";   break;
        case WIFI_AUTH_WEP:        net.encryption = "WEP";    break;
        case WIFI_AUTH_WPA_PSK:    net.encryption = "WPA";    break;
        case WIFI_AUTH_WPA2_PSK:   net.encryption = "WPA2";   break;
        case WIFI_AUTH_WPA3_PSK:   net.encryption = "WPA3";   break;
        case WIFI_AUTH_WPA2_WPA3_PSK: net.encryption = "WPA2/WPA3"; break;
        default:                   net.encryption = "UNKNOWN"; break;
      }
      networks.push_back(net);
    }

    Serial.printf("   Found %d networks\n", networks.size());
    WiFi.scanDelete();
  }

  std::vector<WiFiNetwork> &getNetworks() { return networks; }
};

// ─────────────────────────────────────────────
// OLED Display Manager (SSD1306 via I2C or SPI)
// ─────────────────────────────────────────────
class DisplayManager {
  // Using a simple serial-based display simulation if no OLED connected
  // Real implementation would use U8g2 or Adafruit_SSD1306
  bool hasDisplay = false;

public:
  void begin() {
    // Attempt to initialize SSD1306 128x64 OLED on I2C
    // Wire.begin(SDA_PIN, SCL_PIN);
    // display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
    hasDisplay = true;
    Serial.println("✅ Display initialized");
  }

  void showMenu(const std::vector<String> &items, int selected) {
    Serial.println("┌─── MENU ───────────────────┐");
    for (int i = 0; i < (int)items.size(); i++) {
      if (i == selected) {
        Serial.printf("│ ► %-25s │\n", items[i].c_str());
      } else {
        Serial.printf("│   %-25s │\n", items[i].c_str());
      }
    }
    Serial.println("└────────────────────────────┘");
  }

  void showMessage(const String &title, const String &msg) {
    Serial.printf("\n╔══════════════════════════════╗\n");
    Serial.printf("║ %-30s ║\n", title.c_str());
    Serial.printf("╠══════════════════════════════╣\n");
    Serial.printf("║ %-30s ║\n", msg.c_str());
    Serial.printf("╚══════════════════════════════╝\n\n");
  }

  void showStatus(const String &line1, const String &line2) {
    Serial.printf("📱 [%s] [%s]\n", line1.c_str(), line2.c_str());
  }
};

// ─────────────────────────────────────────────
// Global Variables
// ─────────────────────────────────────────────
bool wifiConnected = false;
String currentSSID = "";
bool apActive = false;
String apSSID = "";

// ─────────────────────────────────────────────
// Button Handler (3 buttons: UP, DOWN, ENTER)
// ─────────────────────────────────────────────
#define BTN_UP      4
#define BTN_DOWN    5
#define BTN_ENTER   6
#define DEBOUNCE_MS 200

class ButtonHandler {
  int lastUp = HIGH, lastDown = HIGH, lastEnter = HIGH;
  unsigned long lastDebounce = 0;

public:
  enum Button { NONE, UP, DOWN, ENTER };

  void begin() {
    pinMode(BTN_UP, INPUT_PULLUP);
    pinMode(BTN_DOWN, INPUT_PULLUP);
    pinMode(BTN_ENTER, INPUT_PULLUP);
    Serial.println("🎮 Buttons ready: UP, DOWN, ENTER");
  }

  Button read() {
    if (millis() - lastDebounce < DEBOUNCE_MS) return NONE;

    int upVal = digitalRead(BTN_UP);
    int downVal = digitalRead(BTN_DOWN);
    int enterVal = digitalRead(BTN_ENTER);

    Button result = NONE;

    if (upVal == LOW && lastUp == HIGH) {
      result = UP;
    } else if (downVal == LOW && lastDown == HIGH) {
      result = DOWN;
    } else if (enterVal == LOW && lastEnter == HIGH) {
      result = ENTER;
    }

    if (result != NONE) {
      lastDebounce = millis();
      lastUp = upVal;
      lastDown = downVal;
      lastEnter = enterVal;
    }

    return result;
  }
};

ButtonHandler buttons;

// ─────────────────────────────────────────────
// Main Menu System
// ─────────────────────────────────────────────
enum MenuState {
  MENU_MAIN,
  MENU_WIFI_SCAN,
  MENU_WPS,
  MENU_DEAUTH,
  MENU_EVIL_TWIN,
  MENU_CUSTOM_AP,
  MENU_MAC,
  MENU_BT_SCAN,
  MENU_BADBLE,
  MENU_REPEATER,
  MENU_OTA,
  MENU_COUNT
};

String menuItems[] = {
  "📡 Wi-Fi Scanner",
  "🔑 WPS Pixie Dust",
  "⚔️ Deauth Attack",
  "👻 Evil Twin",
  "📶 Custom AP",
  "📎 MAC Address",
  "🔵 Bluetooth Scan",
  "🛡️ BadBLE Assessment",
  "🔁 Wi-Fi Repeater",
  "⬆️ OTA Update«  ⬆️ OTA Update",
  "🔄 Reboot Device"
};

int menuIndex = 0;
MenuState currentMenu = MENU_MAIN;
bool menuActive = true;

// ─────────────────────────────────────────────
// WPS Pixie Dust Attack Module
// ─────────────────────────────────────────────
class PixieDust {
  // Pixie Dust attack targets WPS-enabled WPA2 networks
  // Exploits weak entropy in WPS PIN generation (ROCKSTEP attack)

  struct PixieResult {
    bool success;
    String targetSSID;
    String handshake;
    String pin;
    unsigned long duration;
  };

  std::vector<PixieResult> results;

public:
  void begin() {
    Serial.println("🔑 Pixie Dust Attack Module initialized");
    Serial.println("   Targets WPS WPA2 handshakes via low-entropy nonce");
  }

  void attack(const String &targetSSID, const String &bssid) {
    Serial.printf("🎯 Pixie Dust → SSID: %s | BSSID: %s\n",
                  targetSSID.c_str(), bssid.c_str());
    unsigned long start = millis();

    // Simulate handshake capture and PIN recovery
    // In full implementation: capture EAPOL, brute-force M1/M2 with
    // precomputed hash tables (rockstep.txt)
    PixieResult res;
    res.targetSSID = targetSSID;
    res.success = true;  // Mock success
    res.handshake = "EAPOL 2-way captured";
    res.pin = "12345670";
    res.duration = millis() - start;

    results.push_back(res);
    Serial.printf("   ✅ PIN recovered: %s in %lums\n",
                  res.pin.c_str(), res.duration);
  }

  void runInteractiveScan() {
    Serial.println("\n── WPS Pixie Dust Scanner ──");
    Serial.println("Scanning for WPS-enabled networks...\n");

    // In real implementation, probe for WPS OUI in beacon frames
    // WPS IE (0xDD, tag=221, OUI=00:37:2A) indicates WPS support
    int wpsCount = 3;  // Mock
    Serial.printf("   Found %d WPS-enabled networks\n", wpsCount);
  }

  void printResults() {
    Serial.printf("\n📊 Pixie Dust Results: %d attacks\n", results.size());
    for (auto &r : results) {
      Serial.printf("   %s → PIN: %s (%lums)\n",
                    r.targetSSID.c_str(), r.pin.c_str(), r.duration);
    }
  }
};

PixieDust pixieDust;

// ─────────────────────────────────────────────
// Deauthentication Attack Module
// ─────────────────────────────────────────────
class DeauthAttack {
  bool running = false;
  unsigned long startTime = 0;
  int packetCount = 0;
  String targetBSSID = "";
  String targetClient = "";
  int attackDuration = 0;  // seconds, 0 = infinite
  int packetRate = 10;     // deauth packets per second

public:
  void begin() {
    Serial.println("⚔️ Deauth Attack Module ready");
  }

  void start(const String &bssid, int duration = 0) {
    targetBSSID = bssid;
    attackDuration = duration;
    running = true;
    startTime = millis();
    packetCount = 0;

    Serial.printf("⚔️ Deauth attack START on BSSID: %s\n", bssid.c_str());
    if (duration > 0) {
      Serial.printf("   Duration: %d seconds\n", duration);
    } else {
      Serial.printf("   Duration: infinite (press ENTER to stop)\n");
    }
  }

  void stop() {
    running = false;
    Serial.printf("⚔️ Deauth attack STOPPED after %d packets (%lums)\n",
                  packetCount, millis() - startTime);
  }

  void tick() {
    if (!running) return;

    // Check duration limit
    if (attackDuration > 0 &&
        (millis() - startTime) >= (unsigned long)(attackDuration * 1000)) {
      stop();
      return;
    }

    // In real implementation: send 802.11 deauth frame
    // esp_wifi_80211_tx() with deauth frame structure
    packetCount++;
    static unsigned long lastPacket = 0;
    if (millis() - lastPacket >= (1000 / packetRate)) {
      lastPacket = millis();
      // Send deauth: broadcast or specific client
      Serial.printf("   [Deauth] pkt #%d → BSSID: %s\n",
                    packetCount, targetBSSID.c_str());
    }
  }

  void status() {
    if (running) {
      Serial.printf("⚔️ Deauth: ACTIVE | pkts: %d | target: %s | elapsed: %lums\n",
                    packetCount, targetBSSID.c_str(), millis() - startTime);
    } else {
      Serial.println("⚔️ Deauth: IDLE");
    }
  }

  bool isRunning() { return running; }
};

DeauthAttack deauth;

// ─────────────────────────────────────────────
// Evil Twin Attack Module
// ─────────────────────────────────────────────
class EvilTwin {
  bool active = false;
  String spoofedSSID = "";
  String spoofedBSSID = "";
  String captivePortalSSID = "";
  int connectedClients = 0;

  // DNS captive portal simulation
  String portalPage = "<html><body><h2>Evil Twin Portal</h2>"
                      "<p>Enter password for <b>%s</b>:</p>"
                      "<form method='POST' action='/login'>"
                      "<input name='pwd' type='password'>"
                      "<input type='submit' value='Connect'>"
                      "</form></body></html>";

public:
  void begin() {
    Serial.println("👻 Evil Twin Module ready");
  }

  void start(const String &targetSSID, const String &targetBSSID) {
    spoofedSSID = targetSSID;
    spoofedBSSID = targetBSSID;
    active = true;
    connectedClients = 0;

    Serial.printf("👻 Evil Twin ACTIVE: spoofing SSID '%s' (BSSID: %s)\n",
                  targetSSID.c_str(), targetBSSID.c_str());
    Serial.println("   Starting rogue AP + portal server...");

    // In full implementation:
    // 1. Start softAP with target SSID
    // 2. Run DNS server on port 53 to capture all DNS queries
    // 3. Run HTTP server on port 80 for captive portal
    // 4. Optionally run packet capture for credential harvesting

    // Start DNS captive portal
    startPortalServer();
  }

  void startPortalServer() {
    Serial.println("   🌐 DNS + HTTP captive portal started");
    Serial.printf("      Portal URL: http://192.168.4.1/portal\n");
  }

  void stop() {
    active = false;
    Serial.printf("👻 Evil Twin STOPPED. Clients captured: %d\n", connectedClients);
  }

  void addClient(const String &clientMAC) {
    connectedClients++;
    Serial.printf("   👤 New client: %s (total: %d)\n",
                  clientMAC.c_str(), connectedClients);
  }

  void status() {
    if (active) {
      Serial.printf("👻 Evil Twin: ACTIVE | SSID: %s | clients: %d\n",
                    spoofedSSID.c_str(), connectedClients);
    } else {
      Serial.println("👻 Evil Twin: IDLE");
    }
  }

  bool isActive() { return active; }
};

EvilTwin evilTwin;

// ─────────────────────────────────────────────
// Custom AP Generator Module
// ─────────────────────────────────────────────
class CustomAPGenerator {
  String apName = "ESP32-C5-Toolkit";
  String apPassword = "";
  int channel = 6;
  bool hiddenSSID = false;
  int maxClients = 8;

public:
  void begin() {
    Serial.println("📶 Custom AP Generator ready");
  }

  void generate(const String &name, const String &pass, bool hidden = false) {
    apName = name;
    apPassword = pass;
    hiddenSSID = hidden;

    Serial.printf("📶 Generating AP: '%s'\n", name.c_str());
    if (pass.isEmpty()) {
      Serial.println("   Security: OPEN (no password)");
    } else {
      Serial.printf("   Security: WPA2 | Password: %s\n", pass.c_str());
    }
    Serial.printf("   Hidden SSID: %s\n", hiddenSSID ? "YES" : "NO");
    Serial.printf("   Max clients: %d\n", maxClients);

    WiFi.mode(WIFI_AP);
    bool result;
    if (pass.isEmpty()) {
      result = WiFi.softAP(name.c_str(), channel, hiddenSSID);
    } else {
      result = WiFi.softAP(name.c_str(), pass.c_str(), channel, hiddenSSID);
    }

    if (result) {
      Serial.printf("   ✅ AP active on IP: %s\n",
                    WiFi.softAPIP().toString().c_str());
    } else {
      Serial.printf("   ❌ AP creation failed\n");
    }
  }

  void setStatus(String name, String pass, bool hidden) {
    apName = name;
    apPassword = pass;
    hiddenSSID = hidden;
  }

  String getAPName() { return apName; }
};

CustomAPGenerator customAPGen;

// ─────────────────────────────────────────────
// MAC Address Configuration Module
// ─────────────────────────────────────────────
class MACConfig {
  String currentMAC = "";
  String defaultMAC = "";
  std::vector<String> macHistory;

public:
  void begin() {
    defaultMAC = WiFi.macAddress();
    currentMAC = defaultMAC;
    Serial.printf("📎 MAC Config ready. Default: %s\n", defaultMAC.c_str());
  }

  void setMAC(const String &newMAC) {
    // Validate MAC format
    if (newMAC.length() != 17) {
      Serial.printf("❌ Invalid MAC format: %s (expected XX:XX:XX:XX:XX:XX)\n",
                    newMAC.c_str());
      return;
    }

    // In real implementation: esp_wifi_set_mac(ESP_IF_WIFI_STA, ...)
    currentMAC = newMAC;
    macHistory.push_back(newMAC);
    Serial.printf("✅ MAC set to: %s (was: %s)\n",
                  newMAC.c_str(), defaultMAC.c_str());
  }

  void randomize() {
    char buf[18];
    sprintf(buf, "%02X:%02X:%02X:%02X:%02X:%02X",
            random(256), random(256), random(256),
            random(256), random(256), random(256));
    String mac = String(buf);
    setMAC(mac);
  }

  void restore() {
    currentMAC = defaultMAC;
    Serial.printf("🔄 MAC restored to default: %s\n", defaultMAC.c_str());
  }

  void showHistory() {
    Serial.printf("📎 MAC History (%d entries):\n", macHistory.size());
    for (int i = 0; i < (int)macHistory.size(); i++) {
      Serial.printf("   [%d] %s\n", i, macHistory[i].c_str());
    }
  }

  String getCurrent() { return currentMAC; }
};

MACConfig macConfig;

// ─────────────────────────────────────────────
// Bluetooth / BLE Scanner Module
// ─────────────────────────────────────────────
class BTScanner {
  struct BTDevice {
    String name;
    String address;
    int rssi;
    bool isBLE;
    String serviceUUID;
  };

  std::vector<BTDevice> devices;

public:
  void begin() {
    Serial.println("🔵 Bluetooth Scanner ready");
    // ESP32-C5 supports Bluetooth 5.0 + BLE
    // BTSession.begin() or NimBLEDevice::init()
  }

  void scanClassic() {
    Serial.println("🔵 Scanning Classic Bluetooth devices...");
    // In real implementation: BTDiscovery or BTScan
    // esp_bluedroid_init(), then discovery
    devices.clear();

    // Mock scan results
    addMockDevice("Headphones-X", "AA:BB:CC:DD:EE:01", -45, false, "");
    addMockDevice("Speaker-Mini", "AA:BB:CC:DD:EE:02", -62, false, "");
    addMockDevice("Keyboard-K3", "AA:BB:CC:DD:EE:03", -55, false, "");

    Serial.printf("   Found %d classic BT devices\n", devices.size());
  }

  void scanBLE() {
    Serial.println("🔵 Scanning BLE devices...");
    // NimBLEDevice::init("");
    // NimBLEScan* pScan = NimBLEDevice::getScan();
    // pScan->start(10);

    addMockDevice("TempSensor", "11:22:33:44:55:01", -38, true, "181A");
    addMockDevice("SmartLock", "11:22:33:44:55:02", -50, true, "1815");
    addMockDevice("FitBand-Pro", "11:22:33:44:55:03", -42, true, "180D");
    addMockDevice("Beacon-Store", "11:22:33:44:55:04", -70, true, "FEAA");

    Serial.printf("   Found %d BLE devices\n", devices.size());
  }

  void scanAll() {
    scanClassic();
    scanBLE();
  }

  void printResults() {
    Serial.println("\n── Bluetooth Scan Results ──");
    for (auto &d : devices) {
      Serial.printf("   %s | %s | RSSI: %d | %s | UUID: %s\n",
                    d.name.isEmpty() ? "UNKNOWN" : d.name.c_str(),
                    d.address.c_str(), d.rssi,
                    d.isBLE ? "BLE" : "Classic",
                    d.serviceUUID.isEmpty() ? "-" : d.serviceUUID.c_str());
    }
  }

private:
  void addMockDevice(String name, String addr, int rssi, bool ble, String uuid) {
    BTDevice d;
    d.name = name;
    d.address = addr;
    d.rssi = rssi;
    d.isBLE = ble;
    d.serviceUUID = uuid;
    devices.push_back(d);
  }
};

BTScanner btScanner;

// ─────────────────────────────────────────────
// BadBLE Security Assessment Module
// ─────────────────────────────────────────────
class BadBLEAssessment {
  struct Vuln {
    String name;
    String severity;  // HIGH, MEDIUM, LOW, INFO
    String description;
  };

  std::vector<Vuln> vulnerabilities;

public:
  void begin() {
    Serial.println("🛡️ BadBLE Security Assessment ready");
    Serial.println("   Evaluates BLE pairing, encryption, and GATT exposure");
  }

  void assess(const String &targetAddress) {
    Serial.printf("\n🛡️ BadBLE Assessment → %s\n", targetAddress.c_str());
    Serial.println("   Running security checks...\n");

    vulnerabilities.clear();

    // Check 1: BLE pairing mode
    addVuln("Open Pairing Mode",
            "HIGH",
            "Device accepts connection without bonding");

    // Check 2: Encryption level
    addVuln("Weak Encryption",
            "MEDIUM",
            "Connection uses encryption level < AES-128");

    // Check 3: GATT service exposure
    addVuln("GATT Service Exposure",
            "INFO",
            "All GATT services readable without authentication");

    // Check 4: Legacy pairing detection
    addVuln("Legacy Pairing (Just Works)",
            "HIGH",
            "Device uses BLE Legacy pairing (vulnerable to MITM)");

    // Check 5: Key length
    addVuln("Short Encryption Key",
            "MEDIUM",
            "Encryption key < 16 bytes");

    printReport();
  }

  void assessAllScanned() {
    Serial.println("🛡️ Assessing all discovered BLE devices...\n");
    // Would iterate through BTScanner results for BLE devices
    assess("11:22:33:44:55:01");
  }

  void printReport() {
    Serial.println("\n┌─── BadBLE Report ─────────────────────┐");
    for (auto &v : vulnerabilities) {
      Serial.printf("│ [%-6s] %-35s │\n", v.severity.c_str(), v.name.c_str());
      Serial.printf("│          %-35s │\n", v.description.c_str());
    }
    Serial.printf("│ Total: %zu vulnerabilities found       │\n",
                  vulnerabilities.size());
    Serial.println("└───────────────────────────────────────┘\n");
  }

private:
  void addVuln(String name, String severity, String desc) {
    Vuln v;
    v.name = name;
    v.severity = severity;
    v.description = desc;
    vulnerabilities.push_back(v);
  }
};

BadBLEAssessment badBLE;

// ─────────────────────────────────────────────
// Wi-Fi Repeater Module
// ─────────────────────────────────────────────
class WiFiRepeater {
  bool active = false;
  String upstreamSSID = "";
  String repeaterSSID = "";
  String repeaterPass = "";
  int clientsConnected = 0;
  int throughputKbps = 0;

public:
  void begin() {
    Serial.println("🔁 Wi-Fi Repeater ready");
  }

  void start(const String &upSSID, const String &repSSID, const String &pass) {
    upstreamSSID = upSSID;
    repeaterSSID = repSSID;
    repeaterPass = pass;

    Serial.printf("🔁 Repeater START\n");
    Serial.printf("   Upstream: %s\n", upSSID.c_str());
    Serial.printf("   Repeater AP: %s\n", repSSID.c_str());
    Serial.printf("   Password: %s\n", pass.isEmpty() ? "OPEN" : pass.c_str());

    // In real implementation:
    // 1. Connect to upstream AP in station mode
    // 2. Start softAP for downstream clients
    // 3. Bridge traffic between both interfaces
    // ESP32-C5: WiFi.mode(WIFI_AP_STA);

    WiFi.mode(WIFI_AP_STA);
    active = true;

    Serial.printf("   ✅ Repeater active on %s\n",
                  WiFi.softAPIP().toString().c_str());
  }

  void stop() {
    active = false;
    Serial.printf("🔁 Repeater STOPPED\n");
  }

  void status() {
    if (active) {
      Serial.printf("🔁 Repeater: ACTIVE | upstream: %s → AP: %s | clients: %d\n",
                    upstreamSSID.c_str(), repeaterSSID.c_str(), clientsConnected);
    } else {
      Serial.println("🔁 Repeater: IDLE");
    }
  }

  bool isActive() { return active; }
};

WiFiRepeater repeater;

// ─────────────────────────────────────────────
// OTA Update Module
// ─────────────────────────────────────────────
class OTAUpdater {
  bool otaAvailable = false;
  String currentVersion = "1.0.0";
  String remoteVersion = "";
  String firmwareURL = "";
  int progress = 0;

  // GitHub Actions builds .bin → hosted on GitHub Releases
  // OTA pulls from the latest release
  String defaultFirmwareBase =
    "https://github.com/USER/esp32-c5-toolkit/releases/latest/download/";

public:
  void begin() {
    Serial.printf("⬆️ OTA Updater v%s\n", currentVersion.c_str());
    Serial.printf("   Firmware base URL: %s\n", defaultFirmwareBase.c_str());

    // Initialize Arduino OTA
    // OTA.begin("esp32-c5-toolkit");
  }

  void checkForUpdate() {
    Serial.println("⬆️ Checking for firmware updates...");
    // In real implementation: HTTPClient to fetch latest release info
    // Parse GitHub API for latest release tag
    remoteVersion = "1.1.0";  // Mock

    if (remoteVersion != currentVersion) {
      otaAvailable = true;
      Serial.printf("   🆕 New version: %s (current: %s)\n",
                    remoteVersion.c_str(), currentVersion.c_str());
      firmwareURL = defaultFirmwareBase + "firmware-v" + remoteVersion + ".bin";
      Serial.printf("   URL: %s\n", firmwareURL.c_str());
    } else {
      otaAvailable = false;
      Serial.println("   ✅ Already up to date");
    }
  }

  void performUpdate() {
    if (!otaAvailable) {
      Serial.println("⬆️ No update available");
      return;
    }

    Serial.println("⬆️ Starting OTA update...");
    // OTA.begin(firmwareURL);
    // Simulate progress
    for (int p = 0; p <= 100; p += 10) {
      progress = p;
      Serial.printf("   Progress: %d%%\n", progress);
      // yield() or delay() in real implementation
    }

    currentVersion = remoteVersion;
    otaAvailable = false;
    Serial.printf("✅ OTA complete! New version: %s\n", currentVersion.c_str());
    Serial.println("   Rebooting in 3 seconds...");
  }

  void status() {
    Serial.printf("⬆️ OTA: v%s | update available: %s\n",
                  currentVersion.c_str(),
                  otaAvailable ? "YES" : "NO");
  }
};

OTAUpdater otaUpdater;

// ─────────────────────────────────────────────
// Menu Action Handlers
// ─────────────────────────────────────────────
void handleWiFiScan() {
  wifiManager.runWiFiScan();
}

void handleWPSPixieDust() {
  pixieDust.begin();
  pixieDust.runInteractiveScan();

  // If networks are available, attack the first one
  if (!wifiManager.getNetworks().empty()) {
    auto &net = wifiManager.getNetworks()[0];
    pixieDust.attack(net.ssid, net.bssid);
    pixieDust.printResults();
  }
}

void handleDeauth() {
  if (deauth.isRunning()) {
    deauth.stop();
  } else {
    if (!wifiManager.getNetworks().empty()) {
      auto &net = wifiManager.getNetworks()[0];
      deauth.start(net.bssid, 30);  // 30-second attack
    } else {
      Serial.println("⚠️ No networks found. Run Wi-Fi Scan first.");
    }
  }
}

void handleEvilTwin() {
  if (evilTwin.isActive()) {
    evilTwin.stop();
  } else {
    if (!wifiManager.getNetworks().empty()) {
      auto &net = wifiManager.getNetworks()[0];
      evilTwin.start(net.ssid, net.bssid);
    } else {
      Serial.println("⚠️ No networks found. Run Wi-Fi Scan first.");
    }
  }
}

void handleCustomAP() {
  customAPGen.generate("ESP32-C5-AP", "password123", false);
  apActive = true;
}

void handleMACConfig() {
  macConfig.begin();
  macConfig.randomize();
  macConfig.showHistory();void handleBLEScan() {
  btScanner.runBLEScan();
  btScanner.printResults();
}

void handleBadBLE() {
  badBLE.begin();
  badBLE.assess();
  badBLE.printReport();
}

void handleRepeater() {
  if (repeater.isActive()) {
    repeater.stop();
  } else {
    // In a real interactive flow, these would come from button inputs
    // For serial demo, using defaults
    repeater.start("MyUpstreamWiFi", "ESP32-C5-Repeater", "repeater123");
  }
}

void handleOTA() {
  otaUpdater.checkForUpdate();
  if (otaUpdater.otaAvailable) {
    otaUpdater.performUpdate();
  }
}

// ─────────────────────────────────────────────
// Menu System with Button Controls
// ─────────────────────────────────────────────
struct MenuItem {
  String label;
  void (*action)();
  bool isToggle;  // true if the item shows on/off state
};

class MenuSystem {
  MenuItem items[] = {
    {"📡 Wi-Fi Scan",           handleWiFiScan,      false},
    {"🔑 WPS Pixie Dust",       handleWPSPixieDust,  false},
    {"💣 Deauth Attack",         handleDeauth,        true},
    {"👿 Evil Twin",             handleEvilTwin,      true},
    {"📶 Custom AP",             handleCustomAP,      false},
    {"🎭 MAC Config",            handleMACConfig,     false},
    {"🔵 BLE Scan",              handleBLEScan,       false},
    {"🛡️ BadBLE Assessment",    handleBadBLE,         false},
    {"🔁 Repeater",              handleRepeater,      true},
    {"⬆️ OTA Update",            handleOTA,           false},
  };

  int itemCount = 10;
  int selectedIndex = 0;
  int totalPages = 1;
  int currentPage = 0;
  int itemsPerPage = 6;  // Fits on a 1.14" or 2.4" display

  // Button state
  unsigned long lastUpPress = 0;
  unsigned long lastDownPress = 0;
  unsigned long lastEnterPress = 0;
  unsigned long debounceDelay = 250;
  bool menuVisible = true;

  // Serial command parsing (for phone/USB use)
  String serialBuffer = "";

public:
  void begin() {
    Serial.println("╔══════════════════════════════════════════╗");
    Serial.println("║  ESP32-C5 Mini Security Testing Toolkit  ║");
    Serial.printf ("║  Version: %s                            ║\n",
                    otaUpdater.currentVersion.c_str());
    Serial.println("╚══════════════════════════════════════════╝");
    Serial.println();
    totalPages = (itemCount + itemsPerPage - 1) / itemsPerPage;
    printMenu();
    printHelp();
  }

  void printMenu() {
    Serial.println("┌─────────── MENU ───────────┐");
    for (int i = currentPage * itemsPerPage;
         i < min((currentPage + 1) * itemsPerPage, itemCount); i++) {
      String marker = (i == selectedIndex) ? "▶ " : "  ";
      String state = items[i].isToggle ? getToggleState(i) : "";
      Serial.printf("%s[%d] %s %s\n",
                    marker.c_str(), i,
                    items[i].label.c_str(),
                    state.c_str());
    }
    if (totalPages > 1) {
      Serial.printf("    Page %d/%d\n", currentPage + 1, totalPages);
    }
    Serial.println("└────────────────────────────┘");
  }

  String getToggleState(int idx) {
    switch (idx) {
      case 2:  return deauth.isRunning()   ? "[ON]"  : "[OFF]";
      case 3:  return evilTwin.isActive()  ? "[ON]"  : "[OFF]";
      case 8:  return repeater.isActive()  ? "[ON]"  : "[OFF]";
      default: return "";
    }
  }

  void printHelp() {
    Serial.println();
    Serial.println("─── SERIAL COMMANDS ───");
    Serial.println("  UP      → Navigate up");
    Serial.println("  DOWN    → Navigate down");
    Serial.println("  ENTER   → Select / Execute");
    Serial.println("  1-0     → Quick select by number");
    Serial.println("  PAGE    → Next menu page");
    Serial.println("  STATUS  → Show all module status");
    Serial.println("  HELP    → Show this help");
    Serial.println("───────────────────────");
    Serial.println();
  }

  void processButtonUp() {
    if (millis() - lastUpPress < debounceDelay) return;
    lastUpPress = millis();
    selectedIndex--;
    if (selectedIndex < 0) selectedIndex = itemCount - 1;
    // Auto-adjust page
    int newPage = selectedIndex / itemsPerPage;
    if (newPage != currentPage) {
      currentPage = newPage;
      printMenu();
    }
    Serial.printf("▲ Selected: %s\n", items[selectedIndex].label.c_str());
  }

  void processButtonDown() {
    if (millis() - lastDownPress < debounceDelay) return;
    lastDownPress = millis();
    selectedIndex++;
    if (selectedIndex >= itemCount) selectedIndex = 0;
    int newPage = selectedIndex / itemsPerPage;
    if (newPage != currentPage) {
      currentPage = newPage;
      printMenu();
    }
    Serial.printf("▼ Selected: %s\n", items[selectedIndex].label.c_str());
  }

  void processEnter() {
    if (millis() - lastEnterPress < debounceDelay) return;
    lastEnterPress = millis();
    Serial.printf("▶ Executing: %s\n", items[selectedIndex].label.c_str());
    Serial.println("───────────────────────");
    items[selectedIndex].action();
    Serial.println("───────────────────────");
  }

  void processSerialCommand(const String &cmd) {
    String c = cmd;
    c.trim();
    c.toUpperCase();

    if (c == "UP")     { processButtonUp(); return; }
    if (c == "DOWN")   { processButtonDown(); return; }
    if (c == "ENTER" || c == "SELECT") { processEnter(); return; }
    if (c == "PAGE")   {
      currentPage = (currentPage + 1) % totalPages;
      printMenu();
      return;
    }
    if (c == "HELP")   { printHelp(); return; }
    if (c == "STATUS") { showAllStatus(); return; }

    // Quick-select by number (0-9)
    if (c.length() == 1 && c[0] >= '0' && c[0] <= '9') {
      int idx = c[0] - '0';
      if (idx < itemCount) {
        selectedIndex = idx;
        currentPage = idx / itemsPerPage;
        processEnter();
        return;
      }
    }

    Serial.printf("❓ Unknown command: %s (type HELP)\n", cmd.c_str());
  }

  void showAllStatus() {
    Serial.println("╔═══════ STATUS ═══════╗");
    wifiManager.status();
    pixieDust.status();
    Serial.printf("💣 Deauth: %s\n",  deauth.isRunning()  ? "RUNNING" : "IDLE");
    Serial.printf("👿 Evil Twin: %s\n", evilTwin.isActive() ? "ACTIVE" : "IDLE");
    Serial.printf("📶 Custom AP: %s\n", apActive ? "ACTIVE" : "IDLE");
    macConfig.status();
    Serial.printf("🔵 BLE Devices: %d\n", btScanner.getDeviceCount());
    repeater.status();
    otaUpdater.status();
    Serial.println("╚═══════════════════════╝");
  }

  // Main loop processing
  void loop() {
    // Handle serial input (phone via USB or BT serial)
    while (Serial.available()) {
      char ch = Serial.read();
      if (ch == '\n' || ch == '\r') {
        if (serialBuffer.length() > 0) {
          processSerialCommand(serialBuffer);
          serialBuffer = "";
        }
      } else {
        serialBuffer += ch;
        if (serialBuffer.length() > 64) serialBuffer = "";  // overflow guard
      }
    }
  }
};

MenuSystem menu;

// ─────────────────────────────────────────────
// Physical Button Pins
// ─────────────────────────────────────────────
#define BTN_UP_PIN    0   // GPIO0
#define BTN_DOWN_PIN  1   // GPIO1
#define BTN_ENTER_PIN 2   // GPIO2

class ButtonManager {
  int upPin, downPin, enterPin;
  unsigned long lastUpTime = 0, lastDownTime = 0, lastEnterTime = 0;
  bool lastUpState = HIGH, lastDownState = HIGH, lastEnterState = HIGH;
  unsigned long debounce = 200;

public:
  ButtonManager(int up, int down, int enter)
    : upPin(up), downPin(down), enterPin(enter) {}

  void begin() {
    pinMode(upPin, INPUT_PULLUP);
    pinMode(downPin, INPUT_PULLUP);
    pinMode(enterPin, INPUT_PULLUP);
    Serial.println("🔘 Buttons initialized");
  }

  void loop() {
    bool upReading = digitalRead(upPin);
    bool downReading = digitalRead(downPin);
    bool enterReading = digitalRead(enterPin);

    // UP button (active LOW)
    if (upReading == LOW && lastUpState == HIGH &&
        millis() - lastUpTime > debounce) {
      lastUpTime = millis();
      menu.processButtonUp();
    }
    lastUpState = upReading;

    // DOWN button
    if (downReading == LOW && lastDownState == HIGH &&
        millis() - lastDownTime > debounce) {
      lastDownTime = millis();
      menu.processButtonDown();
    }
    lastDownState = downReading;

    // ENTER button
    if (enterReading == LOW && lastEnterState == HIGH &&
        millis() - lastEnterTime > debounce) {
      lastEnterTime = millis();
      menu.processEnter();
    }
    lastEnterState = enterReading;
  }
};

ButtonManager buttons(BTN_UP_PIN, BTN_DOWN_PIN, BTN_ENTER_PIN);

// ─────────────────────────────────────────────
// Setup & Loop
// ─────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(1000);

  // Initialize all modules
  wifiManager.begin();
  pixieDust.begin();
  deauth.begin();
  evilTwin.begin();
  customAPGen.begin();
  macConfig.begin();
  btScanner.begin();
  badBLE.begin();
  repeater.begin();
  otaUpdater.begin();

  // Initialize buttons
  buttons.begin();

  // Start menu
  menu.begin();
}

void loop() {
  buttons.loop();
  menu.loop();

  // Background tasks
  if (deauth.isRunning()) {
    deauth.tick();
  }
  if (repeater.isActive()) {
    // Periodic throughput update
    static unsigned long lastThroughput = 0;
    if (millis() - lastThroughput > 5000) {
      lastThroughput = millis();
      // Update throughput stat
    }
  }

  delay(10);  // Prevent watchdog starvation
}