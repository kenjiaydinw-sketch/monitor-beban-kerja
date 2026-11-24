// =====================================================================
// antrean.h — LAPISAN NETWORK: antrean offline bersama (Blynk & Sheets)
//
// * Setiap RingkasanSesi SELALU masuk antrean dulu, baru dikirim.
// * Entri dihapus hanya jika bit Blynk DAN bit Sheets sudah 1.
// * Maksimal 50 entri. Jika penuh: hapus entri tertua yang sudah terkirim
//   ke Sheets; jika tidak ada, hapus yang tertua dan tambah penghitung `hilang`.
// * Disimpan di LittleFS sebagai satu file biner: header (ajaib, versi,
//   kepala, jumlah, hilang, CRC32) + array entri (ring buffer).
//   Penulisan atomik: tulis "/antrean.tmp" → rename ke "/antrean.bin",
//   sehingga mati listrik di tengah penulisan tidak merusak file lama.
// * kirimSatuEntri(): maksimal 1 entri per 2 detik; jeda percobaan ulang
//   Sheets bertingkat 2 → 10 → 30 → 60 detik jika gagal.
// File ini tidak tahu Blynk/HTTP: pengiriman lewat pointer fungsi.
// =====================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include "fitur.h"

enum HasilKirim : uint8_t { KIRIM_OK, KIRIM_GAGAL, KIRIM_TIDAK_SIAP };

struct TujuanKirim {
  bool (*siap)() = nullptr;                              // true jika boleh dicoba sekarang
  HasilKirim (*kirim)(const RingkasanSesi&) = nullptr;   // kirim satu entri
  bool memblokir = false;                                // true untuk HTTPS (Sheets)
};

// Antarmuka penyimpanan (LittleFS di ESP32, tiruan di uji g++)
class PenyimpananBerkas {
 public:
  virtual ~PenyimpananBerkas() {}
  virtual bool baca(const char* jalur, uint8_t* buf, size_t n) = 0;   // tepat n byte
  virtual bool tulis(const char* jalur, const uint8_t* buf, size_t n) = 0;
  virtual bool ganti(const char* dari, const char* ke) = 0;           // rename
  virtual bool hapus(const char* jalur) = 0;
};

