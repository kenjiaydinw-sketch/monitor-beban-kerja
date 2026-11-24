// =====================================================================
// sensor_max30102.h — LAPISAN PERCEPTION: driver MAX30102 (tanpa SparkFun)
//
// Membaca register FIFO langsung (hingga 32 sampel, dibaca per 16 sampel
// = 96 byte karena batas buffer I2C 128 byte).
// Konfigurasi (bagian 7.1):
//   0x08 = 0x30 : rata-rata 2 sampel + FIFO rollover
//   0x09 = 0x03 : mode SpO2 (LED merah + IR)
//   0x0A = 0x27 : ADC 4096 nA, 100 sps, lebar pulsa 411 µs (18 bit)
//   0x0C/0x0D = 0x3C : arus LED merah & IR
//   → efektif 50 sampel/detik
// Ketahanan: jika I2C gagal 3× beruntun → status putus; pulih otomatis
// lewat cobaPulihkan() (dipanggil tiap 1 detik oleh mesin keadaan).
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>

class SensorMax30102 {
 public:
  static constexpr uint8_t ALAMAT = 0x57;

  bool mulai(TwoWire& bus) {
    bus_ = &bus;
    return inisialisasi();
  }

  // Baca semua sampel baru di FIFO sensor ke buffer internal. Panggil tiap putaran loop.
  void bacaFifo() {
    if (putus_) return;
    uint8_t wr, rd, ovf;
    if (!bacaReg(REG_FIFO_WR, wr) || !bacaReg(REG_OVF, ovf) || !bacaReg(REG_FIFO_RD, rd)) {
      catatGagal();
      return;
    }
    int n = (wr - rd) & 0x1F;
    if (ovf > 0) { n = 32; jumlahLuapan_++; }
    while (n > 0) {
      const int ambil = n > 16 ? 16 : n;
      if (!bacaBlok(ambil)) { catatGagal(); return; }
      n -= ambil;
    }
    gagalBeruntun_ = 0;
  }

  // Ambil satu sampel dari buffer internal (urut waktu). false jika kosong.
  bool ambilSampel(uint32_t& red, uint32_t& ir) {
    if (ekor_ == kepala_) return false;
    red = bufRed_[ekor_];
    ir = bufIr_[ekor_];
    ekor_ = (ekor_ + 1) % UKURAN_BUF;
    return true;
  }

  // Kosongkan FIFO sensor + buffer internal (setelah proses jaringan yang memblokir)
  void kosongkanFifo() {
    kepala_ = ekor_ = 0;
    if (putus_) return;
    tulisReg(REG_FIFO_WR, 0);
    tulisReg(REG_OVF, 0);
    tulisReg(REG_FIFO_RD, 0);
  }

  bool putus() const { return putus_; }
  uint32_t jumlahLuapan() const { return jumlahLuapan_; }

  // Coba sambungkan ulang (sensor dicabut/dipasang lagi)
  bool cobaPulihkan() {
    if (!putus_) return true;
    return inisialisasi();
  }

 private:
  enum : uint8_t {
    REG_INT1 = 0x00, REG_INT2 = 0x01, REG_FIFO_WR = 0x04, REG_OVF = 0x05,
    REG_FIFO_RD = 0x06, REG_FIFO_DATA = 0x07, REG_FIFO_CFG = 0x08, REG_MODE = 0x09,
    REG_SPO2_CFG = 0x0A, REG_LED_RED = 0x0C, REG_LED_IR = 0x0D, REG_PART_ID = 0xFF
  };
  static constexpr int UKURAN_BUF = 128;

  TwoWire* bus_ = nullptr;
  bool putus_ = true;
  uint8_t gagalBeruntun_ = 0;
  uint32_t jumlahLuapan_ = 0;
  uint32_t bufRed_[UKURAN_BUF], bufIr_[UKURAN_BUF];
  int kepala_ = 0, ekor_ = 0;

  bool inisialisasi() {
    uint8_t id = 0;
    if (!bacaReg(REG_PART_ID, id) || id != 0x15) { putus_ = true; return false; }
    tulisReg(REG_MODE, 0x40);                 // reset
    delay(10);
    uint8_t m = 0x40;
    for (int i = 0; i < 10 && (m & 0x40); i++) { delay(2); bacaReg(REG_MODE, m); }
    bacaReg(REG_INT1, m); bacaReg(REG_INT2, m);   // hapus status interupsi
    bool ok = tulisReg(REG_FIFO_CFG, 0x30) && tulisReg(REG_MODE, 0x03) &&
              tulisReg(REG_SPO2_CFG, 0x27) && tulisReg(REG_LED_RED, 0x3C) &&
              tulisReg(REG_LED_IR, 0x3C);
    putus_ = !ok;
    gagalBeruntun_ = 0;
    kosongkanFifo();
    return ok;
  }

  void catatGagal() {
    if (++gagalBeruntun_ >= 3) putus_ = true;
  }

  bool tulisReg(uint8_t reg, uint8_t nilai) {
    bus_->beginTransmission(ALAMAT);
    bus_->write(reg);
    bus_->write(nilai);
    return bus_->endTransmission() == 0;
  }

  bool bacaReg(uint8_t reg, uint8_t& nilai) {
    bus_->beginTransmission(ALAMAT);
    bus_->write(reg);
    if (bus_->endTransmission(false) != 0) return false;
    if (bus_->requestFrom((int)ALAMAT, 1) != 1) return false;
    nilai = bus_->read();
    return true;
  }

  // Satu sampel mode SpO2 = 6 byte: Red (3 byte) lalu IR (3 byte), 18 bit
  bool bacaBlok(int nSampel) {
    bus_->beginTransmission(ALAMAT);
    bus_->write(REG_FIFO_DATA);
    if (bus_->endTransmission(false) != 0) return false;
    const int nByte = nSampel * 6;
    if (bus_->requestFrom((int)ALAMAT, nByte) != nByte) return false;
    for (int i = 0; i < nSampel; i++) {
      uint32_t r = ((uint32_t)bus_->read() << 16) | ((uint32_t)bus_->read() << 8) | bus_->read();
      uint32_t ir = ((uint32_t)bus_->read() << 16) | ((uint32_t)bus_->read() << 8) | bus_->read();
      const int berikut = (kepala_ + 1) % UKURAN_BUF;
      if (berikut == ekor_) ekor_ = (ekor_ + 1) % UKURAN_BUF;   // buffer penuh: buang tertua
      bufRed_[kepala_] = r & 0x3FFFF;
      bufIr_[kepala_] = ir & 0x3FFFF;
      kepala_ = berikut;
    }
    return true;
  }
};
