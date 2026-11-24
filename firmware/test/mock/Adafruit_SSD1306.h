// Mock Adafruit_SSD1306: mencatat setiap teks yang digambar beserta posisi &
// ukurannya, sehingga uji bisa memastikan tidak ada teks yang keluar layar.
#pragma once
#include "Arduino.h"
#include "Wire.h"
#include <string>
#include <vector>

#define SSD1306_SWITCHCAPVCC 0x02
#define SSD1306_WHITE 1
#define SSD1306_BLACK 0

struct TeksTergambar { std::string s; int x, y, ukuran; };

class Adafruit_SSD1306 {
 public:
  Adafruit_SSD1306(int w, int h, TwoWire*, int, uint32_t = 400000, uint32_t = 100000) : w_(w), h_(h) {}
  bool begin(uint8_t, uint8_t, bool, bool) { return true; }
  void clearDisplay() { teks.clear(); }
  void display() { jumlahDisplay++; }
  void setTextWrap(bool) {}
  void setTextColor(int) {}
  void setTextSize(int s) { ukuran_ = s; }
  void setCursor(int x, int y) { x_ = x; y_ = y; }
  void print(const char* s) { teks.push_back({s, x_, y_, ukuran_}); x_ += (int)strlen(s) * 6 * ukuran_; }
  void drawFastHLine(int, int, int, int) {}
  void fillRect(int, int, int, int, int) {}
  void drawBitmap(int, int, const uint8_t*, int, int, int) {}
  int width() const { return w_; }
  int height() const { return h_; }

  std::vector<TeksTergambar> teks;
  int jumlahDisplay = 0;

 private:
  int w_, h_, x_ = 0, y_ = 0, ukuran_ = 1;
};
