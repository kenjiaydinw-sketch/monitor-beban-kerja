// uji_kirim_sheets.cpp — JSON untuk Apps Script, arti balasan, rasio reduksi data
#include "uji.h"
#include "../monitor_beban_kerja/kirim_sheets.h"

static RingkasanSesi contoh() {
  RingkasanSesi r = {};
  salinTeks(r.id, sizeof(r.id), "MBK01-12-3");
  r.waktuEpoch = 1764000000u;
  salinTeks(r.pekerja, sizeof(r.pekerja), "P02");
  salinTeks(r.label, sizeof(r.label), "sedang");
  r.bpm = 112.34f; r.spo2 = 96.06f; r.bpmSd = 3.456f; r.deltaBpm = 44.3f; r.pi = 1.234f; r.nValid = 13;
  salinTeks(r.prediksi, sizeof(r.prediksi), "sedang");
  r.cvl = 38.06f; r.status = 1;
  salinTeks(r.alasan, sizeof(r.alasan), "Beban kerja perlu perbaikan");
  return r;
}

int main() {
  printf("-- JSON --\n");
  char b[480];
  RingkasanSesi r = contoh();
  size_t n = bangunJson(r, "rahasia123", b, sizeof(b));
  const char* harap =
      "{\"kunci\":\"rahasia123\",\"id\":\"MBK01-12-3\",\"waktu_perangkat\":1764000000,\"pekerja\":\"P02\","
      "\"label\":\"sedang\",\"bpm\":112.3,\"spo2\":96.1,\"bpm_sd\":3.46,\"delta_bpm\":44.3,\"pi\":1.23,"
      "\"n_valid\":13,\"prediksi\":\"sedang\",\"cvl\":38.1,\"status\":1,"
      "\"alasan\":\"Beban kerja perlu perbaikan\",\"versi_model\":\"" VERSI_MODEL "\"}";
  CEK_SAMA_STR(b, harap);
  CEK(n == strlen(harap), "panjang %zu", n);

  // NAN → null, waktu 0 → null, escape tanda kutip & backslash
  r.deltaBpm = NAN; r.cvl = NAN; r.spo2 = NAN; r.waktuEpoch = 0;
  salinTeks(r.label, sizeof(r.label), "a\"b\\c");
  bangunJson(r, "k", b, sizeof(b));
  CEK(strstr(b, "\"delta_bpm\":null") && strstr(b, "\"cvl\":null") && strstr(b, "\"spo2\":null"), "NAN → null: %s", b);
  CEK(strstr(b, "\"waktu_perangkat\":null") != nullptr, "epoch 0 → null");
  CEK(strstr(b, "\"label\":\"a\\\"b\\\\c\"") != nullptr, "escape: %s", b);

  // Buffer kecil: tidak meluap, tetap diakhiri '\0', panjang sebenarnya dilaporkan
  char kecil[20];
  size_t nk = bangunJson(contoh(), "rahasia123", kecil, sizeof(kecil));
  CEK(nk > sizeof(kecil) && strlen(kecil) == sizeof(kecil) - 1, "buffer kecil aman");

  // Kasus terpanjang yang mungkin harus muat di buffer firmware (480 byte)
  RingkasanSesi p = contoh();
  memset(p.id, 'X', sizeof(p.id) - 1); p.id[sizeof(p.id) - 1] = 0;
  memset(p.alasan, '"', sizeof(p.alasan) - 1); p.alasan[sizeof(p.alasan) - 1] = 0;   // semua perlu escape
  p.bpm = -1234567.0f; p.cvl = -1234567.0f;
  size_t np = bangunJson(p, "kunci-rahasia-yang-cukup-panjang-48-karakter-xx", b, sizeof(b));
  CEK(np < sizeof(b), "kasus terpanjang %zu byte muat di 480", np);

  printf("-- Balasan Apps Script --\n");
  CEK(nilaiHasilSheets(302, artikanBalasan("")) == KIRIM_OK, "302 tanpa isi = berhasil");
  CEK(nilaiHasilSheets(200, artikanBalasan("TERSIMPAN")) == KIRIM_OK, "TERSIMPAN");
  CEK(nilaiHasilSheets(200, artikanBalasan("DUPLIKAT")) == KIRIM_OK, "DUPLIKAT = sudah ada = berhasil");
  CEK(nilaiHasilSheets(200, artikanBalasan("DITOLAK: kunci salah")) == KIRIM_GAGAL, "kunci salah → simpan & coba lagi");
  CEK(nilaiHasilSheets(200, artikanBalasan("DITOLAK: bpm di luar rentang")) == KIRIM_OK, "data invalid → dibuang");
  CEK(nilaiHasilSheets(-1, artikanBalasan("")) == KIRIM_GAGAL, "timeout/koneksi gagal");
  CEK(nilaiHasilSheets(500, artikanBalasan("")) == KIRIM_GAGAL, "HTTP 500");
  CEK(nilaiHasilSheets(200, artikanBalasan("SIBUK")) == KIRIM_GAGAL, "SIBUK (lock gagal) → coba lagi");
  CEK(nilaiHasilSheets(200, artikanBalasan("<!DOCTYPE html>")) == KIRIM_GAGAL, "halaman galat → coba lagi");

  printf("-- Rasio reduksi data (bagian 4.3) --\n");
  RingkasanSesi c = contoh();
  const size_t nJson = bangunJson(c, "0123456789abcdef0123456789abcdef", b, sizeof(b));   // kunci 32 karakter
  printf("   mentah %u byte vs JSON %zu byte → rasio %.1f : 1 (hemat %.1f%%)\n",
         (unsigned)BYTE_MENTAH_PER_SESI, nJson, (double)BYTE_MENTAH_PER_SESI / nJson,
         100.0 * (1.0 - (double)nJson / BYTE_MENTAH_PER_SESI));
  CEK(nJson < BYTE_MENTAH_PER_SESI, "JSON lebih kecil dari data mentah");
  return ringkasanUji("uji_kirim_sheets");
}
