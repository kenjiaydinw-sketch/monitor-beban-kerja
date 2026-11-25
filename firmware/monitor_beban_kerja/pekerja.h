// =====================================================================
// pekerja.h — LAPISAN EDGE PROCESSING: data pekerja & DN istirahat
//
// * Daftar pekerja (kode, usia, jenis kelamin, DN istirahat awal) dari config.h
// * Pekerja aktif dan DN istirahat tiap pekerja disimpan di NVS (Preferences)
//   agar tidak hilang saat ESP32 dimatikan.
// * DN istirahat diperbarui otomatis jika sesi diprediksi "ringan" dan
//   BPM-nya lebih rendah dari nilai tersimpan (atau nilai tersimpan masih 0).
// * Nomor boot (untuk id sesi unik) juga disimpan di NVS.
// =====================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#ifdef ARDUINO
#include <Preferences.h>
#endif

struct Pekerja {
  char  kode[6];
  int   usia;
  char  jenisKelamin;   // 'L' / 'P'
  float dnIstirahatAwal;
};

static const Pekerja DAFTAR_PEKERJA_ALAT[] = DAFTAR_PEKERJA;
constexpr int JUMLAH_PEKERJA = sizeof(DAFTAR_PEKERJA_ALAT) / sizeof(DAFTAR_PEKERJA_ALAT[0]);

// Aturan pembaruan otomatis DN istirahat (murni, diuji g++)
// Batas bawah 50 = ambang bradikardia (aturan B): sesi bradikardia tidak boleh
// menjadi acuan. Penurunan > 20% sekaligus ditolak sebagai artefak (25 Nov 2026:
// galat setengah detak 42,7 BPM sempat menimpa DN istirahat 68,1).
inline bool perluPerbaruiDn(const char* prediksi, float bpm, float dnTersimpan) {
  if (strcmp(prediksi, "ringan") != 0) return false;
  if (isnan(bpm) || bpm < 50 || bpm > 100) return false;   // hanya nilai istirahat wajar
  if (dnTersimpan <= 0) return true;
  return bpm < dnTersimpan && bpm >= 0.8f * dnTersimpan;
}

class ManajerPekerja {
 public:
  void mulai() {
    for (int i = 0; i < JUMLAH_PEKERJA; i++) dn_[i] = DAFTAR_PEKERJA_ALAT[i].dnIstirahatAwal;
#ifdef ARDUINO
    prefs_.begin("mbk", false);
    aktif_ = prefs_.getUChar("aktif", 0);
    char kunci[8];
    for (int i = 0; i < JUMLAH_PEKERJA; i++) {
      kunciDn(kunci, i);
      dn_[i] = prefs_.getFloat(kunci, dn_[i]);
    }
    nomorBoot_ = prefs_.getULong("boot", 0) + 1;
    prefs_.putULong("boot", nomorBoot_);
#endif
    if (aktif_ >= JUMLAH_PEKERJA) aktif_ = 0;
  }

  int indeksAktif() const { return aktif_; }
  const Pekerja& aktif() const { return DAFTAR_PEKERJA_ALAT[aktif_]; }
  float dnIstirahat() const { return dn_[aktif_]; }
  uint32_t nomorBoot() const { return nomorBoot_; }

  bool pilih(int indeks) {
    if (indeks < 0 || indeks >= JUMLAH_PEKERJA) return false;
    aktif_ = (uint8_t)indeks;
#ifdef ARDUINO
    prefs_.putUChar("aktif", aktif_);
#endif
    return true;
  }

  // Cari indeks dari kode "P02" (tidak peka huruf besar/kecil). −1 jika tidak ada.
  static int cariKode(const char* kode) {
    for (int i = 0; i < JUMLAH_PEKERJA; i++) {
      const char* a = DAFTAR_PEKERJA_ALAT[i].kode; const char* b = kode;
      while (*a && *b && ((*a | 0x20) == (*b | 0x20))) { a++; b++; }
      if (*a == 0 && *b == 0) return i;
    }
    return -1;
  }

  void aturDnIstirahat(float dn) {
    dn_[aktif_] = dn;
#ifdef ARDUINO
    char kunci[8];
    kunciDn(kunci, aktif_);
    prefs_.putFloat(kunci, dn);
#endif
  }

  // Dipanggil setelah setiap sesi. true jika DN istirahat berubah.
  bool perbaruiOtomatis(const char* prediksi, float bpm) {
    if (!perluPerbaruiDn(prediksi, bpm, dn_[aktif_])) return false;
    aturDnIstirahat(roundf(bpm * 10) / 10);
    return true;
  }

 private:
  float dn_[JUMLAH_PEKERJA > 0 ? JUMLAH_PEKERJA : 1];
  uint8_t aktif_ = 0;
  uint32_t nomorBoot_ = 1;
#ifdef ARDUINO
  Preferences prefs_;
  static void kunciDn(char* k, int i) { k[0] = 'd'; k[1] = 'n'; k[2] = (char)('0' + i / 10); k[3] = (char)('0' + i % 10); k[4] = 0; }
#endif
};
