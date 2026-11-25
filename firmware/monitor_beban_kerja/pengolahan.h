// =====================================================================
// pengolahan.h — LAPISAN EDGE PROCESSING: olah sinyal PPG mentah
//
// Masukan : sampel IR & Red mentah MAX30102 (50 sampel/detik)
// Keluaran: satu HasilDetik (BPM, SpO2, indeks perfusi) setiap 1 detik,
//           dihitung dari jendela 5 detik terakhir.
//
// Langkah per analisis (bagian 7.1 CLAUDE.md):
//   1. Penghapus baseline : x − rata-rata bergerak terpusat 1,5 detik,
//                           diterapkan dua kali (lihat hapusBaselineBalik)
//   2. Pembalikan sinyal  : MAX30102 turun saat darah naik, jadi dibalik
//                           agar puncak sistolik = nilai maksimum
//   3. Penghalusan 4 sampel (h1); dihaluskan sekali lagi untuk SpO2 (h2)
//   4. Autokorelasi → perkiraan periode + cek keteraturan (≥ 0,5)
//   5. Deteksi puncak + interpolasi parabola, jarak minimum 0,7 periode
//   6. Jarak puncak konsisten (±25% median, ≥ 60% interval)
//   7. SpO2 ratio-of-ratios dari amplitudo per detak (lembah → puncak)
//   8. Indeks perfusi (PI) 0,05–10% untuk menolak gerakan / tanpa denyut
//
// File ini murni C++ (tanpa Arduino) sehingga bisa diuji dengan g++.
// =====================================================================
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

#ifndef KOREKSI_SPO2
#define KOREKSI_SPO2 0.0f
#endif

namespace olah {
constexpr int   FS           = 50;      // sampel per detik (efektif)
constexpr int   N_JENDELA    = 250;     // 5 detik
constexpr int   SETENGAH_MA  = 37;      // rata-rata bergerak 75 sampel = 1,5 dtk
constexpr int   LAG_MIN      = 15;      // 200 BPM
constexpr int   LAG_MAKS     = 90;      // 33 BPM
constexpr int   MAKS_PUNCAK  = 24;
constexpr float AMBANG_JARI  = 50000.0f;   // rata-rata IR > nilai ini = ada jari
constexpr float KORELASI_MIN = 0.5f;
constexpr float KORELASI_SETENGAH = 0.05f;   // ambang puncak di lag/2 (cegah galat setengah detak)
constexpr float PI_MIN       = 0.05f;   // persen
constexpr float PI_MAKS      = 10.0f;
constexpr float BPM_MIN      = 35.0f;
constexpr float BPM_MAKS     = 210.0f;

// Kurva kalibrasi Maxim (AN6409) + koreksi kalibrasi pengguna
inline float spo2DariR(float r) {
  float s = -45.060f * r * r + 30.354f * r + 94.845f + KOREKSI_SPO2;
  if (s > 100.0f) s = 100.0f;
  return s;
}

inline void urutkan(float* a, int n) {          // insertion sort (n kecil)
  for (int i = 1; i < n; i++) {
    float v = a[i]; int j = i - 1;
    while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; }
    a[j + 1] = v;
  }
}

// Median dari n nilai (tidak mengubah larik asli). n ≤ 32.
inline float median(const float* a, int n) {
  if (n <= 0) return NAN;
  float t[32];
  if (n > 32) n = 32;
  memcpy(t, a, sizeof(float) * n);
  urutkan(t, n);
  return (n & 1) ? t[n / 2] : 0.5f * (t[n / 2 - 1] + t[n / 2]);
}
}  // namespace olah

// Kode alasan gagal (untuk diagnosis lewat Serial)
enum AlasanGagal : uint8_t {
  GAGAL_TIDAK = 0, GAGAL_DATA_KURANG, GAGAL_TANPA_JARI, GAGAL_TIDAK_TERATUR,
  GAGAL_PUNCAK_KURANG, GAGAL_INTERVAL, GAGAL_BPM_LUAR, GAGAL_PI
};

