// uji_pengolahan.cpp — uji algoritma BPM & SpO2 (target: galat <= 0,4 BPM, 0 BPM palsu, bias SpO2 +-1%)
//   * galat BPM ≤ 0,4 pada 45–150 BPM
//   * 0 BPM palsu dari 800 uji derau murni
//   * bias SpO2 dalam ±1%
//   * tahan pergeseran baseline 1%
#include "uji.h"
#include "sinyal_tiruan.h"
#include "../monitor_beban_kerja/fitur.h"
#include <random>

static PengolahSinyal g_olah;   // global: buffer besar tidak di stack
static bool g_rinci = false;    // jalankan dengan argumen -v untuk detail

// Jalankan sinyal selama `detik`, analisis tiap detik setelah jendela penuh.
template <typename F>
static void jalankan(PembangkitPpg& gen, int detik, F tiapHasil) {
  g_olah.reset();
  for (int s = 0; s < detik * 50; s++) {
    uint32_t r, i;
    gen.berikut(r, i);
    g_olah.tambahSampel(r, i);
    if ((s + 1) % 50 == 0 && g_olah.penuh()) tiapHasil(g_olah.analisis());
  }
}

static void ujiAkurasiBpm() {
  printf("-- Akurasi BPM 45–150 --\n");
  float galatMaks = 0; int nValid = 0, nTotal = 0;
  for (int bpm = 45; bpm <= 150; bpm += 5) {
    for (int trial = 0; trial < 8; trial++) {
      ParamPpg p; p.bpm = (float)bpm; p.fase0 = trial / 8.0f;
      p.piIr = 0.5f + 0.25f * (trial % 4);
      PembangkitPpg gen(p, 1000 + bpm * 10 + trial);
      jalankan(gen, 12, [&](const HasilDetik& h) {
        nTotal++;
        if (!h.valid) return;
        nValid++;
        float g = fabsf(h.bpm - bpm);
        if (g > galatMaks) galatMaks = g;
        CEK(g <= 0.4f, "BPM %d terbaca %.2f", bpm, h.bpm);
      });
    }
  }
  printf("   valid %d/%d, galat maksimum %.3f BPM\n", nValid, nTotal, galatMaks);
  CEK(nValid == nTotal, "semua jendela sinyal bersih harus valid");
}

// Galat "setengah detak" (ditemukan di perangkat 25 Nov 2026: BPM asli ±84
// terbaca 42,7 → TIDAK AMAN palsu). Denyut berselang kuat-lemah membuat
// autokorelasi di lag 2T lebih tinggi daripada di T. Hasil valid tidak boleh
// pernah mendekati setengah BPM asli.
static void ujiDenyutBerselang() {
  printf("-- Denyut berselang kuat-lemah (galat setengah detak) --\n");
  int nValid = 0, nTotal = 0, nSetengah = 0; float galatMaks = 0;
  for (int bpm = 50; bpm <= 150; bpm += 10) {
    for (int a = 2; a <= 6; a++) {            // denyut lemah 20–60% lebih kecil
      for (int trial = 0; trial < 4; trial++) {
        ParamPpg p; p.bpm = (float)bpm; p.fase0 = trial / 4.0f;
        p.selangSeling = a / 10.0f; p.jitter = 0.02f; p.piIr = 0.6f + 0.2f * trial;
        PembangkitPpg gen(p, 5000 + bpm * 100 + a * 10 + trial);
        jalankan(gen, 12, [&](const HasilDetik& h) {
          nTotal++;
          if (!h.valid) return;
          nValid++;
          if (fabsf(h.bpm - bpm / 2.0f) < 0.15f * bpm) nSetengah++;
          const float g = fabsf(h.bpm - bpm);
          if (g > galatMaks) galatMaks = g;
          CEK(g <= 0.06f * bpm, "BPM %d (lemah %d0%%) terbaca %.2f", bpm, a, h.bpm);
        });
      }
    }
  }
  printf("   valid %d/%d, terbaca setengah %d, galat maksimum %.2f BPM\n", nValid, nTotal, nSetengah, galatMaks);
  CEK(nSetengah == 0, "tidak boleh ada BPM setengah dari aslinya");
  CEK(nValid * 10 >= nTotal * 8, "minimal 80%% jendela valid");
}

