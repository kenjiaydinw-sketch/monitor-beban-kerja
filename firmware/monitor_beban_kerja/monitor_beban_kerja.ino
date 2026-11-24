// =====================================================================
// Sistem Monitoring Beban Kerja Fisiologis Pekerja Agroindustri
// ESP32 DevKit V1 + MAX30102 + OLED SSD1306  —  Edge + TinyML + IoT
//
// Lapisan (satu file .h = satu tanggung jawab):
//   perception : sensor_max30102.h, tampilan.h
//   edge       : pengolahan.h → fitur.h → klasifikasi.h (TinyML) → keputusan.h, pekerja.h
//   network    : jaringan.h, antrean.h, kirim_blynk.h, kirim_sheets.h   (Fase 3–4)
// File ini berisi kelas Monitor (mesin keadaan) + setup()/loop().
// =====================================================================
#include "config.h"
#include <Wire.h>
#include "sensor_max30102.h"
#include "tampilan.h"
#include "pengolahan.h"
#include "fitur.h"
#include "klasifikasi.h"
#include "keputusan.h"
#include "pekerja.h"

SensorMax30102 sensor;
Tampilan tampilan;
ManajerPekerja pekerja;

// ---------------------------------------------------------------------
// Kelas Monitor: mesin keadaan pengukuran (bagian 6.2)
//   MENUNGGU → PEMANASAN (5 dtk) → MENGUKUR (15 dtk) → INFERENSI → HASIL
//   jari lepas / sinyal buruk → GAGAL ; sensor tak terbaca → SENSOR_PUTUS
// ---------------------------------------------------------------------
class Monitor {
 public:
  static constexpr int SAMPEL_PEMANASAN = 5 * olah::FS;
  static constexpr uint32_t LAMA_HASIL_MS = 10000;   // setelah jari diangkat
  static constexpr uint32_t LAMA_GAGAL_MS = 2000;    // setelah jari diangkat

  void mulai() {
    memset(&layar_, 0, sizeof(layar_));
    salinTeks(label_, sizeof(label_), "-");
    keKeadaan(sensor.putus() ? K_SENSOR_PUTUS : K_MENUNGGU);
  }

  // Dipanggil tiap putaran loop: proses semua sampel baru + transisi berbasis waktu
  void perbarui() {
    const uint32_t t = millis();
    if (sensor.putus()) {
      if (keadaan_ != K_SENSOR_PUTUS) keKeadaan(K_SENSOR_PUTUS);
      if (t - tCobaSensor_ >= 1000) {
        tCobaSensor_ = t;
        if (sensor.cobaPulihkan()) { Serial.println(F("Sensor terbaca kembali.")); keKeadaan(K_MENUNGGU); }
      }
      isiLayar();
      return;
    }
    uint32_t red, ir;
    while (sensor.ambilSampel(red, ir)) prosesSampel(red, ir);

    if (keadaan_ == K_HASIL && !jariAda_ && t - tJariLepas_ >= LAMA_HASIL_MS) keKeadaan(K_MENUNGGU);
    if (keadaan_ == K_GAGAL && !jariAda_ && t - tJariLepas_ >= LAMA_GAGAL_MS) keKeadaan(K_MENUNGGU);
    if (pesanBarSampai_ && (int32_t)(t - pesanBarSampai_) >= 0) { layar_.pesanBar[0] = 0; pesanBarSampai_ = 0; }
    isiLayar();
  }

  // true hanya saat TIDAK ada jari → boleh menjalankan proses jaringan yang memblokir
  bool bolehJaringanBerat() const {
    return !jariAda_ && keadaan_ != K_PEMANASAN && keadaan_ != K_MENGUKUR;
  }

  // Dipanggil setelah proses yang memblokir: FIFO sensor sudah dikosongkan,
  // maka deteksi jari dimulai ulang (pemanasan selalu dari awal).
  void setelahBlokir() {
    jumBlok_ = 0; nBlok_ = 0; rendahBeruntun_ = 0;
    if (keadaan_ == K_PEMANASAN || keadaan_ == K_MENGUKUR) keKeadaan(K_MENUNGGU);
  }

  // Ambil sesi yang baru selesai (sekali saja)
  bool ambilSesiBaru(RingkasanSesi& r) {
    if (!sesiBaru_) return false;
    r = sesi_; sesiBaru_ = false;
    return true;
  }

  // Nilai per detik saat mengukur (untuk Blynk V0/V1); sekali per detik
  bool ambilDetikBaru(float& bpm, float& spo2, uint8_t& detik) {
    if (!detikBaru_) return false;
    detikBaru_ = false;
    bpm = layar_.bpm; spo2 = layar_.spo2; detik = layar_.detikUkur;
    return true;
  }

