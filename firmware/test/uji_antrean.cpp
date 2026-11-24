// uji_antrean.cpp — antrean offline dengan mock filesystem & mock HTTP (bagian 11.4)
//   urutan, penuh, mati listrik di tengah penulisan, pengiriman ulang tanpa duplikat
#include "uji.h"
#include "../monitor_beban_kerja/antrean.h"
#include <map>
#include <set>
#include <string>
#include <vector>

// ---------- Mock filesystem dengan simulasi mati listrik ----------
class FsTiruan : public PenyimpananBerkas {
 public:
  std::map<std::string, std::vector<uint8_t>> berkas;
  long sisaByteSebelumMati = -1;   // ≥ 0: listrik "mati" setelah n byte ditulis
  bool mati = false;
  bool renameMenimpa = true;       // false: meniru rename yang gagal jika tujuan ada
  int jumlahTulis = 0;

  bool baca(const char* j, uint8_t* buf, size_t n) override {
    auto it = berkas.find(j);
    if (it == berkas.end() || it->second.size() != n) return false;
    memcpy(buf, it->second.data(), n);
    return true;
  }
  bool tulis(const char* j, const uint8_t* buf, size_t n) override {
    if (mati) return false;
    jumlahTulis++;
    if (sisaByteSebelumMati >= 0 && (size_t)sisaByteSebelumMati < n) {
      berkas[j].assign(buf, buf + sisaByteSebelumMati);   // tulisan terpotong
      mati = true;
      return false;
    }
    berkas[j].assign(buf, buf + n);
    return true;
  }
  bool ganti(const char* a, const char* b) override {
    if (mati) return false;
    auto it = berkas.find(a);
    if (it == berkas.end()) return false;
    if (!renameMenimpa && berkas.count(b)) return false;
    berkas[b] = it->second;
    berkas.erase(a);
    return true;
  }
  bool hapus(const char* j) override {
    if (mati) return false;
    berkas.erase(j);
    return true;
  }
};

static RingkasanSesi sesi(int n) {
  RingkasanSesi r = {};
  snprintf(r.id, sizeof(r.id), "MBK01-1-%d", n);
  salinTeks(r.pekerja, sizeof(r.pekerja), "P01");
  salinTeks(r.label, sizeof(r.label), "-");
  salinTeks(r.prediksi, sizeof(r.prediksi), "ringan");
  salinTeks(r.alasan, sizeof(r.alasan), "Saturasi oksigen normal");
  r.bpm = 70.0f + n; r.spo2 = 97; r.bpmSd = 1; r.deltaBpm = NAN; r.pi = 1; r.nValid = 12;
  r.cvl = NAN;
  return r;
}

// ---------- Mock tujuan ----------
static bool g_blynkSiap = true, g_wifiSiap = true;
static std::vector<std::string> g_blynkDiterima;
static std::vector<std::string> g_sheetsBaris;      // isi "spreadsheet" (tanpa duplikat)
static std::set<std::string> g_sheetsId;
static int g_sheetsPanggilan = 0, g_duplikat = 0;
static std::vector<int> g_polaSheets;               // 0 ok, 1 gagal, 2 diproses-server-tapi-klien-timeout

static bool siapBlynk() { return g_blynkSiap; }
static bool siapSheets() { return g_wifiSiap; }
static HasilKirim kirimBlynk(const RingkasanSesi& r) {
  if (!g_blynkSiap) return KIRIM_TIDAK_SIAP;
  g_blynkDiterima.push_back(r.id);
  return KIRIM_OK;
}
// Server tiruan menerapkan cegah-duplikat berdasarkan id (seperti apps_script.gs)
static HasilKirim kirimSheets(const RingkasanSesi& r) {
  const int pola = g_sheetsPanggilan < (int)g_polaSheets.size() ? g_polaSheets[g_sheetsPanggilan] : 0;
  g_sheetsPanggilan++;
  if (pola == 1) return KIRIM_GAGAL;
  if (g_sheetsId.count(r.id)) g_duplikat++;
  else { g_sheetsId.insert(r.id); g_sheetsBaris.push_back(r.id); }
  return pola == 2 ? KIRIM_GAGAL : KIRIM_OK;
}

static void resetMock() {
  g_blynkSiap = g_wifiSiap = true;
  g_blynkDiterima.clear(); g_sheetsBaris.clear(); g_sheetsId.clear();
  g_sheetsPanggilan = 0; g_duplikat = 0; g_polaSheets.clear();
}

static void pasangTujuan(Antrean& q) {
  TujuanKirim b; b.siap = siapBlynk; b.kirim = kirimBlynk; b.memblokir = false;
  TujuanKirim s; s.siap = siapSheets; s.kirim = kirimSheets; s.memblokir = true;
  q.aturTujuan(b, s);
}

static Antrean q, q2;   // global: array besar