struct HasilDetik {
  bool    valid;      // true jika BPM dapat dipercaya
  float   bpm;
  float   spo2;       // NAN jika SpO2 tidak dapat dihitung
  float   pi;         // indeks perfusi (%)
  float   korelasi;   // autokorelasi satu periode
  uint8_t alasan;     // AlasanGagal
};

class PengolahSinyal {
 public:
  void reset() { kepala_ = 0; isi_ = 0; }

  void tambahSampel(uint32_t red, uint32_t ir) {
    red_[kepala_] = (float)red;
    ir_[kepala_]  = (float)ir;
    kepala_ = (kepala_ + 1) % olah::N_JENDELA;
    if (isi_ < olah::N_JENDELA) isi_++;
  }

  bool penuh() const { return isi_ >= olah::N_JENDELA; }

  HasilDetik analisis() {
    using namespace olah;
    HasilDetik h = {false, NAN, NAN, NAN, 0.0f, GAGAL_TIDAK};
    if (!penuh()) { h.alasan = GAGAL_DATA_KURANG; return h; }

    // 1. Salin urut waktu + rata-rata (DC)
    double jumIr = 0, jumRed = 0;
    for (int i = 0; i < N_JENDELA; i++) {
      int k = (kepala_ + i) % N_JENDELA;
      a_[i] = ir_[k]; b_[i] = red_[k];
      jumIr += a_[i]; jumRed += b_[i];
    }
    const float dcIr = (float)(jumIr / N_JENDELA);
    const float dcRed = (float)(jumRed / N_JENDELA);
    if (dcIr < AMBANG_JARI || dcRed <= 0) { h.alasan = GAGAL_TANPA_JARI; return h; }

    // 2–3. Hapus baseline, balik, haluskan (IR → h1/h2, Red → g2)
    hapusBaselineBalik(a_, dcIr);
    hapusBaselineBalik(b_, dcRed);
    haluskan4(a_, h1_);
    haluskan4(h1_, h2_);
    haluskan4(b_, tmp_);
    haluskan4(tmp_, g2_);

    // 4. Autokorelasi: cari periode dominan
    float rLag[LAG_MAKS + 2];
    float rMaks = -1.0f;
    for (int k = LAG_MIN - 1; k <= LAG_MAKS + 1; k++) {
      rLag[k] = autokorelasi(h1_, k);
      if (k >= LAG_MIN && k <= LAG_MAKS && rLag[k] > rMaks) rMaks = rLag[k];
    }
    int lag = -1;
    for (int k = LAG_MIN; k <= LAG_MAKS; k++) {      // puncak lokal pertama yang kuat
      if (rLag[k] >= rLag[k - 1] && rLag[k] >= rLag[k + 1] && rLag[k] >= 0.85f * rMaks) {
        lag = k; break;
      }
    }
    if (lag < 0 || rMaks < KORELASI_MIN) {
      h.korelasi = rMaks; h.alasan = GAGAL_TIDAK_TERATUR; return h;
    }
    // 4b. Cegah galat "setengah detak" (ditemukan di perangkat 25 Nov 2026:
    // BPM ±84 terbaca 42,7). Jika denyut berselang kuat-lemah, korelasi di lag 2T
    // bisa melebihi korelasi di T sehingga lag 2T terpilih. Untuk periode yang
    // benar, korelasi di setengah periode negatif (fase berlawanan). Jadi bila di
    // sekitar lag/2 ada puncak lokal dengan korelasi ≥ KORELASI_SETENGAH, lag
    // yang terpilih adalah kelipatan → pakai setengahnya (diulang bila perlu).
    for (;;) {
      const int lo = (int)lroundf(0.42f * lag), hi = (int)lroundf(0.58f * lag);
      int kSetengah = -1;
      for (int k = (lo < LAG_MIN ? LAG_MIN : lo); k <= hi && k <= LAG_MAKS; k++) {
        if (rLag[k] >= rLag[k - 1] && rLag[k] >= rLag[k + 1] && rLag[k] >= KORELASI_SETENGAH &&
            (kSetengah < 0 || rLag[k] > rLag[kSetengah]))
          kSetengah = k;
      }
      if (kSetengah < 0) break;
      lag = kSetengah;
    }

    // 5. Deteksi puncak
    float posPuncak[MAKS_PUNCAK];
    int idxPuncak[MAKS_PUNCAK];
    int nP = cariPuncak(h1_, 0.7f * lag, idxPuncak, posPuncak);
    if (nP < 3) { h.korelasi = rMaks; h.alasan = GAGAL_PUNCAK_KURANG; return h; }

    // 6. Interval konsisten
    float interval[MAKS_PUNCAK];
    const int nI = nP - 1;
    for (int i = 0; i < nI; i++) interval[i] = posPuncak[i + 1] - posPuncak[i];
    const float medI = median(interval, nI);
    int nKonsisten = 0;
    float jumKonsisten = 0;
    bool konsisten[MAKS_PUNCAK];
    for (int i = 0; i < nI; i++) {
      konsisten[i] = fabsf(interval[i] - medI) <= 0.25f * medI;
      if (konsisten[i]) { nKonsisten++; jumKonsisten += interval[i]; }
    }
    if (nKonsisten < 2 || nKonsisten * 10 < nI * 6) {
      h.korelasi = rMaks; h.alasan = GAGAL_INTERVAL; return h;
    }
    // Keteraturan pada lag = median interval (satu periode). Denyut berselang
    // kuat-lemah teratur pada DUA periode, jadi dipakai nilai terbesar r(T), r(2T);
    // BPM tetap dihitung dari interval antardenyut yang sebenarnya.
    int lagPeriode = (int)lroundf(medI);
    if (lagPeriode < 2 || lagPeriode >= N_JENDELA / 2) { h.alasan = GAGAL_INTERVAL; return h; }
    float rPeriode = autokorelasi(h1_, lagPeriode);
    if (2 * lagPeriode < N_JENDELA / 2) {
      const float r2 = autokorelasi(h1_, 2 * lagPeriode);
      if (r2 > rPeriode) rPeriode = r2;
    }
    h.korelasi = rPeriode;
    if (rPeriode < KORELASI_MIN) { h.alasan = GAGAL_TIDAK_TERATUR; return h; }

    // Denyut lemah bisa jatuh di bawah nol setelah baseline dihapus sehingga tidak
    // terdeteksi sebagai puncak → interval antarpuncak = 2 × periode autokorelasi.
    // Dalam kasus itu satu interval berisi dua denyut (galat setengah detak).
    const float denyutPerInterval = (fabsf(medI - 2.0f * lag) <= 0.15f * 2.0f * lag) ? 2.0f : 1.0f;
    const float bpm = 60.0f * FS * denyutPerInterval / (jumKonsisten / nKonsisten);
    if (bpm < BPM_MIN || bpm > BPM_MAKS) { h.alasan = GAGAL_BPM_LUAR; return h; }

    // 7. Amplitudo per detak (sinyal dihaluskan dua kali)
    float rasio[MAKS_PUNCAK], ampIr[MAKS_PUNCAK];
    int nR = 0, nA = 0;
    for (int i = 0; i < nI; i++) {
      if (!konsisten[i]) continue;
      const int kiri = idxPuncak[i], kanan = idxPuncak[i + 1];
      const int pIr = argEkstrem(h2_, kanan - 3, kanan + 3, true);
      const int vIr = argEkstrem(h2_, kiri, kanan, false);
      const float aIr = h2_[pIr] - h2_[vIr];
      if (aIr <= 0) continue;
      ampIr[nA++] = aIr;
      const int pRed = argEkstrem(g2_, pIr - 3, pIr + 3, true);
      const int vRed = argEkstrem(g2_, vIr - 3, vIr + 3, false);
      const float aRed = g2_[pRed] - g2_[vRed];
      if (aRed <= 0) continue;
      rasio[nR++] = (aRed / dcRed) / (aIr / dcIr);
    }
    if (nA < 2) { h.alasan = GAGAL_PUNCAK_KURANG; return h; }

    // 8. Indeks perfusi
    const float pi = 100.0f * median(ampIr, nA) / dcIr;
    h.pi = pi;
    if (pi < PI_MIN || pi > PI_MAKS) { h.alasan = GAGAL_PI; return h; }

    h.valid = true;
    h.bpm = bpm;
    if (nR >= 2) {
      const float r = median(rasio, nR);
      if (r > 0.1f && r < 1.6f) h.spo2 = spo2DariR(r);
    }
    return h;
  }

