// =====================================================================
// tampilan.h — LAPISAN PERCEPTION (keluaran): OLED SSD1306 128×64 di Wire1
//
// Font 6×8 piksel → maksimal 21 karakter per baris pada ukuran 1.
// Semua teks diuji otomatis (firmware/test/uji_tampilan.cpp) agar tidak
// keluar layar.
// Satu kali display() ≈ 90 ms di I2C 100 kHz, jadi layar hanya digambar
// ulang jika isinya berubah (maks 10 fps) atau sekali per detik.
// Pemulihan otomatis: jika OLED tidak menjawab, dicoba ulang tiap 2 detik.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

#ifdef FREKUENSI_I2C
#define FREKUENSI_I2C_OLED FREKUENSI_I2C
#else
#define FREKUENSI_I2C_OLED 100000UL
#endif

enum KeadaanAlat : uint8_t {
  K_MENUNGGU, K_PEMANASAN, K_MENGUKUR, K_INFERENSI, K_HASIL, K_GAGAL, K_SENSOR_PUTUS
};

// Semua data yang dibutuhkan layar. Diisi oleh kelas Monitor (.ino).
struct DataLayar {
  uint8_t keadaan;
  float   bpm, spo2;          // NAN → "--"
  uint8_t hitungMundur;       // pemanasan
  uint8_t detikUkur;          // 0..15
  char    pekerja[6];
  bool    wifiOk, blynkOk;
  uint8_t antrean;            // jumlah sesi di antrean
  char    beban[8];           // "RINGAN"/"SEDANG"/"BERAT"
  float   cvl;                // NAN → "--"
  char    alasan[22];         // alasan singkat ≤ 21 karakter
  uint8_t status;             // 0..2
  char    pesanBar[12];       // "" atau "TERKIRIM"/"DISIMPAN" (sementara)
  const char* katDetak;       // kategori sementara saat mengukur
  const char* katSpo2;
};

// Ikon hati 16×14
static const uint8_t IKON_HATI[] PROGMEM = {
  0x38, 0x38, 0x7C, 0x7C, 0xFE, 0xFE, 0xFF, 0xFE, 0xFF, 0xFE, 0xFF, 0xFE, 0x7F, 0xFC,
  0x3F, 0xF8, 0x1F, 0xF0, 0x0F, 0xE0, 0x07, 0xC0, 0x03, 0x80, 0x01, 0x00, 0x00, 0x00,
};

class Tampilan {
 public:
  static constexpr int LEBAR = 128, TINGGI = 64, MAKS_KARAKTER = 21;

  // Kecepatan I2C saat & sesudah transfer dipaksa 100 kHz (bagian 3)
  Tampilan() : oled_(LEBAR, TINGGI, &Wire1, -1, FREKUENSI_I2C_OLED, FREKUENSI_I2C_OLED) {}

  bool mulai(TwoWire& bus, uint8_t alamat) {
    bus_ = &bus; alamat_ = alamat;
    siap_ = oled_.begin(SSD1306_SWITCHCAPVCC, alamat_, true, false);
    if (siap_) { oled_.clearDisplay(); oled_.display(); }
    perluGambar_ = true;
    return siap_;
  }

  bool siap() const { return siap_; }

  void atur(const DataLayar& d) {
    if (memcmp(&d, &data_, sizeof(DataLayar)) != 0) { data_ = d; perluGambar_ = true; }
  }

  void perbarui() {
    const uint32_t t = millis();
    // Cek keberadaan OLED tiap 2 detik (pemulihan otomatis)
    if (t - tCek_ >= 2000) {
      tCek_ = t;
      bus_->beginTransmission(alamat_);
      const bool ada = bus_->endTransmission() == 0;
      if (!ada) siap_ = false;
      else if (!siap_) { siap_ = oled_.begin(SSD1306_SWITCHCAPVCC, alamat_, true, false); perluGambar_ = true; }
    }
    if (!siap_) return;
    const bool segarkan = t - tGambar_ >= 1000;
    if ((perluGambar_ && t - tGambar_ >= 100) || segarkan) {
      gambar(data_);
      oled_.display();
      tGambar_ = t;
      perluGambar_ = false;
    }
  }

