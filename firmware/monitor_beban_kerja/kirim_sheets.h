// =====================================================================
// kirim_sheets.h — LAPISAN NETWORK: HTTPS POST JSON ke Google Apps Script
//
// * WiFiClientSecure + setInsecure() (sertifikat tidak diverifikasi —
//   batasan keamanan prototipe, sama seperti modul Bab 10.6).
// * Apps Script membalas POST dengan redirect 302; doPost SUDAH dijalankan
//   saat permintaan pertama diterima, jadi kode 200 ATAU 302 = berhasil.
// * Pencegahan duplikat ada di server (berdasarkan id) → kirim ulang aman.
// * MEMBLOKIR (TLS + redirect, timeout 8 dtk): hanya dipanggil lewat
//   antrean saat bolehJaringanBerat().
// * JSON = semua kolom lembar Data kecuali waktu_server, + kunci.
//   Angka NAN dikirim sebagai null.
// bangunJson() murni C++ → diuji g++ (firmware/test/uji_kirim_sheets.cpp).
// =====================================================================
#pragma once
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "fitur.h"
#include "antrean.h"
#include "klasifikasi.h"

#ifndef SHEETS_IKUTI_REDIRECT
#define SHEETS_IKUTI_REDIRECT 1   // 1: ikuti 302 secara manual (GET, koneksi baru) agar balasan terbaca; 0: cukup 302
#endif

namespace json {
// Tambahkan string JSON ber-escape ke buf; kembalikan posisi baru
inline size_t teks(char* buf, size_t pos, size_t ukuran, const char* s) {
  auto taruh = [&](char c) { if (pos + 1 < ukuran) buf[pos] = c; pos++; };
  taruh('"');
  for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
    if (*p == '"' || *p == '\\') { taruh('\\'); taruh((char)*p); }
    else if (*p < 0x20) {
      char u[8]; snprintf(u, sizeof(u), "\\u%04x", *p);
      for (char* q = u; *q; q++) taruh(*q);
    } else taruh((char)*p);
  }
  taruh('"');
  if (pos < ukuran) buf[pos] = 0; else if (ukuran) buf[ukuran - 1] = 0;
  return pos;
}
inline size_t mentah(char* buf, size_t pos, size_t ukuran, const char* s) {
  for (; *s; s++) { if (pos + 1 < ukuran) buf[pos] = *s; pos++; }
  if (pos < ukuran) buf[pos] = 0; else if (ukuran) buf[ukuran - 1] = 0;
  return pos;
}
inline size_t angka(char* buf, size_t pos, size_t ukuran, float v, int desimal) {
  char a[24];
  if (isnan(v) || isinf(v)) snprintf(a, sizeof(a), "null");
  else snprintf(a, sizeof(a), "%.*f", desimal, (double)v);
  return mentah(buf, pos, ukuran, a);
}
}  // namespace json

// Mengembalikan panjang JSON (bisa > ukuran jika buffer kurang)
inline size_t bangunJson(const RingkasanSesi& r, const char* kunci, char* buf, size_t ukuran) {
  size_t p = 0;
  char n[16];
  p = json::mentah(buf, p, ukuran, "{\"kunci\":");     p = json::teks(buf, p, ukuran, kunci);
  p = json::mentah(buf, p, ukuran, ",\"id\":");        p = json::teks(buf, p, ukuran, r.id);
  p = json::mentah(buf, p, ukuran, ",\"waktu_perangkat\":");
  if (r.waktuEpoch) { snprintf(n, sizeof(n), "%lu", (unsigned long)r.waktuEpoch); p = json::mentah(buf, p, ukuran, n); }
  else p = json::mentah(buf, p, ukuran, "null");
  p = json::mentah(buf, p, ukuran, ",\"pekerja\":");   p = json::teks(buf, p, ukuran, r.pekerja);
  p = json::mentah(buf, p, ukuran, ",\"label\":");     p = json::teks(buf, p, ukuran, r.label);
  p = json::mentah(buf, p, ukuran, ",\"bpm\":");       p = json::angka(buf, p, ukuran, r.bpm, 1);
  p = json::mentah(buf, p, ukuran, ",\"spo2\":");      p = json::angka(buf, p, ukuran, r.spo2, 1);
  p = json::mentah(buf, p, ukuran, ",\"bpm_sd\":");    p = json::angka(buf, p, ukuran, r.bpmSd, 2);
  p = json::mentah(buf, p, ukuran, ",\"delta_bpm\":"); p = json::angka(buf, p, ukuran, r.deltaBpm, 1);
  p = json::mentah(buf, p, ukuran, ",\"pi\":");        p = json::angka(buf, p, ukuran, r.pi, 2);
  snprintf(n, sizeof(n), ",\"n_valid\":%u", (unsigned)r.nValid);
  p = json::mentah(buf, p, ukuran, n);
  p = json::mentah(buf, p, ukuran, ",\"prediksi\":");  p = json::teks(buf, p, ukuran, r.prediksi);
  p = json::mentah(buf, p, ukuran, ",\"cvl\":");       p = json::angka(buf, p, ukuran, r.cvl, 1);
  snprintf(n, sizeof(n), ",\"status\":%u", (unsigned)r.status);
  p = json::mentah(buf, p, ukuran, n);
  p = json::mentah(buf, p, ukuran, ",\"alasan\":");    p = json::teks(buf, p, ukuran, r.alasan);
  p = json::mentah(buf, p, ukuran, ",\"versi_model\":"); p = json::teks(buf, p, ukuran, VERSI_MODEL);
  p = json::mentah(buf, p, ukuran, "}");
  return p;
}

