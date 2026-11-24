// =====================================================================
// fitur.h — LAPISAN EDGE PROCESSING: ekstraksi fitur sesi 15 detik
//
// Mengubah ±15 hasil per detik (pengolahan.h) menjadi satu RingkasanSesi.
// Definisi fitur HARUS sama persis dengan notebook ML
// (ml/ML_Beban_Kerja_PAMAP2.ipynb, bagian "3. Ekstraksi fitur", fungsi
// `buat_fitur`):
//   1. Ambil BPM per detik yang valid.
//   2. Buang pencilan: nilai yang menyimpang > 15% dari median.
//   3. bpm      = median BPM per detik (setelah pencilan dibuang)
//      bpm_sd   = simpangan baku BPM per detik, ddof = 1
//      n_valid  = jumlah detik yang tersisa
//      delta_bpm= bpm − DN istirahat pekerja (NAN jika DN istirahat = 0)
//   4. spo2 = median SpO2 per detik; pi = rata-rata PI per detik.
// Sesi dinyatakan GAGAL jika n_valid < 5.
//
// Murni C++ (tanpa Arduino) → diuji dengan g++.
// =====================================================================
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "pengolahan.h"

constexpr int   DURASI_SESI_DETIK = 15;
constexpr int   MIN_DETIK_VALID   = 5;
constexpr float BATAS_PENCILAN    = 0.15f;   // ±15% dari median

// Struct tunggal untuk pertukaran data antarlapisan (bagian 6.1)
struct RingkasanSesi {
  char     id[24];        // "<KODE_ALAT>-<nomor_boot>-<nomor_sesi>"
  uint32_t waktuEpoch;    // dari NTP; 0 jika jam belum tersinkron
  char     pekerja[6];    // "P01"
  char     label[8];      // label validasi dari Serial ("-" jika tidak ada)
  float    bpm, spo2, bpmSd, deltaBpm, pi;   // deltaBpm = NAN jika DN istirahat belum ada
  uint8_t  nValid;
  char     prediksi[8];   // "ringan" / "sedang" / "berat" (hasil TinyML)
  float    cvl;           // NAN jika tidak tersedia
  uint8_t  status;        // 0 AMAN, 1 WASPADA, 2 TIDAK AMAN
  char     alasan[48];    // alasan lengkap (versi Blynk/Sheets)
  uint8_t  terkirim;      // bit0 = Blynk, bit1 = Sheets
};

constexpr uint8_t TERKIRIM_BLYNK  = 0x01;
constexpr uint8_t TERKIRIM_SHEETS = 0x02;
constexpr uint8_t TERKIRIM_SEMUA  = TERKIRIM_BLYNK | TERKIRIM_SHEETS;

// Salin string dengan aman (selalu diakhiri '\0')
inline void salinTeks(char* tujuan, size_t ukuran, const char* sumber) {
  if (ukuran == 0) return;
  if (!sumber) sumber = "";
  size_t n = 0;
  while (n < ukuran - 1 && sumber[n]) n++;
  memmove(tujuan, sumber, n);
  tujuan[n] = '\0';
}

// Pengumpul hasil per detik selama satu sesi
class PengumpulSesi {
 public:
  void reset() { n_ = 0; }
  int jumlahDetik() const { return n_; }

  // Simpan satu hasil per detik (yang tidak valid tetap dihitung sebagai detik)
  void tambah(const HasilDetik& h) {
    if (n_ >= MAKS) return;
    valid_[n_] = h.valid;
    bpm_[n_] = h.bpm; spo2_[n_] = h.spo2; pi_[n_] = h.pi;
    n_++;
  }

  int jumlahValidKasar() const {
    int k = 0;
    for (int i = 0; i < n_; i++) k += valid_[i] ? 1 : 0;
    return k;
  }

  // Isi kolom fitur di `r`. Mengembalikan false jika sesi gagal (< 5 detik valid).
  bool hitung(RingkasanSesi& r, float dnIstirahat) const {
    float b[MAKS], s[MAKS], p[MAKS];
    int nb = 0;
    for (int i = 0; i < n_; i++) if (valid_[i]) b[nb++] = bpm_[i];
    r.bpm = r.spo2 = r.bpmSd = r.deltaBpm = r.pi = NAN;
    r.nValid = 0;
    if (nb < MIN_DETIK_VALID) return false;

    // Buang pencilan terhadap median kasar
    const float medKasar = olah::median(b, nb);
    float bb[MAKS]; int nbb = 0, ns = 0, np = 0;
    for (int i = 0; i < n_; i++) {
      if (!valid_[i]) continue;
      if (fabsf(bpm_[i] - medKasar) > BATAS_PENCILAN * medKasar) continue;
      bb[nbb++] = bpm_[i];
      if (!isnan(spo2_[i])) s[ns++] = spo2_[i];
      if (!isnan(pi_[i])) p[np++] = pi_[i];
    }
    r.nValid = (uint8_t)nbb;
    if (nbb < MIN_DETIK_VALID) return false;

    r.bpm = olah::median(bb, nbb);
    r.bpmSd = simpanganBaku(bb, nbb);
    r.spo2 = ns > 0 ? olah::median(s, ns) : NAN;
    float jumPi = 0;
    for (int i = 0; i < np; i++) jumPi += p[i];
    r.pi = np > 0 ? jumPi / np : NAN;
    r.deltaBpm = dnIstirahat > 0 ? r.bpm - dnIstirahat : NAN;
    return true;
  }

