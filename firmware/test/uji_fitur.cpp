// uji_fitur.cpp — uji ekstraksi fitur sesi, pekerja, format CSV & waktu
#include "uji.h"
#include "sinyal_tiruan.h"
#define DAFTAR_PEKERJA { {"P01", 21, 'L', 0}, {"P02", 22, 'P', 70}, {"P03", 20, 'L', 0} }
#include "../monitor_beban_kerja/fitur.h"
#include "../monitor_beban_kerja/pekerja.h"
#include "../monitor_beban_kerja/klasifikasi.h"

static HasilDetik hd(bool v, float bpm, float spo2 = 97, float pi = 1.0f) {
  HasilDetik h = {v, bpm, spo2, pi, 0.9f, 0};
  return h;
}

static void ujiStatistik() {
  printf("-- Fitur sesi --\n");
  PengumpulSesi s; s.reset();
  const float b[] = {80, 82, 81, 83, 79, 80, 84};
  for (float v : b) s.tambah(hd(true, v));
  s.tambah(hd(false, NAN));
  RingkasanSesi r = {};
  CEK(s.hitung(r, 70), "sesi 7 detik valid harus berhasil");
  CEK(fabsf(r.bpm - 81) < 1e-4, "median %.3f", r.bpm);
  // sd sampel (ddof=1) dari b: rata-rata 81.2857, sd = 1.7995
  CEK(fabsf(r.bpmSd - 1.7995f) < 1e-3, "sd %.4f", r.bpmSd);
  CEK(fabsf(r.deltaBpm - 11) < 1e-4, "delta %.3f", r.deltaBpm);
  CEK(r.nValid == 7, "nValid %d", r.nValid);
  CEK(fabsf(r.pi - 1.0f) < 1e-5 && fabsf(r.spo2 - 97) < 1e-5, "pi/spo2");
  RingkasanSesi r2 = {};
  s.hitung(r2, 0);
  CEK(isnan(r2.deltaBpm), "delta NAN jika DN istirahat 0");

  // pencilan > 15% dari median dibuang
  PengumpulSesi p; p.reset();
  const float c[] = {70, 71, 72, 70, 71, 120, 40};
  for (float v : c) p.tambah(hd(true, v));
  RingkasanSesi r3 = {};
  CEK(p.hitung(r3, 0) && r3.nValid == 5 && fabsf(r3.bpm - 71) < 1e-4, "pencilan: n %d bpm %.1f", r3.nValid, r3.bpm);

  // kurang dari 5 detik valid → gagal
  PengumpulSesi g; g.reset();
  for (int i = 0; i < 4; i++) g.tambah(hd(true, 75));
  for (int i = 0; i < 11; i++) g.tambah(hd(false, NAN));
  RingkasanSesi r4 = {};
  CEK(!g.hitung(r4, 0), "4 detik valid harus gagal");
  CEK(PengumpulSesi::simpanganBaku(c, 1) == 0.0f, "sd n=1 → 0");
}

static void ujiSesiPpgAsli() {
  printf("-- Sesi PPG tiruan end-to-end (pengolahan → fitur) --\n");
  static PengolahSinyal o;
  int gagal = 0;
  for (int bpm = 50; bpm <= 160; bpm += 10) {
    ParamPpg pr; pr.bpm = (float)bpm; pr.jitter = 0.02f; pr.derau = 30;
    PembangkitPpg gen(pr, bpm);
    o.reset();
    PengumpulSesi s; s.reset();
    for (int n = 0; n < 20 * 50; n++) {
      uint32_t r, i; gen.berikut(r, i); o.tambahSampel(r, i);
      if (n >= 250 && (n + 1) % 50 == 0) s.tambah(o.analisis());
    }
    RingkasanSesi rs = {};
    if (!s.hitung(rs, 0) || fabsf(rs.bpm - bpm) > 2.0f) {
      gagal++;
      printf("   BPM %d: nValid %d bpm %.1f\n", bpm, rs.nValid, rs.bpm);
    }
  }
  CEK(gagal == 0, "%d sesi PPG gagal", gagal);
}