 private:
  float ir_[olah::N_JENDELA], red_[olah::N_JENDELA];
  float a_[olah::N_JENDELA], b_[olah::N_JENDELA], tmp_[olah::N_JENDELA];
  float h1_[olah::N_JENDELA], h2_[olah::N_JENDELA], g2_[olah::N_JENDELA];
  int kepala_ = 0, isi_ = 0;

  // x ← x − MA terpusat 1,5 dtk (ujung jendela memakai sampel yang tersedia)
  static void kurangiMa(float* x) {
    using namespace olah;
    static double prefix[N_JENDELA + 1];   // static: hemat stack loop ESP32
    prefix[0] = 0;
    for (int i = 0; i < N_JENDELA; i++) prefix[i + 1] = prefix[i] + x[i];
    for (int i = 0; i < N_JENDELA; i++) {
      int lo = i - SETENGAH_MA; if (lo < 0) lo = 0;
      int hi = i + SETENGAH_MA; if (hi > N_JENDELA - 1) hi = N_JENDELA - 1;
      x[i] -= (float)((prefix[hi + 1] - prefix[lo]) / (hi - lo + 1));
    }
  }

  // Penghapus baseline dua tahap: (1 − MA)² — MA 1,5 dtk diterapkan dua kali
  // agar goyangan napas/gerakan lambat (< 0,4 Hz) teredam jauh lebih kuat
  // (sisa ±5% vs ±21% untuk satu tahap) tanpa meredam denyut 40–200 BPM.
  // DC dikurangkan dulu agar presisi float terjaga, lalu sinyal dibalik.
  static void hapusBaselineBalik(float* x, float dc) {
    using namespace olah;
    for (int i = 0; i < N_JENDELA; i++) x[i] -= dc;
    kurangiMa(x);
    kurangiMa(x);
    for (int i = 0; i < N_JENDELA; i++) x[i] = -x[i];
  }

