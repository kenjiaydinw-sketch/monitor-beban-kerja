// uji_keputusan.cpp — uji SELURUH baris tabel aturan bagian 9 + %CVL + kategori
#include "uji.h"
#include "../monitor_beban_kerja/keputusan.h"

struct Kasus {
  const char* nama;
  float bpm, spo2; const char* prediksi; float cvl;
  uint8_t tingkat; uint8_t alasan;
};

static void ujiTabel() {
  printf("-- Tabel aturan bagian 9 --\n");
  const Kasus k[] = {
    // A. SpO2 (prediksi ringan, BPM 75 → C memberi 0; A menang saat seri)
    {"A ≥95 normal",         75, 97,   "ringan", NAN, AMAN,       AL_SPO2_NORMAL},
    {"A 95 batas",           75, 95,   "ringan", NAN, AMAN,       AL_SPO2_NORMAL},
    {"A 94 rendah",          75, 94,   "ringan", NAN, WASPADA,    AL_SPO2_RENDAH},
    {"A 91 rendah",          75, 91,   "ringan", NAN, WASPADA,    AL_SPO2_RENDAH},
    {"A 90 sangat rendah",   75, 90,   "ringan", NAN, TIDAK_AMAN, AL_SPO2_SANGAT_RENDAH},
    {"A 85 sangat rendah",   75, 85,   "ringan", NAN, TIDAK_AMAN, AL_SPO2_SANGAT_RENDAH},
    // B. Detak lambat
    {"B <50 bradikardia",    45, 98,   "ringan", NAN, TIDAK_AMAN, AL_BRADIKARDIA},
    {"B 49.9",               49.9f, 98, "sedang", NAN, TIDAK_AMAN, AL_BRADIKARDIA},
    {"B 50 di bawah normal", 50, 98,   "ringan", NAN, WASPADA,    AL_DETAK_BAWAH_NORMAL},
    {"B 59",                 59, 98,   "ringan", NAN, WASPADA,    AL_DETAK_BAWAH_NORMAL},
    // C. Istirahat (prediksi ringan)
    {"C >100 takikardia",    110, 98,  "ringan", NAN, TIDAK_AMAN, AL_TAKIKARDIA_ISTIRAHAT},
    {"C 100 normal",         100, NAN, "ringan", NAN, AMAN,       AL_KONDISI_ISTIRAHAT},
    {"C 60 normal",          60, NAN,  "ringan", NAN, AMAN,       AL_KONDISI_ISTIRAHAT},
    {"C tidak berlaku saat sedang", 110, NAN, "sedang", 20, AMAN, AL_CVL_RINGAN},
    // D. %CVL (prediksi sedang, SpO2 NAN agar alasan D terlihat)
    {"D <30",                90, NAN,  "sedang", 29.9f, AMAN,       AL_CVL_RINGAN},
    {"D 30",                 90, NAN,  "sedang", 30,    WASPADA,    AL_CVL_PERBAIKAN},
    {"D 59.9",               90, NAN,  "berat",  59.9f, WASPADA,    AL_CVL_PERBAIKAN},
    {"D 60",                 120, NAN, "berat",  60,    TIDAK_AMAN, AL_CVL_SINGKAT},
    {"D 79.9",               120, NAN, "berat",  79.9f, TIDAK_AMAN, AL_CVL_SINGKAT},
    {"D 80",                 130, NAN, "berat",  80,    TIDAK_AMAN, AL_CVL_SEGERA},
    {"D 100",                130, NAN, "berat",  100,   TIDAK_AMAN, AL_CVL_SEGERA},
    {"D >100",               150, NAN, "berat",  100.5f, TIDAK_AMAN, AL_CVL_HENTIKAN},
    // D'. Cadangan
    {"D' sedang BPM>100 tanpa CVL", 120, NAN, "sedang", NAN, WASPADA, AL_ISI_DN},
    {"D' berat BPM 100 tanpa CVL",  100, NAN, "berat",  NAN, AMAN,    AL_TANPA_ATURAN},
    // Prioritas & tingkat tertinggi
    {"seri WASPADA: A > D",  90, 93,   "sedang", 40,  WASPADA,    AL_SPO2_RENDAH},
    {"seri TIDAK AMAN: A > B", 45, 88, "ringan", NAN, TIDAK_AMAN, AL_SPO2_SANGAT_RENDAH},
    {"seri TIDAK AMAN: B > C", 45, 98, "ringan", 120, TIDAK_AMAN, AL_BRADIKARDIA},
    {"seri TIDAK AMAN: C > D", 110, 98, "ringan", 65, TIDAK_AMAN, AL_TAKIKARDIA_ISTIRAHAT},
    {"tertinggi: D 2 > A 1", 130, 93,  "berat",  85,  TIDAK_AMAN, AL_CVL_SEGERA},
    {"tertinggi: B 1 > A 0", 55, 98,   "sedang", NAN, WASPADA,    AL_DETAK_BAWAH_NORMAL},
    {"semua AMAN → A",       80, 98,   "sedang", 10,  AMAN,       AL_SPO2_NORMAL},
  };
  for (const Kasus& c : k) {
    HasilKeputusan h = putuskan(c.bpm, c.spo2, c.prediksi, c.cvl);
    CEK(h.tingkat == c.tingkat && h.alasan == c.alasan, "%s: tingkat %d alasan %s (harap %d %s)",
        c.nama, h.tingkat, TABEL_ALASAN[h.alasan].singkat, c.tingkat, TABEL_ALASAN[c.alasan].singkat);
  }
  printf("   %zu kasus diuji\n", sizeof(k) / sizeof(k[0]));
}

