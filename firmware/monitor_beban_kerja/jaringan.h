// =====================================================================
// jaringan.h — LAPISAN NETWORK: Wi-Fi tanpa memblokir + jam NTP
//
// * WiFi.begin() hanya memulai koneksi (tidak menunggu). Status dicek
//   dengan WiFi.status() yang cepat.
// * Percobaan sambung ulang manual & mulai NTP hanya saat tidak ada jari
//   (bolehBerat = monitor.bolehJaringanBerat()), maksimal tiap 30 detik.
// * Jam disimpan dalam epoch UTC; tampilan/Sheets memakai WIB (UTC+7).
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

class Jaringan {
 public:
  void mulai() {
    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    tCoba_ = millis();
  }

  void perbarui(bool bolehBerat) {
    const bool ok = WiFi.status() == WL_CONNECTED;
    if (ok != wifiOk_) {
      wifiOk_ = ok;
      if (ok) Serial.printf("Wi-Fi tersambung, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
      else Serial.println(F("Wi-Fi terputus"));
    }
    if (!bolehBerat) return;
    const uint32_t t = millis();
    if (ok && !ntpDimulai_) {
      configTime(0, 0, "pool.ntp.org", "time.google.com", "id.pool.ntp.org");   // berjalan di latar
      ntpDimulai_ = true;
    }
    if (!ok && t - tCoba_ >= 30000) {
      tCoba_ = t;
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
  }

  bool wifiOk() const { return wifiOk_; }
  static bool jamSiap() { return time(nullptr) > 1700000000; }
  // Epoch UTC detik; 0 jika jam belum tersinkron
  static uint32_t epoch() {
    const time_t t = time(nullptr);
    return t > 1700000000 ? (uint32_t)t : 0;
  }

 private:
  bool wifiOk_ = false, ntpDimulai_ = false;
  uint32_t tCoba_ = 0;
};