inline uint32_t crc32(const uint8_t* d, size_t n, uint32_t crc = 0xFFFFFFFFu) {
  for (size_t i = 0; i < n; i++) {
    crc ^= d[i];
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return crc;
}

struct HasilPutaran {
  bool dicoba = false;       // ada pengiriman yang dicoba
  bool memblokir = false;    // ada proses memblokir → kosongkan FIFO sensor
  bool gagal = false;        // ada tujuan yang gagal
  bool selesai = false;      // entri terkirim ke semua tujuan & dihapus
  char id[24] = {0};
};

class Antrean {
 public:
  static constexpr int KAPASITAS = 50;
  static constexpr uint32_t AJAIB = 0x4D424B51;   // "MBKQ"
  static constexpr uint16_t VERSI = 1;
  static constexpr uint32_t JEDA_MIN_MS = 2000;

  // Muat dari penyimpanan. File rusak/hilang → antrean kosong (atau cadangan .tmp)
  void mulai(PenyimpananBerkas* fs, uint8_t tujuanAktif = TERKIRIM_SEMUA) {
    fs_ = fs; aktif_ = tujuanAktif;
    kepala_ = jumlah_ = 0; hilang_ = 0;
    adaKirim_ = adaGagalSheets_ = false; tKirim_ = tBolehSheets_ = 0; tingkatJeda_ = 0;
    if (!muat(JALUR) && !muat(JALUR_TMP)) { kepala_ = jumlah_ = 0; hilang_ = 0; }
  }

  void aturTujuan(const TujuanKirim& blynk, const TujuanKirim& sheets) {
    tujuan_[0] = blynk; tujuan_[1] = sheets;
  }

  int jumlah() const { return jumlah_; }
  uint32_t hilang() const { return hilang_; }
  const RingkasanSesi& ambil(int i) const { return isi_[(kepala_ + i) % KAPASITAS]; }

  int cariId(const char* id) const {
    for (int i = 0; i < jumlah_; i++) if (strcmp(ambil(i).id, id) == 0) return i;
    return -1;
  }

  int jumlahBelum(uint8_t bit) const {
    int n = 0;
    for (int i = 0; i < jumlah_; i++) if (!(ambil(i).terkirim & bit)) n++;
    return n;
  }

  // Tambah sesi baru (bit tujuan yang tidak aktif langsung dianggap terkirim)
  bool tambah(const RingkasanSesi& r) {
    if (jumlah_ >= KAPASITAS) {
      int korban = -1;
      for (int i = 0; i < jumlah_; i++)
        if (ambil(i).terkirim & TERKIRIM_SHEETS) { korban = i; break; }
      if (korban < 0) { korban = 0; hilang_++; }
      hapusPada(korban);
    }
    RingkasanSesi& e = isi_[(kepala_ + jumlah_) % KAPASITAS];
    e = r;
    e.terkirim |= (uint8_t)(~aktif_ & TERKIRIM_SEMUA);
    jumlah_++;
    if (e.terkirim == TERKIRIM_SEMUA) hapusPada(jumlah_ - 1);
    return simpan();
  }

  // Tandai entri ke-i terkirim ke `bit`. Jika lengkap → dihapus. Mengembalikan true jika dihapus.
  bool tandai(int i, uint8_t bit) {
    if (i < 0 || i >= jumlah_) return false;
    RingkasanSesi& e = isi_[(kepala_ + i) % KAPASITAS];
    e.terkirim |= bit;
    const bool lengkap = e.terkirim == TERKIRIM_SEMUA;
    if (lengkap) hapusPada(i);
    simpan();
    return lengkap;
  }

  // Satu langkah pengiriman (panggil hanya saat bolehJaringanBerat()).
  HasilPutaran kirimSatuEntri(uint32_t sekarang) {
    HasilPutaran h;
    if (jumlah_ == 0 || (adaKirim_ && sekarang - tKirim_ < JEDA_MIN_MS)) return h;
    // Pilih entri tertua yang punya tujuan belum terkirim DAN tujuan itu siap
    bool siap[2];
    for (int t = 0; t < 2; t++)
      siap[t] = tujuan_[t].kirim && (!tujuan_[t].siap || tujuan_[t].siap()) &&
                (t == 0 || !adaGagalSheets_ || (int32_t)(sekarang - tBolehSheets_) >= 0);
    int pilih = -1;
    for (int i = 0; i < jumlah_ && pilih < 0; i++) {
      const uint8_t b = ambil(i).terkirim;
      if ((!(b & TERKIRIM_BLYNK) && siap[0]) || (!(b & TERKIRIM_SHEETS) && siap[1])) pilih = i;
    }
    if (pilih < 0) return h;

    RingkasanSesi e = ambil(pilih);   // salinan: indeks bisa bergeser setelah tandai()
    salinTeks(h.id, sizeof(h.id), e.id);
    h.dicoba = true;
    adaKirim_ = true; tKirim_ = sekarang;
    for (int t = 0; t < 2; t++) {
      const uint8_t bit = t == 0 ? TERKIRIM_BLYNK : TERKIRIM_SHEETS;
      if ((e.terkirim & bit) || !siap[t]) continue;
      if (tujuan_[t].memblokir) h.memblokir = true;
      const HasilKirim k = tujuan_[t].kirim(e);
      if (k == KIRIM_OK) {
        e.terkirim |= bit;
        if (t == 1) { tingkatJeda_ = 0; adaGagalSheets_ = false; }
        const int idx = cariId(e.id);
        if (idx >= 0 && tandai(idx, bit)) h.selesai = true;
      } else if (k == KIRIM_GAGAL) {
        h.gagal = true;
        if (t == 1) {
          static const uint32_t JEDA[] = {2000, 10000, 30000, 60000};
          tBolehSheets_ = sekarang + JEDA[tingkatJeda_];
          adaGagalSheets_ = true;
          if (tingkatJeda_ < 3) tingkatJeda_++;
        }
      }
    }
    return h;
  }

  uint32_t jedaSheetsSekarangMs(uint32_t sekarang) const {
    if (!adaGagalSheets_) return 0;
    const int32_t sisa = (int32_t)(tBolehSheets_ - sekarang);
    return sisa > 0 ? (uint32_t)sisa : 0;
  }

  static constexpr const char* JALUR = "/antrean.bin";
  static constexpr const char* JALUR_TMP = "/antrean.tmp";

 private:
  struct Kepala {
    uint32_t ajaib;
    uint16_t versi;
    uint16_t ukuranEntri;
    uint8_t  kepala, jumlah, kapasitas, cadangan;
    uint32_t hilang;
    uint32_t crc;          // CRC32 atas header (crc = 0) + array entri
  };

  PenyimpananBerkas* fs_ = nullptr;
  RingkasanSesi isi_[KAPASITAS];
  int kepala_ = 0, jumlah_ = 0;
  uint32_t hilang_ = 0;
  uint8_t aktif_ = TERKIRIM_SEMUA;
  TujuanKirim tujuan_[2];
  bool adaKirim_ = false, adaGagalSheets_ = false;
  uint32_t tKirim_ = 0, tBolehSheets_ = 0;
  uint8_t tingkatJeda_ = 0;

  void hapusPada(int i) {
    if (i == 0) {                       // entri tertua: cukup majukan kepala
      kepala_ = (kepala_ + 1) % KAPASITAS;
    } else {                            // di tengah: geser entri sesudahnya
      for (int k = i; k < jumlah_ - 1; k++)
        isi_[(kepala_ + k) % KAPASITAS] = isi_[(kepala_ + k + 1) % KAPASITAS];
    }
    jumlah_--;
    if (jumlah_ == 0) kepala_ = 0;
  }

  bool simpan() {
    if (!fs_) return false;
    static uint8_t buf[sizeof(Kepala) + sizeof(RingkasanSesi) * KAPASITAS];
    Kepala k = {AJAIB, VERSI, (uint16_t)sizeof(RingkasanSesi), (uint8_t)kepala_, (uint8_t)jumlah_,
                (uint8_t)KAPASITAS, 0, hilang_, 0};
    memcpy(buf, &k, sizeof(k));
    memcpy(buf + sizeof(k), isi_, sizeof(isi_));
    k.crc = crc32(buf, sizeof(buf));
    memcpy(buf, &k, sizeof(k));
    if (!fs_->tulis(JALUR_TMP, buf, sizeof(buf))) return false;
    if (fs_->ganti(JALUR_TMP, JALUR)) return true;
    // Cadangan jika rename tidak menimpa: hapus lalu rename (.tmp tetap valid di antaranya)
    fs_->hapus(JALUR);
    return fs_->ganti(JALUR_TMP, JALUR);
  }

  bool muat(const char* jalur) {
    if (!fs_) return false;
    static uint8_t buf[sizeof(Kepala) + sizeof(RingkasanSesi) * KAPASITAS];
    if (!fs_->baca(jalur, buf, sizeof(buf))) return false;
    Kepala k;
    memcpy(&k, buf, sizeof(k));
    const uint32_t crcFile = k.crc;
    k.crc = 0;
    memcpy(buf, &k, sizeof(k));
    if (k.ajaib != AJAIB || k.versi != VERSI || k.ukuranEntri != sizeof(RingkasanSesi) ||
        k.kapasitas != KAPASITAS || k.kepala >= KAPASITAS || k.jumlah > KAPASITAS)
      return false;
    if (crc32(buf, sizeof(buf)) != crcFile) return false;
    memcpy(isi_, buf + sizeof(k), sizeof(isi_));
    kepala_ = k.kepala; jumlah_ = k.jumlah; hilang_ = k.hilang;
    for (int i = 0; i < jumlah_; i++) {       // pastikan string berakhir '\0'
      RingkasanSesi& e = isi_[(kepala_ + i) % KAPASITAS];
      e.id[sizeof(e.id) - 1] = 0; e.pekerja[sizeof(e.pekerja) - 1] = 0;
      e.label[sizeof(e.label) - 1] = 0; e.prediksi[sizeof(e.prediksi) - 1] = 0;
      e.alasan[sizeof(e.alasan) - 1] = 0;
    }
    return true;
  }
};

// ---------------------------------------------------------------------
// Implementasi LittleFS (hanya di ESP32)
// ---------------------------------------------------------------------
#ifdef ARDUINO
#include <LittleFS.h>
class PenyimpananLittleFS : public PenyimpananBerkas {
 public:
  bool mulai() { return LittleFS.begin(true); }   // format otomatis jika belum ada
  bool baca(const char* jalur, uint8_t* buf, size_t n) override {
    if (!LittleFS.exists(jalur)) return false;
    File f = LittleFS.open(jalur, "r");
    if (!f) return false;
    const bool ok = f.size() == n && f.read(buf, n) == n;
    f.close();
    return ok;
  }
  bool tulis(const char* jalur, const uint8_t* buf, size_t n) override {
    File f = LittleFS.open(jalur, "w");
    if (!f) return false;
    const bool ok = f.write(buf, n) == n;
    f.close();
    return ok;
  }
  bool ganti(const char* dari, const char* ke) override { return LittleFS.rename(dari, ke); }
  bool hapus(const char* jalur) override { return !LittleFS.exists(jalur) || LittleFS.remove(jalur); }
};
#endif