  // Menggambar ke buffer (tanpa display()); publik agar bisa diuji
  void gambar(const DataLayar& d) {
    oled_.clearDisplay();
    oled_.setTextWrap(false);
    oled_.setTextColor(SSD1306_WHITE);
    char b[24];
    switch (d.keadaan) {
      case K_MENUNGGU:
        teksTengah("MONITOR BEBAN KERJA", 0);
        teksTengah("PEKERJA AGROINDUSTRI", 10);
        oled_.drawFastHLine(0, 20, LEBAR, SSD1306_WHITE);
        teksTengah("Letakkan jari Anda", 26);
        snprintf(b, sizeof(b), "Pekerja: %s", d.pekerja);
        teksTengah(b, 38);
        snprintf(b, sizeof(b), "WiFi:%s Blynk:%s Q:%u", d.wifiOk ? "OK" : "--",
                 d.blynkOk ? "OK" : "--", (unsigned)d.antrean);
        teksTengah(b, 55);
        break;
      case K_PEMANASAN:
        teksTengah("Tahan jari...", 8);
        teksTengah("Jangan bergerak", 22);
        snprintf(b, sizeof(b), "MULAI DALAM %u", (unsigned)d.hitungMundur);
        bar(b);
        break;
      case K_MENGUKUR:
        barisAtas(d);
        snprintf(b, sizeof(b), "Detak: %s", d.katDetak ? d.katDetak : "--");
        teks(b, 0, 31);
        snprintf(b, sizeof(b), "SpO2 : %s", d.katSpo2 ? d.katSpo2 : "--");
        teks(b, 0, 39);
        snprintf(b, sizeof(b), "MENGUKUR %u/15", (unsigned)d.detikUkur);
        bar(b);
        break;
      case K_INFERENSI:
      case K_HASIL:
        barisAtas(d);
        if (isnan(d.cvl)) snprintf(b, sizeof(b), "Beban:%s CVL:--", d.beban);
        else snprintf(b, sizeof(b), "Beban:%s CVL:%d%%", d.beban, (int)lroundf(d.cvl));
        teks(b, 0, 31);
        teks(d.alasan, 0, 39);
        if (d.pesanBar[0]) bar(d.pesanBar);
        else bar(d.status == 0 ? "AMAN" : (d.status == 1 ? "WASPADA" : "TIDAK AMAN"));
        break;
      case K_GAGAL:
        teksTengah("Sinyal kurang stabil", 10);
        teksTengah("Angkat & ulangi", 24);
        bar("GAGAL");
        break;
      case K_SENSOR_PUTUS:
      default:
        teksTengah("Sensor tidak terbaca", 10);
        teksTengah("Periksa kabel sensor", 24);
        bar("CEK KABEL");
        break;
    }
  }

#ifdef UJI_HOST
  Adafruit_SSD1306& oledUji() { return oled_; }
#endif

 private:
  Adafruit_SSD1306 oled_;
  TwoWire* bus_ = nullptr;
  uint8_t alamat_ = 0x3C;
  bool siap_ = false, perluGambar_ = true;
  uint32_t tGambar_ = 0, tCek_ = 0;
  DataLayar data_ = {};

  void teks(const char* s, int x, int y, uint8_t ukuran = 1) {
    oled_.setTextSize(ukuran);
    oled_.setCursor(x, y);
    oled_.print(s);
  }

  void teksTengah(const char* s, int y, uint8_t ukuran = 1) {
    const int lebar = (int)strlen(s) * 6 * ukuran;
    teks(s, lebar >= LEBAR ? 0 : (LEBAR - lebar) / 2, y, ukuran);
  }

  // Bar status di bawah (y 48–63), teks terbalik. Ukuran 2 jika muat.
  void bar(const char* s) {
    oled_.fillRect(0, 48, LEBAR, 16, SSD1306_WHITE);
    oled_.setTextColor(SSD1306_BLACK);
    const int n = (int)strlen(s);
    if (n * 12 <= LEBAR - 4) teksTengah(s, 48, 2);    // sel 16 px: y 48–63
    else teksTengah(s, 52, 1);
    oled_.setTextColor(SSD1306_WHITE);
  }

  // BPM besar | ikon hati + "BPM" | SpO2 besar | O₂ + "%" ; garis y = 29
  void barisAtas(const DataLayar& d) {
    char b[8];
    if (isnan(d.bpm)) snprintf(b, sizeof(b), "--");
    else snprintf(b, sizeof(b), "%d", (int)lroundf(d.bpm));
    teks(b, 0, 6, 2);
    oled_.drawBitmap(40, 3, IKON_HATI, 16, 14, SSD1306_WHITE);
    teks("BPM", 39, 20);
    if (isnan(d.spo2)) snprintf(b, sizeof(b), "--");
    else snprintf(b, sizeof(b), "%d", (int)lroundf(d.spo2));
    teks(b, 64, 6, 2);
    teks("O", 103, 3, 2);
    teks("2", 115, 12);
    teks("%", 106, 20);
    oled_.drawFastHLine(0, 29, LEBAR, SSD1306_WHITE);
  }
};
