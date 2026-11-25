// =====================================================================
// riwayat_reset.h — DIAGNOSTIK: alasan ESP32 menyala ulang
//
// Ditambahkan 25 Nov 2026 setelah alat menyala ulang sendiri beberapa kali
// (boot 12 → 16) tanpa dicabut. Membuka Serial juga me-reset ESP32, jadi
// penyebab restart yang tidak terpantau baru bisa dibaca belakangan:
// setiap boot menyimpan esp_reset_reason() + nomor boot ke NVS (cincin 8
// entri), lalu ditampilkan saat boot dan lewat perintah Serial `info`.
// =====================================================================
#pragma once
#include <stdint.h>

// Nama singkat alasan reset (murni, bisa diuji di komputer)
inline const char* namaAlasanReset(int kode) {
  switch (kode) {
    case 1:  return "NYALA (power-on)";
    case 2:  return "PIN EN / tombol";
    case 3:  return "SOFTWARE (restart)";
    case 4:  return "PANIC (crash)";
    case 5:  return "WATCHDOG interupsi";
    case 6:  return "WATCHDOG task";
    case 7:  return "WATCHDOG lain";
    case 8:  return "BANGUN dari deep sleep";
    case 9:  return "BROWNOUT (tegangan turun)";
    case 10: return "SDIO";
    default: return "TIDAK DIKETAHUI";
  }
}

#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>

class RiwayatReset {
 public:
  static const int UKURAN = 8;
  struct Entri { uint32_t boot; uint8_t alasan; };

  void catat(uint32_t nomorBoot) {
    alasanKini_ = (int)esp_reset_reason();
    Preferences p;
    p.begin("mbkrst", false);
    size_t n = p.getBytes("cincin", cincin_, sizeof(cincin_));
    if (n != sizeof(cincin_)) memset(cincin_, 0, sizeof(cincin_));
    // geser: entri terbaru di indeks 0
    memmove(&cincin_[1], &cincin_[0], sizeof(Entri) * (UKURAN - 1));
    cincin_[0].boot = nomorBoot;
    cincin_[0].alasan = (uint8_t)alasanKini_;
    p.putBytes("cincin", cincin_, sizeof(cincin_));
    p.end();
  }

  int alasanKini() const { return alasanKini_; }

  void cetak() const {
    Serial.println(F("Riwayat reset (terbaru dulu):"));
    for (int i = 0; i < UKURAN; i++) {
      if (cincin_[i].boot == 0) break;
      Serial.printf("   boot %lu: %s\n", (unsigned long)cincin_[i].boot, namaAlasanReset(cincin_[i].alasan));
    }
  }

 private:
  Entri cincin_[UKURAN] = {};
  int alasanKini_ = 0;
};

RiwayatReset riwayatReset;
#endif