  // Rata-rata 4 sampel (i−1 .. i+2), ujung dipotong
  static void haluskan4(const float* x, float* y) {
    using namespace olah;
    for (int i = 0; i < N_JENDELA; i++) {
      float s = 0; int n = 0;
      for (int k = i - 1; k <= i + 2; k++)
        if (k >= 0 && k < N_JENDELA) { s += x[k]; n++; }
      y[i] = s / n;
    }
  }

  // Autokorelasi ternormalisasi pada lag k
  static float autokorelasi(const float* x, int k) {
    using namespace olah;
    double sxy = 0, sxx = 0, syy = 0;
    for (int i = 0; i + k < N_JENDELA; i++) {
      sxy += (double)x[i] * x[i + k];
      sxx += (double)x[i] * x[i];
      syy += (double)x[i + k] * x[i + k];
    }
    if (sxx <= 0 || syy <= 0) return 0;
    return (float)(sxy / sqrt(sxx * syy));
  }

  static int argEkstrem(const float* x, int lo, int hi, bool maks) {
    if (lo < 0) lo = 0;
    if (hi > olah::N_JENDELA - 1) hi = olah::N_JENDELA - 1;
    int best = lo;
    for (int i = lo + 1; i <= hi; i++)
      if (maks ? (x[i] > x[best]) : (x[i] < x[best])) best = i;
    return best;
  }