  // Simpangan baku sampel (ddof = 1), sama dengan pandas .std()
  static float simpanganBaku(const float* a, int n) {
    if (n < 2) return 0.0f;
    double rata = 0;
    for (int i = 0; i < n; i++) rata += a[i];
    rata /= n;
    double v = 0;
    for (int i = 0; i < n; i++) v += (a[i] - rata) * (a[i] - rata);
    return (float)sqrt(v / (n - 1));
  }

 private:
  static constexpr int MAKS = 32;
  bool  valid_[MAKS];
  float bpm_[MAKS], spo2_[MAKS], pi_[MAKS];
  int   n_ = 0;
};

// Buat id unik "<KODE_ALAT>-<boot>-<sesi>" (tidak butuh jam).
// Muat di id[24] selama KODE_ALAT ≤ 5 karakter, boot < 10^7, sesi per boot < 10^5.
inline void buatIdSesi(char* tujuan, size_t ukuran, const char* kodeAlat,
                       uint32_t nomorBoot, uint32_t nomorSesi) {
  snprintf(tujuan, ukuran, "%s-%lu-%lu", kodeAlat, (unsigned long)nomorBoot,
           (unsigned long)nomorSesi);
}

inline const char* teksStatus(uint8_t s) {
  return s == 0 ? "AMAN" : (s == 1 ? "WASPADA" : "TIDAK AMAN");
}

// Epoch UTC → "YYYY-MM-DD HH:MM:SS" WIB (UTC+7). "" jika epoch = 0.
inline void formatWaktuWib(uint32_t epoch, char* buf, size_t ukuran) {
  if (epoch == 0) { if (ukuran) buf[0] = 0; return; }
  int64_t t = (int64_t)epoch + 7 * 3600;
  const int64_t hari = t / 86400; int64_t sisa = t % 86400;
  // algoritma tanggal sipil (Howard Hinnant)
  int64_t z = hari + 719468;
  const int64_t era = z / 146097;
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t y = yoe + era * 400;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  const int d = (int)(doy - (153 * mp + 2) / 5 + 1);
  const int m = (int)(mp < 10 ? mp + 3 : mp - 9);
  if (m <= 2) y++;
  snprintf(buf, ukuran, "%04d-%02d-%02d %02d:%02d:%02d", (int)y, m, d,
           (int)(sisa / 3600), (int)(sisa % 3600 / 60), (int)(sisa % 60));
}

// Angka → teks; NAN → "" (kolom kosong)
inline void formatAngka(char* buf, size_t ukuran, float v, int desimal) {
  if (isnan(v)) { if (ukuran) buf[0] = 0; return; }
  snprintf(buf, ukuran, "%.*f", desimal, (double)v);
}

constexpr const char* HEADER_CSV_SESI =
    "SESI,id,waktu,pekerja,label,bpm,spo2,bpm_sd,delta_bpm,pi,n_valid,prediksi,cvl,status,alasan";

// Satu baris CSV untuk Serial (kolom sama dengan Google Sheets, bagian 7.4)
inline int formatBarisCsv(const RingkasanSesi& r, char* buf, size_t ukuran) {
  char w[24], bpm[12], spo2[12], sd[12], dl[12], pi[12], cvl[12];
  formatWaktuWib(r.waktuEpoch, w, sizeof(w));
  formatAngka(bpm, sizeof(bpm), r.bpm, 1);
  formatAngka(spo2, sizeof(spo2), r.spo2, 1);
  formatAngka(sd, sizeof(sd), r.bpmSd, 2);
  formatAngka(dl, sizeof(dl), r.deltaBpm, 1);
  formatAngka(pi, sizeof(pi), r.pi, 2);
  formatAngka(cvl, sizeof(cvl), r.cvl, 1);
  return snprintf(buf, ukuran, "SESI,%s,%s,%s,%s,%s,%s,%s,%s,%s,%u,%s,%s,%s,\"%s\"", r.id, w,
                  r.pekerja, r.label, bpm, spo2, sd, dl, pi, (unsigned)r.nValid, r.prediksi, cvl,
                  teksStatus(r.status), r.alasan);
}

// Ukuran data mentah satu sesi: 15 dtk × 50 sps × 2 kanal × 3 byte FIFO
constexpr uint32_t BYTE_MENTAH_PER_SESI = DURASI_SESI_DETIK * olah::FS * 2 * 3;
