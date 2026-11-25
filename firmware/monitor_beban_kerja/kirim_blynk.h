// =====================================================================
// kirim_blynk.h — LAPISAN NETWORK: dashboard real-time Blynk IoT
//
// Aturan (bagian 10.5):
// * BLYNK_TEMPLATE_ID/NAME/AUTH_TOKEN dari config.h, di-#define SEBELUM
//   #include <BlynkSimpleEsp32.h> (config.h selalu di-include pertama).
// * TIDAK memakai Blynk.begin() (memblokir). Wi-Fi diurus jaringan.h,
//   di sini hanya Blynk.config().
// * Blynk.connect(3000) hanya saat tidak ada jari & Wi-Fi tersambung,
//   maksimal sekali per 30 detik.
// * Blynk.run() hanya dipanggil jika Blynk.connected(): di library 1.4.0,
//   run() memanggil connect() (memblokir) bila status CONNECTING.
// * Entri antrean lama dikirim dengan stempel waktu aslinya lewat
//   Blynk.beginGroup(ms)…endGroup() (tersedia di Blynk 1.4.0, BlynkApi.h).
// * Event "tidak_aman" lewat Blynk.logEvent() (tersedia di Blynk 1.4.0).
// Datastream: V0–V4 inti; V5–V9 tambahan jika BLYNK_DATASTREAM_LENGKAP 1.
// =====================================================================
#pragma once
#include <Arduino.h>
#include "fitur.h"
#include "keputusan.h"
#include "antrean.h"

#if BLYNK_AKTIF
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#endif

#ifndef BLYNK_DATASTREAM_LENGKAP
#define BLYNK_DATASTREAM_LENGKAP 0
#endif

static const char* WARNA_STATUS[] = {"#23C48E", "#ED9D00", "#D3435C"};   // hijau, kuning, merah

class KirimBlynk {
 public:
  void (*saatPilihPekerja)(int indeks) = nullptr;   // diisi .ino (widget Menu V6)

  void mulai() {
#if BLYNK_AKTIF
    if (strlen(BLYNK_SERVER) > 0) Blynk.config(BLYNK_AUTH_TOKEN, BLYNK_SERVER, 80);
    else Blynk.config(BLYNK_AUTH_TOKEN);
#endif
  }

  bool tersambung() const {
#if BLYNK_AKTIF
    return Blynk.connected();
#else
    return false;
#endif
  }

  // Tiap putaran loop
  void perbarui() {
#if BLYNK_AKTIF
    if (Blynk.connected()) Blynk.run();
#endif
  }

  // Coba sambung (MEMBLOKIR ≤ 3 dtk). true jika ada percobaan → FIFO sensor perlu dikosongkan.
  bool cobaSambung(bool wifiOk) {
#if BLYNK_AKTIF
    if (Blynk.connected() || !wifiOk) return false;
    const uint32_t t = millis();
    if (sudahCoba_ && t - tCoba_ < 30000) return false;
    sudahCoba_ = true; tCoba_ = t;
    const bool ok = Blynk.connect(3000);
    Serial.println(ok ? F("Blynk tersambung") : F("Blynk gagal tersambung (cek token/server)"));
    return true;
#else
    (void)wifiOk;
    return false;
#endif
  }

  // Nilai sementara tiap detik saat mengukur (cepat, boleh kapan saja)
  void kirimDetik(float bpm, float spo2, uint8_t detik) {
#if BLYNK_AKTIF
    if (!Blynk.connected()) return;
    if (!isnan(bpm)) Blynk.virtualWrite(V0, roundf(bpm * 10) / 10);
    if (!isnan(spo2)) Blynk.virtualWrite(V1, roundf(spo2 * 10) / 10);
#if BLYNK_DATASTREAM_LENGKAP
    char b[24];
    snprintf(b, sizeof(b), "Mengukur %u/15", (unsigned)detik);
    Blynk.virtualWrite(V5, b);
#else
    (void)detik;
#endif
#endif
  }