  // Puncak lokal positif, dipilih dari yang tertinggi dengan jarak ≥ jarakMin.
  // Puncak lemah (< 40% median tinggi) dibuang. Hasil urut waktu.
  static int cariPuncak(const float* x, float jarakMin, int* idx, float* pos) {
    using namespace olah;
    int kand[64]; int nK = 0;
    for (int i = 2; i < N_JENDELA - 2 && nK < 64; i++)
      if (x[i] > 0 && x[i] > x[i - 1] && x[i] >= x[i + 1] && x[i] >= x[i - 2] && x[i] >= x[i + 2])
        kand[nK++] = i;
    // urutkan kandidat dari yang tertinggi
    for (int i = 1; i < nK; i++) {
      int v = kand[i]; int j = i - 1;
      while (j >= 0 && x[kand[j]] < x[v]) { kand[j + 1] = kand[j]; j--; }
      kand[j + 1] = v;
    }
    int n = 0;
    for (int i = 0; i < nK && n < MAKS_PUNCAK; i++) {
      bool ok = true;
      for (int j = 0; j < n; j++)
        if (fabsf((float)(kand[i] - idx[j])) < jarakMin) { ok = false; break; }
      if (ok) idx[n++] = kand[i];
    }
    if (n == 0) return 0;
    float tinggi[MAKS_PUNCAK];
    for (int i = 0; i < n; i++) tinggi[i] = x[idx[i]];
    const float ambang = 0.4f * median(tinggi, n);
    int m = 0;
    for (int i = 0; i < n; i++) if (x[idx[i]] >= ambang) idx[m++] = idx[i];
    n = m;
    // urut waktu
    for (int i = 1; i < n; i++) {
      int v = idx[i]; int j = i - 1;
      while (j >= 0 && idx[j] > v) { idx[j + 1] = idx[j]; j--; }
      idx[j + 1] = v;
    }
    // interpolasi parabola
    for (int i = 0; i < n; i++) {
      const int k = idx[i];
      const float ym = x[k - 1], y0 = x[k], yp = x[k + 1];
      const float d = ym - 2 * y0 + yp;
      float geser = (d < 0) ? 0.5f * (ym - yp) / d : 0.0f;
      if (geser > 0.5f) geser = 0.5f;
      if (geser < -0.5f) geser = -0.5f;
      pos[i] = k + geser;
    }
    return n;
  }
};

// ---------------------------------------------------------------------
// Filter median 5 hasil: nilai tampil setelah ≥ 3 hasil valid,
// direset setelah 5 kegagalan beruntun.
// ---------------------------------------------------------------------
class FilterMedian5 {
 public:
  void reset() { nBpm_ = nSpo2_ = 0; gagalBeruntun_ = 0; }

  void masukkan(const HasilDetik& h) {
    if (!h.valid) {
      if (++gagalBeruntun_ >= 5) reset();
      return;
    }
    gagalBeruntun_ = 0;
    geser(bpm_, nBpm_, h.bpm);
    if (!isnan(h.spo2)) geser(spo2_, nSpo2_, h.spo2);
  }

  bool siapBpm() const { return nBpm_ >= 3; }
  bool siapSpo2() const { return nSpo2_ >= 3; }
  float bpm() const { return siapBpm() ? olah::median(bpm_, nBpm_) : NAN; }
  float spo2() const { return siapSpo2() ? olah::median(spo2_, nSpo2_) : NAN; }

 private:
  float bpm_[5], spo2_[5];
  int nBpm_ = 0, nSpo2_ = 0, gagalBeruntun_ = 0;
  static void geser(float* a, int& n, float v) {
    if (n < 5) { a[n++] = v; return; }
    for (int i = 0; i < 4; i++) a[i] = a[i + 1];
    a[4] = v;
  }
};