// Arti balasan teks Apps Script (jika terbaca)
enum BalasanSheets : uint8_t {
  BALAS_TIDAK_TERBACA,   // tanpa isi (mis. 302 tanpa mengikuti redirect)
  BALAS_TERSIMPAN, BALAS_DUPLIKAT, BALAS_DITOLAK_KUNCI, BALAS_DITOLAK_DATA,
  BALAS_TIDAK_DIKENAL    // ada isi tetapi bukan balasan doPost (SIBUK, halaman galat Google)
};
inline BalasanSheets artikanBalasan(const char* s) {
  if (!s || !*s) return BALAS_TIDAK_TERBACA;
  if (!strncmp(s, "TERSIMPAN", 9)) return BALAS_TERSIMPAN;
  if (!strncmp(s, "DUPLIKAT", 8)) return BALAS_DUPLIKAT;
  if (!strncmp(s, "DITOLAK", 7)) return strstr(s, "kunci") ? BALAS_DITOLAK_KUNCI : BALAS_DITOLAK_DATA;
  return BALAS_TIDAK_DIKENAL;
}

// Keputusan berhasil/gagal dari kode HTTP + balasan (murni, diuji)
inline HasilKirim nilaiHasilSheets(int kodeHttp, BalasanSheets b) {
  if (b == BALAS_TERSIMPAN || b == BALAS_DUPLIKAT) return KIRIM_OK;
  if (b == BALAS_DITOLAK_DATA) return KIRIM_OK;       // data tidak valid: tidak akan pernah diterima
  if (b == BALAS_DITOLAK_KUNCI || b == BALAS_TIDAK_DIKENAL) return KIRIM_GAGAL;   // simpan, coba lagi
  return (kodeHttp == 200 || kodeHttp == 302) ? KIRIM_OK : KIRIM_GAGAL;
}

#ifdef ARDUINO
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

class KirimSheets {
 public:
  int kodeTerakhir = 0;
  uint32_t msTerakhir = 0;
  size_t byteJsonTerakhir = 0;
  char balasanTerakhir[48] = {0};

  HasilKirim kirim(const RingkasanSesi& r) {
#if SHEETS_AKTIF
    if (WiFi.status() != WL_CONNECTED) return KIRIM_TIDAK_SIAP;
    char json[480];
    byteJsonTerakhir = bangunJson(r, SHEETS_KUNCI, json, sizeof(json));
    if (byteJsonTerakhir >= sizeof(json)) { Serial.println(F("JSON terlalu panjang")); return KIRIM_OK; }
    const uint32_t t0 = millis();
    WiFiClientSecure klien;
    klien.setInsecure();
    klien.setTimeout(8);              // detik
    // Redirect DIIKUTI SECARA MANUAL (bukan oleh HTTPClient). Diuji di perangkat
    // 25 Nov 2026: dengan HTTPC_FORCE_FOLLOW_REDIRECTS, HTTPClient mengikuti 302
    // ke host lain (script.googleusercontent.com) memakai koneksi TLS lama ke
    // script.google.com → selalu HTTP 400, walau doPost sudah menyimpan baris.
    // Maka: POST tanpa redirect → baca header Location → tutup koneksi → GET
    // dengan koneksi baru untuk membaca balasan TERSIMPAN/DUPLIKAT/DITOLAK.
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(8000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    const char* headerDikumpulkan[] = {"Location"};
    http.collectHeaders(headerDikumpulkan, 1);
    if (!http.begin(klien, SHEETS_URL)) { kodeTerakhir = -100; return KIRIM_GAGAL; }
    http.addHeader("Content-Type", "application/json");
    kodeTerakhir = http.POST((uint8_t*)json, byteJsonTerakhir);
    balasanTerakhir[0] = 0;
    int kodeGet = 0;
    if (kodeTerakhir == 200) {
      String b = http.getString();
      salinTeks(balasanTerakhir, sizeof(balasanTerakhir), b.c_str());
      http.end();
    } else if (kodeTerakhir == 302 && SHEETS_IKUTI_REDIRECT) {
      String lokasi = http.header("Location");
      http.end();
      klien.stop();
      if (lokasi.length() > 0) {
        HTTPClient httpGet;
        httpGet.setConnectTimeout(8000);
        httpGet.setTimeout(8000);
        if (httpGet.begin(klien, lokasi)) {
          kodeGet = httpGet.GET();
          if (kodeGet == 200) {
            String b = httpGet.getString();
            salinTeks(balasanTerakhir, sizeof(balasanTerakhir), b.c_str());
          }
          httpGet.end();
        }
      }
    } else {
      http.end();
    }
    msTerakhir = millis() - t0;
    // Jika GET redirect gagal, balasan kosong → dinilai dari kode 302 (doPost sudah jalan).
    const BalasanSheets jenis = artikanBalasan(balasanTerakhir);
    const HasilKirim h = nilaiHasilSheets(kodeTerakhir, jenis);
    Serial.printf("Sheets %s: HTTP %d (GET %d), %lu ms, %u byte, balasan '%s' → %s\n", r.id, kodeTerakhir,
                  kodeGet, (unsigned long)msTerakhir, (unsigned)byteJsonTerakhir, balasanTerakhir,
                  h == KIRIM_OK ? "OK" : "GAGAL");
    if (jenis == BALAS_DITOLAK_DATA) Serial.println(F("PERINGATAN: data ditolak server, entri dibuang"));
    if (jenis == BALAS_DITOLAK_KUNCI) Serial.println(F("PERINGATAN: kunci rahasia salah (cek SHEETS_KUNCI & Script Properties)"));
    return h;
#else
    (void)r;
    return KIRIM_TIDAK_SIAP;
#endif
  }
};

KirimSheets kirimSheets;
#endif