static void ujiUrutanDanPersistensi() {
  printf("-- Urutan & persistensi --\n");
  FsTiruan fs;
  q.mulai(&fs);
  CEK(q.jumlah() == 0, "antrean awal kosong");
  for (int i = 1; i <= 5; i++) q.tambah(sesi(i));
  CEK(q.jumlah() == 5, "jumlah 5");
  CEK_SAMA_STR(q.ambil(0).id, "MBK01-1-1");
  CEK_SAMA_STR(q.ambil(4).id, "MBK01-1-5");
  q.tandai(2, TERKIRIM_SHEETS);
  CEK(q.jumlah() == 5, "baru satu bit → belum dihapus");
  CEK(q.tandai(2, TERKIRIM_BLYNK), "dua bit → dihapus");
  CEK(q.jumlah() == 4 && q.cariId("MBK01-1-3") < 0, "entri 3 terhapus");
  // muat ulang dari "flash"
  q2.mulai(&fs);
  CEK(q2.jumlah() == 4, "setelah restart jumlah %d", q2.jumlah());
  CEK_SAMA_STR(q2.ambil(2).id, "MBK01-1-4");
  CEK(fabsf(q2.ambil(3).bpm - 75) < 1e-5 && isnan(q2.ambil(3).deltaBpm), "isi entri utuh");
  CEK(fs.berkas.count(Antrean::JALUR) == 1 && fs.berkas.count(Antrean::JALUR_TMP) == 0, "file .tmp sudah di-rename");
}

static void ujiPenuh() {
  printf("-- Antrean penuh --\n");
  FsTiruan fs;
  q.mulai(&fs);
  for (int i = 1; i <= 50; i++) q.tambah(sesi(i));
  q.tandai(q.cariId("MBK01-1-10"), TERKIRIM_SHEETS);   // hanya Blynk yang belum
  q.tambah(sesi(51));
  CEK(q.jumlah() == 50, "tetap 50");
  CEK(q.cariId("MBK01-1-10") < 0, "yang dihapus: tertua yang SUDAH terkirim ke Sheets");
  CEK(q.cariId("MBK01-1-1") == 0, "entri 1 (belum ke Sheets) tetap ada");
  CEK(q.hilang() == 0, "tidak ada yang hilang");
  q.tambah(sesi(52));
  CEK(q.cariId("MBK01-1-1") < 0 && q.hilang() == 1, "semua belum ke Sheets → tertua dibuang, hilang=1");
  CEK_SAMA_STR(q.ambil(49).id, "MBK01-1-52");
  // ring buffer melewati batas array tetap benar setelah restart
  for (int i = 53; i <= 120; i++) q.tambah(sesi(i));
  q2.mulai(&fs);
  CEK(q2.jumlah() == 50 && !strcmp(q2.ambil(0).id, "MBK01-1-71") && !strcmp(q2.ambil(49).id, "MBK01-1-120"),
      "ring setelah 120 sesi: %s … %s", q2.ambil(0).id, q2.ambil(49).id);
  CEK(q2.hilang() == 69, "hilang %u", (unsigned)q2.hilang());
}

static void ujiMatiListrik() {
  printf("-- Mati listrik di tengah penulisan --\n");
  int lolos = 0, total = 0;
  const size_t ukuran = 20 + sizeof(RingkasanSesi) * Antrean::KAPASITAS;
  for (long potong : {0L, 1L, 19L, 20L, 500L, (long)ukuran / 2, (long)ukuran - 1}) {
    for (int renameTimpa = 0; renameTimpa < 2; renameTimpa++) {
      FsTiruan fs; fs.renameMenimpa = renameTimpa;
      q.mulai(&fs);
      for (int i = 1; i <= 3; i++) q.tambah(sesi(i));
      fs.sisaByteSebelumMati = potong;
      q.tambah(sesi(4));                        // listrik mati saat menulis
      fs.mati = false; fs.sisaByteSebelumMati = -1;   // menyala lagi
      q2.mulai(&fs);
      total++;
      if (q2.jumlah() == 3 && !strcmp(q2.ambil(2).id, "MBK01-1-3")) lolos++;
      else printf("   potong %ld: jumlah %d\n", potong, q2.jumlah());
    }
  }
  CEK(lolos == total, "file tetap valid (isi sebelum gagal) %d/%d", lolos, total);
  // File rusak total → antrean kosong, tidak crash
  FsTiruan fs; fs.berkas[Antrean::JALUR] = std::vector<uint8_t>(ukuran, 0xAB);
  q2.mulai(&fs);
  CEK(q2.jumlah() == 0, "file sampah → antrean kosong");
  // Rename gagal setelah .tmp lengkap → .tmp dipakai sebagai cadangan
  FsTiruan fs2; q.mulai(&fs2); q.tambah(sesi(1)); q.tambah(sesi(2));
  fs2.berkas[Antrean::JALUR_TMP] = fs2.berkas[Antrean::JALUR];
  fs2.berkas.erase(Antrean::JALUR);
  q2.mulai(&fs2);
  CEK(q2.jumlah() == 2, "cadangan .tmp dimuat");
}