// Satu sampel derau. jenis: 0 putih Gaussian, 1 seragam, 2 brown (random walk),
// 3 brown + putih. `acak` menyimpan posisi random walk.
static void sampelDerau(int jenis, float dc, float sigma, float& acak, std::mt19937& rng,
                        uint32_t& red, uint32_t& ir) {
  static std::normal_distribution<float> n01(0, 1);
  static std::uniform_real_distribution<float> u01(0, 1);
  float v;
  if (jenis == 0) v = dc + sigma * n01(rng);
  else if (jenis == 1) v = dc + sigma * 1.7f * (u01(rng) - 0.5f) * 2;
  else if (jenis == 2) { acak += 0.2f * sigma * n01(rng); v = dc + acak; }
  else { acak += 0.1f * sigma * n01(rng); v = dc + acak + sigma * n01(rng); }
  const float vr = 0.75f * v + sigma * 0.5f * n01(rng);
  red = (uint32_t)(vr > 0 ? vr : 0);
  ir = (uint32_t)(v > 0 ? v : 0);
}

// Target bagian 7.1: 0 BPM palsu dari 800 jendela derau murni (putih & seragam)
static void ujiDerauMurni() {
  printf("-- 800 uji derau murni (putih Gaussian & seragam) --\n");
  int palsu = 0;
  std::mt19937 rng(42);
  std::uniform_real_distribution<float> u01(0, 1);
  for (int t = 0; t < 800; t++) {
    const int jenis = t % 2;
    const float dc = 60000 + 100000 * u01(rng);
    const float sigma = 5.0f * powf(10.0f, 2.6f * u01(rng));   // 5 … ~2000
    float acak = 0;
    g_olah.reset();
    for (int s = 0; s < olah::N_JENDELA; s++) {
      uint32_t r, i;
      sampelDerau(jenis, dc, sigma, acak, rng, r, i);
      g_olah.tambahSampel(r, i);
    }
    HasilDetik h = g_olah.analisis();
    if (h.valid) {
      palsu++;
      if (g_rinci) printf("   palsu: jenis %d sigma %.0f bpm %.1f pi %.3f r %.2f\n", jenis, sigma, h.bpm, h.pi, h.korelasi);
    }
  }
  printf("   BPM palsu: %d dari 800\n", palsu);
  CEK(palsu == 0, "derau murni menghasilkan %d BPM palsu", palsu);
}

// Tambahan: derau brown (pergeseran acak, mirip gerakan) di tingkat SESI.
// Satu sesi = 15 analisis lewat PengumpulSesi (fitur.h), termasuk penolakan pencilan.
static void ujiSesiDerauBrown() {
  printf("-- 300 sesi derau brown / campuran --\n");
  int sesiPalsu = 0, jendelaPalsu = 0, jendela = 0;
  std::mt19937 rng(99);
  std::uniform_real_distribution<float> u01(0, 1);
  for (int t = 0; t < 300; t++) {
    const int jenis = 2 + (t % 2);
    const float dc = 60000 + 100000 * u01(rng);
    const float sigma = 5.0f * powf(10.0f, 2.6f * u01(rng));
    float acak = 0;
    PengumpulSesi sesi; sesi.reset();
    g_olah.reset();
    for (int s = 0; s < 20 * 50; s++) {
      uint32_t r, i;
      sampelDerau(jenis, dc, sigma, acak, rng, r, i);
      g_olah.tambahSampel(r, i);
      if (s >= 5 * 50 && (s + 1) % 50 == 0) {
        jendela++;
        HasilDetik h = g_olah.analisis();
        sesi.tambah(h);
        if (h.valid) jendelaPalsu++;
      }
    }
    RingkasanSesi r;
    if (sesi.hitung(r, 0)) {
      sesiPalsu++;
      if (g_rinci)
        printf("   sesi palsu: jenis %d sigma %.0f valid %d/%d bpm %.1f sd %.2f pi %.3f\n", jenis,
               sigma, r.nValid, sesi.jumlahValidKasar(), r.bpm, r.bpmSd, r.pi);
    }
  }
  printf("   jendela palsu %d/%d (%.1f%%), sesi palsu %d/300\n", jendelaPalsu, jendela,
         100.0 * jendelaPalsu / jendela, sesiPalsu);
  // Batasan yang diketahui: random walk murni berenergi di 0,6–1 Hz tidak dapat
  // dibedakan dari detak lambat (38–60 BPM). Dicatat di laporan; batas atas 3%.
  CEK(sesiPalsu * 100 <= 300 * 3, "derau brown menghasilkan %d sesi palsu (> 3%%)", sesiPalsu);
}