static void ujiPekerja() {
  printf("-- Pekerja & DN istirahat --\n");
  ManajerPekerja m; m.mulai();
  CEK(JUMLAH_PEKERJA == 3, "jumlah pekerja");
  CEK(ManajerPekerja::cariKode("p02") == 1, "cari kode tidak peka huruf");
  CEK(ManajerPekerja::cariKode("P9") == -1, "kode tidak ada");
  CEK(m.pilih(1) && fabsf(m.dnIstirahat() - 70) < 1e-5, "DN awal P02 = 70");
  CEK(!m.perbaruiOtomatis("sedang", 60), "prediksi sedang tidak memperbarui DN");
  CEK(!m.perbaruiOtomatis("ringan", 75), "BPM lebih tinggi tidak memperbarui");
  CEK(m.perbaruiOtomatis("ringan", 66.04f) && fabsf(m.dnIstirahat() - 66.0f) < 1e-4, "BPM lebih rendah memperbarui");
  m.pilih(0);
  CEK(m.perbaruiOtomatis("ringan", 80), "DN 0 → diisi");
  CEK(!perluPerbaruiDn("ringan", 120, 0), "BPM 120 bukan nilai istirahat wajar");
  CEK(!perluPerbaruiDn("ringan", 42.7f, 68.1f), "BPM 42,7 (galat setengah detak) tidak boleh menimpa DN 68,1");
  CEK(!perluPerbaruiDn("ringan", 45, 0), "BPM < 50 (bradikardia) bukan acuan DN istirahat");
  CEK(!perluPerbaruiDn("ringan", 50, 68.1f), "turun > 20% sekaligus ditolak");
  CEK(perluPerbaruiDn("ringan", 60, 68.1f), "turun wajar (< 20%) diterima");
  CEK(perluPerbaruiDn("ringan", 55, 0), "DN kosong diisi bila 50–100");
  CEK(!m.pilih(5), "indeks di luar daftar ditolak");
}

static void ujiFormat() {
  printf("-- Format waktu, id, CSV --\n");
  char w[24];
  formatWaktuWib(1764000000u, w, sizeof(w));   // 2025-11-24 16:00:00 UTC
  CEK_SAMA_STR(w, "2025-11-24 23:00:00");
  formatWaktuWib(1798736400u, w, sizeof(w));   // 2026-12-31 17:00:00 UTC → 2027-01-01 00:00 WIB
  CEK_SAMA_STR(w, "2027-01-01 00:00:00");
  formatWaktuWib(0, w, sizeof(w));
  CEK_SAMA_STR(w, "");
  char id[24];
  buatIdSesi(id, sizeof(id), "MBK01", 12, 3);
  CEK_SAMA_STR(id, "MBK01-12-3");
  // Batas realistis: kode alat ≤ 5, boot < 10^7, sesi per boot < 10^5 → ≤ 19 karakter
  buatIdSesi(id, sizeof(id), "MBK01", 9999999u, 99999u);
  CEK_SAMA_STR(id, "MBK01-9999999-99999");

  RingkasanSesi r = {};
  salinTeks(r.id, sizeof(r.id), "MBK01-1-2");
  r.waktuEpoch = 0;
  salinTeks(r.pekerja, sizeof(r.pekerja), "P01");
  salinTeks(r.label, sizeof(r.label), "-");
  r.bpm = 91.25f; r.spo2 = 97.04f; r.bpmSd = 2.345f; r.deltaBpm = NAN; r.pi = 1.234f; r.nValid = 12;
  salinTeks(r.prediksi, sizeof(r.prediksi), "sedang");
  r.cvl = NAN; r.status = 1;
  salinTeks(r.alasan, sizeof(r.alasan), "Saturasi oksigen rendah, pantau");
  char b[200];
  formatBarisCsv(r, b, sizeof(b));
  CEK_SAMA_STR(b, "SESI,MBK01-1-2,,P01,-,91.2,97.0,2.35,,1.23,12,sedang,,WASPADA,\"Saturasi oksigen rendah, pantau\"");
  CEK(BYTE_MENTAH_PER_SESI == 4500, "byte mentah per sesi %u", (unsigned)BYTE_MENTAH_PER_SESI);
}

static void ujiKlasifikasiSementara() {
  printf("-- klasifikasi.h --\n");
  const char* p = prediksiBeban(80, 2, NAN);
  CEK(!strcmp(p, "ringan") || !strcmp(p, "sedang") || !strcmp(p, "berat"), "label valid");
  CEK(strlen(VERSI_MODEL) < 32, "versi model pendek");
}

int main() {
  ujiStatistik();
  ujiSesiPpgAsli();
  ujiPekerja();
  ujiFormat();
  ujiKlasifikasiSementara();
  return ringkasanUji("uji_fitur");
}