  void tampilkanPesanBar(const char* pesan, uint32_t lamaMs) {
    salinTeks(layar_.pesanBar, sizeof(layar_.pesanBar), pesan);
    pesanBarSampai_ = millis() + lamaMs;
    if (pesanBarSampai_ == 0) pesanBarSampai_ = 1;
  }

  void aturStatusJaringan(bool wifi, bool blynk, uint8_t antrean) {
    layar_.wifiOk = wifi; layar_.blynkOk = blynk; layar_.antrean = antrean;
  }

  void aturLabel(const char* l) { salinTeks(label_, sizeof(label_), l); }
  const char* label() const { return label_; }
  uint8_t keadaan() const { return keadaan_; }
  const char* namaKeadaan() const {
    static const char* nama[] = {"MENUNGGU", "PEMANASAN", "MENGUKUR", "INFERENSI", "HASIL", "GAGAL", "SENSOR_PUTUS"};
    return nama[keadaan_];
  }
  bool jariAda() const { return jariAda_; }
  uint32_t nomorSesi() const { return nomorSesi_; }
  uint32_t waktuAnalisisRataUs() const { return nAnalisis_ ? (uint32_t)(jumUsAnalisis_ / nAnalisis_) : 0; }
  uint32_t waktuAnalisisMaksUs() const { return maksUsAnalisis_; }
  uint32_t waktuInferensiTerakhirUs() const { return usInferensi_; }

  // Penyedia jam (NTP) — diisi lapisan jaringan; 0 jika belum tersinkron
  uint32_t (*sumberWaktu)() = nullptr;

 private:
  uint8_t keadaan_ = K_MENUNGGU;
  PengolahSinyal olah_;
  FilterMedian5 filter_;
  PengumpulSesi kumpul_;
  RingkasanSesi sesi_;
  DataLayar layar_;
  bool sesiBaru_ = false, detikBaru_ = false;
  char label_[8];
  uint32_t nomorSesi_ = 0;

  // deteksi jari
  bool jariAda_ = false, jariPernahLepas_ = false;
  double jumBlok_ = 0; int nBlok_ = 0; int rendahBeruntun_ = 0;
  uint32_t tJariLepas_ = 0, tCobaSensor_ = 0, pesanBarSampai_ = 0;

  int sampelFase_ = 0;     // sampel sejak awal fase (pemanasan/mengukur)
  uint8_t detik_ = 0;
  uint8_t kodeAlasan_ = AL_TANPA_ATURAN;

  // metrik edge
  uint64_t jumUsAnalisis_ = 0; uint32_t nAnalisis_ = 0, maksUsAnalisis_ = 0, usInferensi_ = 0;

  void keKeadaan(uint8_t k) {
    keadaan_ = k;
    sampelFase_ = 0;
    if (k == K_PEMANASAN) { olah_.reset(); filter_.reset(); kumpul_.reset(); }
    if (k == K_MENUNGGU || k == K_PEMANASAN) { layar_.bpm = layar_.spo2 = NAN; }
    if (k == K_HASIL || k == K_GAGAL) jariPernahLepas_ = !jariAda_;
  }

  void prosesSampel(uint32_t red, uint32_t ir) {
    // --- deteksi jari: rata-rata IR 1 detik > ambang; lepas jika 10 sampel beruntun rendah
    jumBlok_ += ir; nBlok_++;
    bool blokSelesai = false; float rataBlok = 0;
    if (nBlok_ >= olah::FS) { rataBlok = (float)(jumBlok_ / nBlok_); jumBlok_ = 0; nBlok_ = 0; blokSelesai = true; }
    if (ir < olah::AMBANG_JARI) rendahBeruntun_++; else rendahBeruntun_ = 0;
    const bool lepasBaru = jariAda_ && rendahBeruntun_ >= 10;
    if (lepasBaru) { jariAda_ = false; tJariLepas_ = millis(); jariPernahLepas_ = true; }
    const bool tempelBaru = !jariAda_ && blokSelesai && rataBlok > olah::AMBANG_JARI;
    if (tempelBaru) jariAda_ = true;

    switch (keadaan_) {
      case K_MENUNGGU:
        if (tempelBaru) keKeadaan(K_PEMANASAN);
        break;
      case K_HASIL:
      case K_GAGAL:
        if (tempelBaru && jariPernahLepas_) keKeadaan(K_PEMANASAN);   // sesi baru
        break;
      case K_PEMANASAN:
        if (!jariAda_) { keKeadaan(K_GAGAL); break; }
        olah_.tambahSampel(red, ir);
        if (++sampelFase_ >= SAMPEL_PEMANASAN) { keKeadaan(K_MENGUKUR); detik_ = 0; }
        break;
      case K_MENGUKUR:
        if (!jariAda_) { keKeadaan(K_GAGAL); break; }
        olah_.tambahSampel(red, ir);
        if (++sampelFase_ % olah::FS == 0) analisisDetik();
        break;
      default:
        break;
    }
  }

