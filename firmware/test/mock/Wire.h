// Mock Wire.h: bus I2C tiruan (perangkat "ada" bisa diatur dari uji)
#pragma once
#include "Arduino.h"

class TwoWire {
 public:
  bool perangkatAda = true;
  void beginTransmission(uint8_t) {}
  size_t write(uint8_t) { return 1; }
  uint8_t endTransmission(bool = true) { return perangkatAda ? 0 : 2; }
  int requestFrom(int, int n) { return perangkatAda ? n : 0; }
  int read() { return 0; }
};

extern TwoWire Wire, Wire1;
