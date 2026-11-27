// =====================================================================
// keputusan.h — LAPISAN EDGE PROCESSING: aturan keselamatan
//
// Masukan : RingkasanSesi yang sudah berisi fitur + prediksi TinyML,
//           data pekerja (usia, jenis kelamin, DN istirahat)
// Keluaran: cvl, status (0 AMAN, 1 WASPADA, 2 TIDAK AMAN), alasan
//
// Keputusan akhir = tingkat TERTINGGI dari semua aturan yang berlaku.
// Jika seri, prioritas alasan: A (SpO2) > B (detak lambat) >
// C (istirahat) > D (beban kerja %CVL, termasuk cadangan D').
// Rujukan: WHO (2011), Kusumoto dkk. (2018), Page dkk. (2016),
//          Manuaba & Vanwonterghem (%CVL). Ringkasan aturan: README.md; uji seluruh baris tabel:
//          firmware/test/uji_keputusan.cpp.
// File ini TIDAK tahu apa pun soal Wi-Fi/Blynk/Sheets.
// =====================================================================
#pragma once
#include <math.h>
#include <string.h>
#include "fitur.h"

enum TingkatKeselamatan : uint8_t { AMAN = 0, WASPADA = 1, TIDAK_AMAN = 2 };

// Kode alasan; urutan di tabel = urutan baris tabel bagian 9
enum KodeAlasan : uint8_t {
  AL_SPO2_NORMAL, AL_SPO2_RENDAH, AL_SPO2_SANGAT_RENDAH,
  AL_BRADIKARDIA, AL_DETAK_BAWAH_NORMAL,
  AL_TAKIKARDIA_ISTIRAHAT, AL_KONDISI_ISTIRAHAT,
  AL_CVL_RINGAN, AL_CVL_PERBAIKAN, AL_CVL_SINGKAT, AL_CVL_SEGERA, AL_CVL_HENTIKAN,
  AL_ISI_DN,
  AL_TANPA_ATURAN,
  JUMLAH_ALASAN
};

struct TeksAlasan { const char* singkat; const char* lengkap; };   // singkat ≤ 21 karakter

static const TeksAlasan TABEL_ALASAN[JUMLAH_ALASAN] = {
  {"SpO2 normal",           "Saturasi oksigen normal"},
  {"SpO2 rendah",           "Saturasi oksigen rendah, pantau"},
  {"SpO2 sangat rendah",    "Saturasi oksigen sangat rendah"},
  {"Bradikardia",           "Detak jantung terlalu lambat"},
  {"Detak di bawah normal", "Detak jantung di bawah normal"},
  {"Takikardia istirahat",  "Detak cepat padahal aktivitas ringan"},
  {"Kondisi istirahat",     "Detak normal saat aktivitas ringan"},
  {"Beban kerja ringan",    "Tidak terjadi kelelahan"},
  {"Perlu perbaikan kerja", "Beban kerja perlu perbaikan"},
  {"Kerja waktu singkat",   "Hanya boleh bekerja dalam waktu singkat"},
  {"Perlu tindakan segera", "Perlu tindakan segera"},
  {"Hentikan aktivitas",    "Tidak diperbolehkan beraktivitas"},
  {"Isi DN istirahat",      "%CVL belum bisa dihitung, isi DN istirahat"},
  {"Kondisi normal",        "Tidak ada tanda bahaya"},
};

// Cari alasan singkat (OLED) dari alasan lengkap (yang disimpan di RingkasanSesi)
inline const char* alasanSingkatDari(const char* lengkap) {
  for (int i = 0; i < JUMLAH_ALASAN; i++)
    if (strcmp(TABEL_ALASAN[i].lengkap, lengkap) == 0) return TABEL_ALASAN[i].singkat;
  return "-";
}

// ---------- Kategori (bagian 13) ----------
inline const char* kategoriDetak(float bpm) {
  if (isnan(bpm)) return "--";
  if (bpm < 50) return "BRADIKARDIA";
  if (bpm < 60) return "RENDAH";
  if (bpm <= 100) return "NORMAL";
  return "TAKIKARDIA";
}
inline const char* kategoriSpo2(float spo2) {
  if (isnan(spo2)) return "--";
  if (spo2 >= 95) return "NORMAL";
  if (spo2 > 90) return "RENDAH";
  return "SANGAT RENDAH";
}