  void analisisDetik() {
    const uint32_t t0 = micros();
    const HasilDetik h = olah_.analisis();
    const uint32_t us = micros() - t0;
    jumUsAnalisis_ += us; nAnalisis_++; if (us > maksUsAnalisis_) maksUsAnalisis_ = us;

    filter_.masukkan(h);
    kumpul_.tambah(h);
    detik_++;
    layar_.bpm = filter_.bpm();
    layar_.spo2 = filter_.spo2();
    layar_.detikUkur = detik_;
    detikBaru_ = true;

    // Gagal lebih awal jika 5 detik valid sudah mustahil tercapai
    const int sisa = DURASI_SESI_DETIK - detik_;
    if (kumpul_.jumlahValidKasar() + sisa < MIN_DETIK_VALID) { keKeadaan(K_GAGAL); return; }
    if (detik_ >= DURASI_SESI_DETIK) inferensi();
  }

  // INFERENSI dalam satu putaran: fitur → TinyML → keputusan (bagian 6.2)
  void inferensi() {
    keKeadaan(K_INFERENSI);
    memset(&sesi_, 0, sizeof(sesi_));
    const Pekerja& p = pekerja.aktif();
    if (!kumpul_.hitung(sesi_, pekerja.dnIstirahat())) { keKeadaan(K_GAGAL); return; }
    nomorSesi_++;
    buatIdSesi(sesi_.id, sizeof(sesi_.id), KODE_ALAT, pekerja.nomorBoot(), nomorSesi_);
    sesi_.waktuEpoch = sumberWaktu ? sumberWaktu() : 0;
    salinTeks(sesi_.pekerja, sizeof(sesi_.pekerja), p.kode);
    salinTeks(sesi_.label, sizeof(sesi_.label), label_);

    const uint32_t t0 = micros();
    const char* pred = prediksiBeban(sesi_.bpm, sesi_.bpmSd, sesi_.deltaBpm);   // TinyML
    usInferensi_ = micros() - t0;
    salinTeks(sesi_.prediksi, sizeof(sesi_.prediksi), pred);

    kodeAlasan_ = terapkanKeputusan(sesi_, pekerja.dnIstirahat(), p.usia, p.jenisKelamin);
    if (pekerja.perbaruiOtomatis(sesi_.prediksi, sesi_.bpm))
      Serial.printf("DN istirahat %s diperbarui: %.1f\n", p.kode, pekerja.dnIstirahat());

    layar_.bpm = sesi_.bpm;
    layar_.spo2 = sesi_.spo2;
    layar_.cvl = sesi_.cvl;
    layar_.status = sesi_.status;
    salinTeks(layar_.alasan, sizeof(layar_.alasan), TABEL_ALASAN[kodeAlasan_].singkat);
    for (int i = 0; i < 7 && sesi_.prediksi[i]; i++) layar_.beban[i] = (char)toupper(sesi_.prediksi[i]);
    layar_.beban[strlen(sesi_.prediksi) < 7 ? strlen(sesi_.prediksi) : 7] = 0;
    sesiBaru_ = true;
    keKeadaan(K_HASIL);
  }

  void isiLayar() {
    layar_.keadaan = keadaan_;
    salinTeks(layar_.pekerja, sizeof(layar_.pekerja), pekerja.aktif().kode);
    if (keadaan_ == K_PEMANASAN) {
      const int sisa = (SAMPEL_PEMANASAN - sampelFase_ + olah::FS - 1) / olah::FS;
      layar_.hitungMundur = (uint8_t)(sisa < 1 ? 1 : sisa);
    }
    layar_.katDetak = kategoriDetak(layar_.bpm);
    layar_.katSpo2 = kategoriSpo2(layar_.spo2);
    tampilan.atur(layar_);
  }
};

Monitor monitor;

// ---------------------------------------------------------------------
// Perintah Serial (bagian 7.3)
// ---------------------------------------------------------------------
void cetakBantuan() {
  Serial.println(F("Perintah: pekerja P01 | istirahat 68 | label ringan|sedang|berat|- | info | antrean | bantuan"));
}

// Waktu inferensi rata-rata dari 1.000 panggilan prediksiBeban (bagian 4.3)
float ukurWaktuInferensiUs() {
  volatile uint32_t pengaman = 0;
  const uint32_t t0 = micros();
  for (int i = 0; i < 1000; i++) {
    const float bpm = 55.0f + (i % 120);
    const char* p = prediksiBeban(bpm, (float)(i % 9), (i % 3) ? bpm - 65.0f : NAN);
    pengaman += (uint8_t)p[0];
  }
  return (micros() - t0) / 1000.0f;
}