static void ujiBiasSpo2() {
  printf("-- Bias SpO2 --\n");
  const float target[] = {88, 90, 92, 94, 96, 98};
  for (float s : target) {
    double jum = 0; int n = 0;
    for (int bpm = 60; bpm <= 120; bpm += 30) {
      for (int trial = 0; trial < 4; trial++) {
        ParamPpg p; p.bpm = (float)bpm; p.spo2 = s; p.fase0 = trial * 0.25f;
        PembangkitPpg gen(p, 77 + trial + bpm);
        jalankan(gen, 10, [&](const HasilDetik& h) {
          if (h.valid && !isnan(h.spo2)) { jum += h.spo2; n++; }
        });
      }
    }
    const float bias = (float)(jum / n) - s;
    printf("   SpO2 %.0f%%: rata-rata %.2f (bias %+.2f, n=%d)\n", s, jum / n, bias, n);
    CEK(fabsf(bias) <= 1.0f, "bias SpO2 %.0f = %.2f", s, bias);
  }
}

static void ujiPergeseranBaseline() {
  printf("-- Pergeseran baseline 1%% --\n");
  for (int mode = 0; mode < 2; mode++) {
    for (int bpm = 50; bpm <= 140; bpm += 30) {
      ParamPpg p; p.bpm = (float)bpm; p.spo2 = 96;
      if (mode == 0) p.driftLinear = 0.01f; else p.driftSinus = 0.01f;
      PembangkitPpg gen(p, 5 + bpm + mode);
      int nV = 0, n = 0; float galatMaks = 0, sMin = 200, sMaks = 0;
      jalankan(gen, 15, [&](const HasilDetik& h) {
        n++;
        if (!h.valid) {
          if (g_rinci) printf("   drift gagal: bpm %d alasan %d r %.2f\n", bpm, h.alasan, h.korelasi);
          return;
        }
        nV++;
        galatMaks = fmaxf(galatMaks, fabsf(h.bpm - bpm));
        if (!isnan(h.spo2)) { sMin = fminf(sMin, h.spo2); sMaks = fmaxf(sMaks, h.spo2); }
      });
      printf("   %s BPM %d: valid %d/%d, galat maks %.2f, SpO2 %.1f–%.1f\n",
             mode ? "sinus " : "linear", bpm, nV, n, galatMaks, sMin, sMaks);
      CEK(nV * 10 >= n * 8, "valid terlalu sedikit saat drift");
      CEK(galatMaks <= 1.0f, "galat BPM saat drift %.2f", galatMaks);
      CEK(sMin >= 94.0f && sMaks <= 98.0f, "SpO2 saat drift keluar ±2");
    }
  }
}

static void ujiFilterMedian() {
  printf("-- Filter median 5 --\n");
  FilterMedian5 f; f.reset();
  HasilDetik ok = {true, 70, 97, 1, 0.9f, 0}, gagal = {false, NAN, NAN, NAN, 0, 1};
  f.masukkan(ok); f.masukkan(ok);
  CEK(!f.siapBpm(), "belum boleh tampil dengan 2 hasil");
  ok.bpm = 200; f.masukkan(ok);
  CEK(f.siapBpm() && fabsf(f.bpm() - 70) < 0.01f, "median 3 hasil harus 70");
  for (int i = 0; i < 4; i++) f.masukkan(gagal);
  CEK(f.siapBpm(), "4 gagal belum mereset");
  f.masukkan(gagal);
  CEK(!f.siapBpm(), "5 gagal beruntun harus mereset");
}

int main(int argc, char** argv) {
  g_rinci = argc > 1 && strcmp(argv[1], "-v") == 0;
  ujiAkurasiBpm();
  ujiDenyutBerselang();
  ujiDerauMurni();
  ujiSesiDerauBrown();
  ujiBiasSpo2();
  ujiPergeseranBaseline();
  ujiFilterMedian();
  return ringkasanUji("uji_pengolahan");
}
