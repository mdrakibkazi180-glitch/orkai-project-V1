#pragma once
#include <Arduino.h>

struct BadBLEDevice {
  String address;
  String name;
  int vulnerability; // 0=safe, 1=partial, 2=vulnerable
  String details;
};

class BadBLEAssessor {
public:
  vector<BadBLEDevice> assess(vector<BTDevice> &devices) {
    vector<BadBLEDevice> results;
    for (auto &dev : devices) {
      BadBLEDevice result;
      result.address = dev.address;
      result.name = dev.name;
      // Simple heuristic - in full implementation would check BLE services
      result.vulnerability = (dev.name.length() > 0 && dev.name != "Unknown") ? 1 : 0;
      result.details = result.vulnerability == 0 ? "Safe" : 
                       result.vulnerability == 1 ? "Partially exposed" : "Vulnerable";
      results.push_back(result);
    }
    return results;
  }
};