// ---------- %CVL (Manuaba & Vanwonterghem) ----------
// DN maks = 220 − usia (laki-laki) atau 200 − usia (perempuan).
// NAN jika DN istirahat belum diketahui atau hasil tidak masuk akal.
inline float hitungCvl(float dnKerja, float dnIstirahat, int usia, char jenisKelamin) {
  if (isnan(dnKerja) || dnIstirahat <= 0) return NAN;
  const float dnMaks = (jenisKelamin == 'P' || jenisKelamin == 'p') ? 200.0f - usia : 220.0f - usia;
  if (dnMaks <= dnIstirahat) return NAN;
  const float cvl = 100.0f * (dnKerja - dnIstirahat) / (dnMaks - dnIstirahat);
  if (cvl < 0 || cvl > 300) return NAN;
  return cvl;
}

struct HasilKeputusan {
  uint8_t tingkat;
  uint8_t alasan;    // KodeAlasan
};

// Inti aturan (bagian 9). prediksi: "ringan"/"sedang"/"berat".
inline HasilKeputusan putuskan(float bpm, float spo2, const char* prediksi, float cvl) {
  HasilKeputusan terbaik = {AMAN, AL_TANPA_ATURAN};
  bool ada = false;
  // Aturan dievaluasi berurutan A, B, C, D. Hanya diganti jika tingkat
  // LEBIH TINGGI, sehingga saat seri aturan yang lebih awal menang.
  auto usul = [&](uint8_t tingkat, uint8_t alasan) {
    if (!ada || tingkat > terbaik.tingkat) { terbaik = {tingkat, alasan}; ada = true; }
  };
  const bool ringan = strcmp(prediksi, "ringan") == 0;

  // A. SpO2 (WHO, 2011)
  if (!isnan(spo2)) {
    if (spo2 >= 95) usul(AMAN, AL_SPO2_NORMAL);
    else if (spo2 > 90) usul(WASPADA, AL_SPO2_RENDAH);
    else usul(TIDAK_AMAN, AL_SPO2_SANGAT_RENDAH);
  }
  // B. Detak lambat (Kusumoto dkk., 2018)
  if (!isnan(bpm)) {
    if (bpm < 50) usul(TIDAK_AMAN, AL_BRADIKARDIA);
    else if (bpm < 60) usul(WASPADA, AL_DETAK_BAWAH_NORMAL);
  }
  // C. Saat istirahat (prediksi ringan) — takikardia (Page dkk., 2016)
  if (ringan && !isnan(bpm)) {
    if (bpm > 100) usul(TIDAK_AMAN, AL_TAKIKARDIA_ISTIRAHAT);
    else if (bpm >= 60) usul(AMAN, AL_KONDISI_ISTIRAHAT);
  }
  // D. Beban kerja (%CVL tersedia)
  if (!isnan(cvl)) {
    if (cvl < 30) usul(AMAN, AL_CVL_RINGAN);
    else if (cvl < 60) usul(WASPADA, AL_CVL_PERBAIKAN);
    else if (cvl < 80) usul(TIDAK_AMAN, AL_CVL_SINGKAT);
    else if (cvl <= 100) usul(TIDAK_AMAN, AL_CVL_SEGERA);
    else usul(TIDAK_AMAN, AL_CVL_HENTIKAN);
  } else if (!ringan && !isnan(bpm) && bpm > 100) {
    // D'. Cadangan: bekerja (sedang/berat) tetapi %CVL tidak tersedia
    usul(WASPADA, AL_ISI_DN);
  }
  return terbaik;
}

// Isi cvl, status, alasan pada ringkasan sesi
inline uint8_t terapkanKeputusan(RingkasanSesi& r, float dnIstirahat, int usia, char jk) {
  r.cvl = hitungCvl(r.bpm, dnIstirahat, usia, jk);
  const HasilKeputusan k = putuskan(r.bpm, r.spo2, r.prediksi, r.cvl);
  r.status = k.tingkat;
  salinTeks(r.alasan, sizeof(r.alasan), TABEL_ALASAN[k.alasan].lengkap);
  return k.alasan;
}