static void ujiKirimUlang() {
  printf("-- Pengiriman: offline → online tanpa duplikat --\n");
  resetMock();
  FsTiruan fs;
  q.mulai(&fs);
  pasangTujuan(q);
  uint32_t t = 100000;
  // Wi-Fi & Blynk mati: 3 sesi diambil (uji ketahanan offline bagian 4.3)
  g_blynkSiap = g_wifiSiap = false;
  for (int i = 1; i <= 3; i++) q.tambah(sesi(i));
  for (int k = 0; k < 10; k++, t += 2000) CEK(!q.kirimSatuEntri(t).dicoba, "offline: tidak ada percobaan");
  CEK(q.jumlah() == 3, "3 sesi tersimpan");
  // Online lagi; panggilan ke-2 gagal, ke-3 "diproses server tapi klien timeout"
  g_blynkSiap = g_wifiSiap = true;
  g_polaSheets = {0, 1, 2, 0, 0, 0, 0};
  int putaran = 0;
  while (q.jumlah() > 0 && putaran < 200) { q.kirimSatuEntri(t); t += 1000; putaran++; }
  CEK(q.jumlah() == 0, "antrean kosong setelah online (sisa %d)", q.jumlah());
  CEK(g_sheetsBaris.size() == 3, "Sheets berisi %zu baris", g_sheetsBaris.size());
  CEK(g_sheetsBaris[0] == "MBK01-1-1" && g_sheetsBaris[2] == "MBK01-1-3", "urutan Sheets terjaga");
  CEK(g_duplikat == 1, "server menolak 1 kiriman ulang sebagai DUPLIKAT (%d)", g_duplikat);
  CEK(g_blynkDiterima.size() == 3, "Blynk menerima %zu", g_blynkDiterima.size());
}

static void ujiJedaBertingkat() {
  printf("-- Jeda percobaan ulang 2 → 10 → 30 → 60 dtk --\n");
  resetMock();
  FsTiruan fs;
  q.mulai(&fs, TERKIRIM_SHEETS);   // Blynk tidak aktif
  pasangTujuan(q);
  q.tambah(sesi(1));
  CEK(q.ambil(0).terkirim == TERKIRIM_BLYNK, "tujuan nonaktif langsung dianggap terkirim");
  g_polaSheets = {1, 1, 1, 1, 1, 0};
  uint32_t t = 0;
  std::vector<uint32_t> waktuCoba;
  for (; t < 400000 && q.jumlah() > 0; t += 500) {
    HasilPutaran h = q.kirimSatuEntri(t);
    if (h.dicoba) { waktuCoba.push_back(t); CEK(h.memblokir, "Sheets ditandai memblokir"); }
  }
  CEK(waktuCoba.size() == 6, "6 percobaan (%zu)", waktuCoba.size());
  const uint32_t harap[] = {2000, 10000, 30000, 60000, 60000};
  for (size_t i = 1; i < waktuCoba.size() && i <= 5; i++)
    CEK(waktuCoba[i] - waktuCoba[i - 1] == harap[i - 1], "jeda ke-%zu = %u ms", i, waktuCoba[i] - waktuCoba[i - 1]);
  // Batas 1 entri per 2 detik
  resetMock();
  FsTiruan fs2; q.mulai(&fs2); pasangTujuan(q);
  for (int i = 1; i <= 5; i++) q.tambah(sesi(i));
  int dicoba = 0;
  for (uint32_t u = 0; u < 4000; u += 100) dicoba += q.kirimSatuEntri(50000 + u).dicoba;
  CEK(dicoba == 2, "maks 1 entri per 2 detik (dicoba %d dalam 4 dtk)", dicoba);
  // Blynk putus tidak menghalangi Sheets entri berikutnya
  resetMock();
  FsTiruan fs3; q.mulai(&fs3); pasangTujuan(q);
  q.tambah(sesi(1)); q.tandai(0, TERKIRIM_SHEETS);   // entri 1 hanya menunggu Blynk
  q.tambah(sesi(2));
  g_blynkSiap = false;
  q.kirimSatuEntri(90000);
  CEK(g_sheetsBaris.size() == 1 && g_sheetsBaris[0] == "MBK01-1-2", "Sheets tetap jalan saat Blynk putus");
}

int main() {
  printf("   ukuran RingkasanSesi = %zu byte\n", sizeof(RingkasanSesi));
  ujiUrutanDanPersistensi();
  ujiPenuh();
  ujiMatiListrik();
  ujiKirimUlang();
  ujiJedaBertingkat();
  return ringkasanUji("uji_antrean");
}