void cetakInfo() {
  const Pekerja& p = pekerja.aktif();
  Serial.println(F("===== INFO ALAT ====="));
  Serial.printf("Kode alat     : %s, boot ke-%lu, sesi %lu\n", KODE_ALAT, (unsigned long)pekerja.nomorBoot(), (unsigned long)monitor.nomorSesi());
  Serial.printf("Pekerja aktif : %s (usia %d, %c), DN istirahat %.1f\n", p.kode, p.usia, p.jenisKelamin, pekerja.dnIstirahat());
  Serial.printf("Label sesi    : %s\n", monitor.label());
  Serial.printf("Keadaan       : %s, jari %s\n", monitor.namaKeadaan(), monitor.jariAda() ? "ada" : "tidak ada");
  Serial.printf("Sensor        : %s, luapan FIFO %lu\n", sensor.putus() ? "PUTUS" : "OK", (unsigned long)sensor.jumlahLuapan());
  Serial.printf("OLED          : %s\n", tampilan.siap() ? "OK" : "PUTUS");
  Serial.printf("Model TinyML  : %s, %d simpul\n", VERSI_MODEL, JUMLAH_SIMPUL_MODEL);
  Serial.printf("Inferensi     : %.2f us rata-rata (1000 panggilan), sesi terakhir %lu us\n", ukurWaktuInferensiUs(), (unsigned long)monitor.waktuInferensiTerakhirUs());
  Serial.printf("Olah sinyal   : %lu us rata-rata, %lu us maks per detik\n", (unsigned long)monitor.waktuAnalisisRataUs(), (unsigned long)monitor.waktuAnalisisMaksUs());
  Serial.printf("Data mentah   : %lu byte per sesi\n", (unsigned long)BYTE_MENTAH_PER_SESI);
  Serial.printf("Memori bebas  : %lu byte\n", (unsigned long)ESP.getFreeHeap());
}

void prosesPerintah(char* baris) {
  char* cmd = strtok(baris, " \t\r\n");
  char* arg = strtok(nullptr, " \t\r\n");
  if (!cmd) return;
  for (char* c = cmd; *c; c++) *c = (char)tolower(*c);
  if (!strcmp(cmd, "pekerja") && arg) {
    const int i = ManajerPekerja::cariKode(arg);
    if (i >= 0 && pekerja.pilih(i)) Serial.printf("Pekerja aktif: %s\n", pekerja.aktif().kode);
    else Serial.println(F("Kode pekerja tidak ada di config.h"));
  } else if (!strcmp(cmd, "istirahat") && arg) {
    const float dn = atof(arg);
    if (dn >= 30 && dn <= 120) { pekerja.aturDnIstirahat(dn); Serial.printf("DN istirahat %s = %.1f\n", pekerja.aktif().kode, dn); }
    else Serial.println(F("DN istirahat harus 30–120"));
  } else if (!strcmp(cmd, "label") && arg) {
    if (!strcmp(arg, "ringan") || !strcmp(arg, "sedang") || !strcmp(arg, "berat") || !strcmp(arg, "-")) {
      monitor.aturLabel(arg); Serial.printf("Label sesi berikutnya: %s\n", arg);
    } else Serial.println(F("Label: ringan | sedang | berat | -"));
  } else if (!strcmp(cmd, "info")) {
    cetakInfo();
  } else {
    cetakBantuan();
  }
}

void bacaSerial() {
  static char buf[64]; static uint8_t n = 0;
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\n' || c == '\r') { if (n) { buf[n] = 0; prosesPerintah(buf); n = 0; } }
    else if (n < sizeof(buf) - 1) buf[n++] = c;
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println(F("\nMonitor Beban Kerja — edge + TinyML"));
  Wire.begin(PIN_SDA_SENSOR, PIN_SCL_SENSOR, FREKUENSI_I2C);
  Wire1.begin(PIN_SDA_OLED, PIN_SCL_OLED, FREKUENSI_I2C);
  pekerja.mulai();
  if (!tampilan.mulai(Wire1, ALAMAT_OLED)) Serial.println(F("OLED tidak terbaca (cek kabel / alamat)"));
  if (!sensor.mulai(Wire)) Serial.println(F("MAX30102 tidak terbaca (cek kabel)"));
  monitor.mulai();
  cetakBantuan();
  Serial.println(HEADER_CSV_SESI);
}

void loop() {
  sensor.bacaFifo();            // selalu, tiap putaran
  monitor.perbarui();           // mesin keadaan + pengolahan per detik
  tampilan.perbarui();          // maks ±10 fps
  bacaSerial();

  RingkasanSesi r;
  if (monitor.ambilSesiBaru(r)) {
    char baris[200];
    formatBarisCsv(r, baris, sizeof(baris));
    Serial.println(baris);
  }
}
