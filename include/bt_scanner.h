#pragma once
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

struct BTDevice {
  String address;
  String name;
  int rssi;
  bool isBLE;
};

class BTScanner {
private:
  BLEScan *scan;
  vector<BTDevice> devices;

  class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  private:
    vector<BTDevice> *devList;
  public:
    ScanCallbacks(vector<BTDevice> *list) : devList(list) {}
    void onResult(BLEAdvertisedDevice device) override {
      BTDevice d;
      d.address = device.getAddress().toString().c_str();
      d.name = device.haveName() ? String(device.getName().c_str()) : "Unknown";
      d.rssi = device.getRSSI();
      d.isBLE = true;
      devList->push_back(d);
    }
  };

public:
  void begin() {
    BLEDevice::init("");
    scan = BLEDevice::getScan();
    scan->setActiveScan(true);
  }

  int scan(int duration_sec) {
    devices.clear();
    scan->setAdvertisedDeviceCallbacks(new ScanCallbacks(&devices));
    BLEScanResults *results = scan->start(duration_sec, false);
    return results->getCount();
  }

  const vector<BTDevice>& getDevices() { return devices; }
};