// uji_tampilan.cpp — semua teks OLED ≤ 21 karakter & tidak keluar layar 128×64
#define UJI_HOST 1
#include "uji.h"
#include "mock/Arduino.h"
#include "mock/Wire.h"
uint32_t g_millisTiruan = 0;
TwoWire Wire, Wire1;
#include "../monitor_beban_kerja/tampilan.h"
#include "../monitor_beban_kerja/keputusan.h"

static Tampilan t;

static void periksaLayar(const DataLayar& d, const char* nama) {
  t.gambar(d);
  auto& o = t.oledUji();
  CEK(!o.teks.empty(), "%s: layar kosong", nama);
  for (const auto& x : o.teks) {
    const int lebar = (int)x.s.size() * 6 * x.ukuran;
    CEK(x.s.size() <= 21, "%s: teks > 21 karakter: '%s'", nama, x.s.c_str());
    CEK(x.x >= 0 && x.x + lebar <= 128, "%s: '%s' keluar layar (x=%d, lebar=%d)", nama, x.s.c_str(), x.x, lebar);
    CEK(x.y >= 0 && x.y + 8 * x.ukuran <= 64, "%s: '%s' keluar bawah (y=%d)", nama, x.s.c_str(), x.y);
  }
}

static DataLayar dasar(uint8_t k) {
  DataLayar d; memset(&d, 0, sizeof(d));
  d.keadaan = k; d.bpm = 188; d.spo2 = 100;
  salinTeks(d.pekerja, sizeof(d.pekerja), "P03");
  d.cvl = NAN;
  return d;
}

int main() {
  t.mulai(Wire1, 0x3C);
  printf("-- Teks OLED --\n");
  DataLayar d = dasar(K_MENUNGGU);
  d.antrean = 50; periksaLayar(d, "menunggu Q:50");
  d.wifiOk = d.blynkOk = true; periksaLayar(d, "menunggu OK");

  d = dasar(K_PEMANASAN); d.hitungMundur = 5; periksaLayar(d, "pemanasan");

  const char* katD[] = {"BRADIKARDIA", "RENDAH", "NORMAL", "TAKIKARDIA", "--"};
  const char* katS[] = {"NORMAL", "RENDAH", "SANGAT RENDAH", "--"};
  for (const char* kd : katD)
    for (const char* ks : katS) {
      d = dasar(K_MENGUKUR); d.detikUkur = 15; d.katDetak = kd; d.katSpo2 = ks;
      periksaLayar(d, "mengukur");
    }
  d = dasar(K_MENGUKUR); d.bpm = NAN; d.spo2 = NAN; periksaLayar(d, "mengukur --");

  const char* beban[] = {"RINGAN", "SEDANG", "BERAT"};
  const float cvl[] = {NAN, 5, 42, 100, 120, 299};
  for (const char* b : beban)
    for (float c : cvl)
      for (int a = 0; a < JUMLAH_ALASAN; a++)
        for (uint8_t s = 0; s < 3; s++) {
          d = dasar(K_HASIL);
          salinTeks(d.beban, sizeof(d.beban), b);
          d.cvl = c; d.status = s;
          salinTeks(d.alasan, sizeof(d.alasan), TABEL_ALASAN[a].singkat);
          periksaLayar(d, "hasil");
        }
  const char* pesan[] = {"TERKIRIM", "DISIMPAN"};
  for (const char* p : pesan) {
    d = dasar(K_HASIL); salinTeks(d.beban, sizeof(d.beban), "SEDANG");
    salinTeks(d.pesanBar, sizeof(d.pesanBar), p);
    periksaLayar(d, p);
  }
  periksaLayar(dasar(K_GAGAL), "gagal");
  periksaLayar(dasar(K_SENSOR_PUTUS), "sensor putus");

  printf("-- Laju gambar ulang & pemulihan OLED --\n");
  Tampilan t2; t2.mulai(Wire1, 0x3C);
  auto& o = t2.oledUji();
  const int awal = o.jumlahDisplay;
  DataLayar x = dasar(K_MENGUKUR);
  for (int i = 0; i < 100; i++) {           // 1 detik, isi berubah tiap 10 ms
    g_millisTiruan += 10; x.detikUkur = (uint8_t)(i % 16); t2.atur(x); t2.perbarui();
  }
  const int n = o.jumlahDisplay - awal;
  CEK(n <= 11, "maks ±10 fps, tercatat %d", n);
  Wire1.perangkatAda = false;
  g_millisTiruan += 2100; t2.perbarui();
  CEK(!t2.siap(), "OLED putus terdeteksi");
  Wire1.perangkatAda = true;
  g_millisTiruan += 2100; t2.perbarui();
  CEK(t2.siap(), "OLED pulih otomatis");
  return ringkasanUji("uji_tampilan");
}