static void ujiCvl() {
  printf("-- %%CVL --\n");
  // L usia 20: DN maks 200; istirahat 70; kerja 135 → 100*65/130 = 50
  CEK(fabsf(hitungCvl(135, 70, 20, 'L') - 50.0f) < 0.01f, "CVL laki-laki");
  // P usia 20: DN maks 180; istirahat 70; kerja 125 → 100*55/110 = 50
  CEK(fabsf(hitungCvl(125, 70, 20, 'P') - 50.0f) < 0.01f, "CVL perempuan");
  CEK(isnan(hitungCvl(120, 0, 20, 'L')), "DN istirahat 0 → NAN");
  CEK(isnan(hitungCvl(60, 70, 20, 'L')), "CVL negatif → NAN");
  CEK(isnan(hitungCvl(NAN, 70, 20, 'L')), "BPM NAN → NAN");
  CEK(isnan(hitungCvl(150, 200, 30, 'L')), "DN maks ≤ istirahat → NAN");
}

static void ujiKategori() {
  printf("-- Kategori & teks --\n");
  CEK_SAMA_STR(kategoriDetak(49.9f), "BRADIKARDIA");
  CEK_SAMA_STR(kategoriDetak(50), "RENDAH");
  CEK_SAMA_STR(kategoriDetak(60), "NORMAL");
  CEK_SAMA_STR(kategoriDetak(100), "NORMAL");
  CEK_SAMA_STR(kategoriDetak(100.1f), "TAKIKARDIA");
  CEK_SAMA_STR(kategoriSpo2(95), "NORMAL");
  CEK_SAMA_STR(kategoriSpo2(91), "RENDAH");
  CEK_SAMA_STR(kategoriSpo2(90), "SANGAT RENDAH");
  for (int i = 0; i < JUMLAH_ALASAN; i++) {
    CEK(strlen(TABEL_ALASAN[i].singkat) <= 21, "alasan singkat > 21: %s", TABEL_ALASAN[i].singkat);
    CEK(strlen(TABEL_ALASAN[i].lengkap) <= 47, "alasan lengkap > 47: %s", TABEL_ALASAN[i].lengkap);
    CEK_SAMA_STR(alasanSingkatDari(TABEL_ALASAN[i].lengkap), TABEL_ALASAN[i].singkat);
  }
}

static void ujiTerapkan() {
  printf("-- terapkanKeputusan --\n");
  RingkasanSesi r = {};
  r.bpm = 140; r.spo2 = 97; salinTeks(r.prediksi, sizeof(r.prediksi), "berat");
  terapkanKeputusan(r, 70, 20, 'L');   // CVL = 100*70/130 = 53.8 → WASPADA
  CEK(r.status == WASPADA, "status %d", r.status);
  CEK(fabsf(r.cvl - 53.846f) < 0.01f, "cvl %.2f", r.cvl);
  CEK_SAMA_STR(r.alasan, "Beban kerja perlu perbaikan");
}

int main() {
  ujiTabel();
  ujiCvl();
  ujiKategori();
  ujiTerapkan();
  return ringkasanUji("uji_keputusan");
}