  // Pekerja dipilih lewat Serial → laporkan ke Menu V6 agar server ikut berubah.
  // Tanpa ini, syncVirtual(V6) saat tersambung ulang mengembalikan pilihan lama
  // di dashboard dan menimpa pilihan Serial (sesi bisa tercatat atas nama pekerja lain).
  void laporkanPekerja(int indeks) {
#if BLYNK_AKTIF && BLYNK_DATASTREAM_LENGKAP
    if (Blynk.connected()) { Blynk.virtualWrite(V6, indeks); pekerjaTertunda_ = -1; }
    else pekerjaTertunda_ = indeks;          // dikirim saat tersambung (lihat BLYNK_CONNECTED)
#else
    (void)indeks;
#endif
  }

  // Dipanggil BLYNK_CONNECTED: -1 jika tidak ada pilihan Serial yang belum terkirim
  int ambilPekerjaTertunda() { const int i = pekerjaTertunda_; pekerjaTertunda_ = -1; return i; }

  void kirimInfo(const char* teks) {
#if BLYNK_AKTIF && BLYNK_DATASTREAM_LENGKAP
    if (Blynk.connected()) Blynk.virtualWrite(V5, teks);
#else
    (void)teks;
#endif
  }

  // Kirim nilai akhir satu sesi (dipakai langsung saat sesi selesai & dari antrean)
  HasilKirim kirimSesi(const RingkasanSesi& r) {
#if BLYNK_AKTIF
    if (!Blynk.connected()) return KIRIM_TIDAK_SIAP;
    char beban[8];
    size_t i = 0;
    for (; i < sizeof(beban) - 1 && r.prediksi[i]; i++) beban[i] = (char)toupper(r.prediksi[i]);
    beban[i] = 0;
    const bool pakaiWaktu = r.waktuEpoch != 0;
    if (pakaiWaktu) Blynk.beginGroup((uint64_t)r.waktuEpoch * 1000ULL);
    Blynk.virtualWrite(V0, roundf(r.bpm * 10) / 10);
    if (!isnan(r.spo2)) Blynk.virtualWrite(V1, roundf(r.spo2 * 10) / 10);
    Blynk.virtualWrite(V2, teksStatus(r.status));
    Blynk.virtualWrite(V3, beban);
    if (!isnan(r.cvl)) Blynk.virtualWrite(V4, (int)lroundf(r.cvl));
#if BLYNK_DATASTREAM_LENGKAP
    char info[64];
    snprintf(info, sizeof(info), "%s · %s", beban, r.alasan);
    Blynk.virtualWrite(V5, info);
    Blynk.virtualWrite(V7, kategoriDetak(r.bpm));
    Blynk.virtualWrite(V8, kategoriSpo2(r.spo2));
    if (!isnan(r.pi)) Blynk.virtualWrite(V9, roundf(r.pi * 100) / 100);
#endif
    if (pakaiWaktu) Blynk.endGroup();
    Blynk.setProperty(V2, "color", WARNA_STATUS[r.status > 2 ? 2 : r.status]);
    if (r.status == TIDAK_AMAN) {
      char desk[160];
      if (isnan(r.spo2)) snprintf(desk, sizeof(desk), "%s: %s (BPM %.0f)", r.pekerja, r.alasan, r.bpm);
      else snprintf(desk, sizeof(desk), "%s: %s (BPM %.0f, SpO2 %.0f%%)", r.pekerja, r.alasan, r.bpm, r.spo2);
      Blynk.logEvent("tidak_aman", desk);   // satu event per sesi
    }
    return KIRIM_OK;
#else
    (void)r;
    return KIRIM_TIDAK_SIAP;
#endif
  }

 private:
  bool sudahCoba_ = false;
  uint32_t tCoba_ = 0;
  int pekerjaTertunda_ = -1;
};

KirimBlynk kirimBlynk;

#if BLYNK_AKTIF
BLYNK_CONNECTED() {
#if BLYNK_DATASTREAM_LENGKAP
  // Pilihan Serial yang belum terkirim lebih baru → kirim ke server.
  // Jika tidak ada, ambil pilihan terakhir dari dashboard.
  const int tertunda = kirimBlynk.ambilPekerjaTertunda();
  if (tertunda >= 0) Blynk.virtualWrite(V6, tertunda);
  else Blynk.syncVirtual(V6);
#endif
}

#if BLYNK_DATASTREAM_LENGKAP
BLYNK_WRITE(V6) {              // widget Menu "Pilih Pekerja" (0..N-1)
  if (kirimBlynk.saatPilihPekerja) kirimBlynk.saatPilihPekerja(param.asInt());
}
#endif
#endif
