# Sistem Monitoring Beban Kerja Fisiologis Pekerja Agroindustri

**Berbasis IoT dan Machine Learning Terintegrasi Dashboard** — tugas akhir mata kuliah Algoritma dan Pemrograman Komputer, Teknik Industri Pertanian, IPB University.

Alat ini mengukur **detak jantung (BPM)** dan **saturasi oksigen (SpO2)** dari jari pekerja agroindustri (pekerja angkut, sortasi, pengeringan), lalu memutuskan apakah kondisinya **AMAN**, **WASPADA**, atau **TIDAK AMAN**. Keputusan langsung tampil di layar alat, di dashboard Blynk (web dan HP), dan setiap sesi tersimpan permanen di Google Sheets.

> ⚠️ **Prototipe tugas kuliah, bukan alat medis.** SpO2 belum dikalibrasi terhadap oximeter klinis (gunakan `KOREKSI_SPO2` di `config.h` setelah dibandingkan dengan oximeter jari).

![Arsitektur sistem](docs/arsitektur.svg)

## Tiga konsep utama

| Konsep | Di mana | Apa yang terjadi |
|---|---|---|
| **Edge computing** | ESP32 | Semua komputasi dari sinyal mentah sampai keputusan: filter, deteksi puncak, BPM & SpO2 per detik, fitur sesi 15 detik, aturan keselamatan. Keputusan tampil di OLED **tanpa menunggu internet**. Yang dikirim ke cloud hanya ringkasan sesi (±310 byte), bukan ±4.500 byte sinyal mentah. |
| **Machine learning (TinyML)** | `ml/` → `klasifikasi.h` | Pohon keputusan dilatih di Google Colab dengan dataset publik **PAMAP2** (validasi Leave-One-Subject-Out), lalu diekspor otomatis ke C++ dan dijalankan **di ESP32**. Prediksinya: intensitas `ringan` / `sedang` / `berat`. |
| **Internet of Things** | Wi-Fi → Blynk + Google Sheets | Blynk untuk tampilan real-time dan notifikasi HP; Google Sheets (lewat Apps Script) sebagai **basis data lifetime**. Jika Wi-Fi putus, sesi diantre di flash (LittleFS) dan dikirim ulang tanpa duplikat. |

## Cara kerja satu sesi

1. Pekerja menempelkan jari → **pemanasan 5 detik** → **pengukuran 15 detik** (BPM & SpO2 sementara tampil tiap detik).
2. ESP32 menghitung fitur sesi (`bpm`, `bpm_sd`, `delta_bpm` = BPM − DN istirahat), menjalankan **pohon keputusan** → `RINGAN/SEDANG/BERAT`.
3. Aturan keselamatan (SpO2 menurut WHO, bradikardia/takikardia, **%CVL** Manuaba & Vanwonterghem) → `AMAN/WASPADA/TIDAK AMAN` + alasan.
4. OLED menampilkan keputusan. Sesi masuk antrean, dikirim ke Blynk dan Google Sheets saat jari sudah diangkat.

## Perangkat keras

ESP32 DevKit V1 · sensor MAX30102 · OLED SSD1306 0,96" I2C. Tanpa buzzer dan LED. Dua bus I2C terpisah, 100 kHz:

| Modul | VIN/VCC | GND | SDA | SCL |
|---|---|---|---|---|
| MAX30102 (bus `Wire`) | 3V3 | GND | GPIO21 | GPIO22 |
| OLED SSD1306 (bus `Wire1`) | 3V3 | GND | GPIO18 | GPIO19 |

Lihat [docs/diagram_pengkabelan.svg](docs/diagram_pengkabelan.svg). Sambungkan berdasarkan **label** di modul (urutan pin bisa berbeda antarpenjual).

## Menjalankan sistem

### 1. Siapkan perangkat lunak
- Arduino IDE 2 / `arduino-cli`, core **esp32:esp32** (3.x), library **Adafruit SSD1306**, **Adafruit GFX**, **Blynk** (1.x). Driver MAX30102 sudah ditulis sendiri (tanpa library SparkFun).
  ```bash
  arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
  arduino-cli lib install "Adafruit SSD1306" "Adafruit GFX Library" "Blynk"
  ```

### 2. Siapkan cloud
- **Blynk:** ikuti [docs/blynk_setup.md](docs/blynk_setup.md) (template, datastream V0–V4, event `tidak_aman`, dashboard, device).
- **Google Sheets:** ikuti [cloud/README.md](cloud/README.md) (spreadsheet, Apps Script, kunci rahasia, deploy Web App).

### 3. Isi konfigurasi
Salin `firmware/monitor_beban_kerja/config.example.h` menjadi `config.h`, lalu isi Wi-Fi (**2,4 GHz**), Template ID/Name/Token Blynk, URL Web App, kunci rahasia, pin, dan daftar pekerja. `config.h` **tidak boleh** diunggah ke GitHub (sudah tercantum di `.gitignore`).

### 4. Unggah firmware
```bash
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/monitor_beban_kerja
arduino-cli board list                      # cari port COM ESP32
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32 firmware/monitor_beban_kerja
arduino-cli monitor -p COM5 -c baudrate=115200
```

### 5. Perintah Serial Monitor (115200 baud)
| Perintah | Fungsi |
|---|---|
| `pekerja P02` | pilih pekerja aktif (juga bisa lewat Menu Blynk V6 jika datastream lengkap) |
| `istirahat 68` | isi DN istirahat pekerja aktif (dibutuhkan untuk %CVL) |
| `label ringan` / `sedang` / `berat` / `-` | label sesi berikutnya untuk validasi alat |
| `info` | pengaturan, status Wi-Fi/Blynk/Sheets, isi antrean, **waktu inferensi TinyML**, memori |
| `antrean` | daftar sesi yang belum terkirim |

Setiap sesi mencetak satu baris CSV `SESI,id,waktu,pekerja,label,bpm,spo2,bpm_sd,delta_bpm,pi,n_valid,prediksi,cvl,status,alasan` (kolomnya sama dengan Google Sheets).

## Aturan keputusan (ringkas)

Keputusan akhir = tingkat tertinggi dari semua aturan yang berlaku:
- **SpO2** (WHO, 2011): ≥ 95% aman · 91–94% waspada · ≤ 90% tidak aman.
- **Detak lambat**: < 50 BPM tidak aman (bradikardia; Kusumoto dkk., 2018) · 50–59 waspada.
- **Saat aktivitas ringan** (prediksi ML = ringan): > 100 BPM tidak aman (takikardia; Page dkk., 2016).
- **Beban kerja %CVL** = 100 × (DN kerja − DN istirahat) / (DN maks − DN istirahat), dengan DN maks = 220 − usia (L) / 200 − usia (P): < 30% aman · 30–60% waspada · ≥ 60% tidak aman.

BPM > 100 setelah bekerja itu wajar. Karena itu aturan takikardia hanya berlaku saat prediksi ML = ringan; saat bekerja, penilaian memakai %CVL. Dengan cara ini **prediksi ML benar-benar dipakai** dalam keputusan.

## Struktur repositori

```
firmware/monitor_beban_kerja/   firmware Arduino (satu file .h = satu lapisan)
  sensor_max30102.h, tampilan.h                  perception
  pengolahan.h, fitur.h, klasifikasi.h,
  keputusan.h, pekerja.h                         edge processing + TinyML
  jaringan.h, antrean.h, kirim_blynk.h,
  kirim_sheets.h                                 network
firmware/test/                  uji di komputer (g++): sinyal PPG tiruan, aturan, OLED, antrean, JSON, kesetaraan TinyML
cloud/                          Google Apps Script + panduan deploy + uji
ml/                             notebook ML PAMAP2 (Colab), model, HASIL.md
analisis/                       notebook analisis riwayat Google Sheets (Colab)
docs/                           panduan Blynk, diagram, metrik edge, validasi, laporan, naskah video
```

## Pengujian di komputer

```bash
bash firmware/test/jalankan_uji.sh       # semua uji firmware (butuh g++)
node cloud/uji_lokal_apps_script.js      # logika Apps Script (mock)
python cloud/uji_web_app.py              # Web App asli (butuh URL di config.h)
```
Hasil uji algoritma (sinyal PPG tiruan): galat BPM maks 0,19 BPM pada 45–150 BPM, 0 dari 800 jendela derau murni menghasilkan BPM palsu, bias SpO2 ≤ 0,02%, tahan pergeseran baseline 1%.

## Jika ada masalah

| Gejala | Cek |
|---|---|
| OLED: "Sensor tidak terbaca" | kabel MAX30102 (SDA 21, SCL 22), header sudah disolder |
| Layar OLED kosong | kabel OLED (SDA 18, SCL 19), alamat 0x3C/0x3D di `config.h` |
| `WiFi:--` | SSID/sandi, jaringan harus **2,4 GHz** |
| `Blynk:--` | token, server region (`BLYNK_SERVER`), lihat [docs/blynk_setup.md](docs/blynk_setup.md) §8 |
| `Q:` terus bertambah | URL Web App & kunci (`info` menampilkan kode HTTP terakhir); setelah mengubah Apps Script, buat versi deployment baru |
| "Sinyal kurang stabil" | tempel jari diam, tekanan ringan, hindari cahaya langsung |

## Batasan

- Prototipe, bukan alat medis; SpO2 belum dikalibrasi.
- Model ML dilatih dari sensor dada (PAMAP2), sedangkan alat memakai sensor optik di jari (**pergeseran domain**). Karena itu fitur relatif `delta_bpm` diutamakan, dan alat divalidasi dengan sesi berlabel.
- PAMAP2 tidak memiliki data SpO2, jadi SpO2 hanya dipakai di aturan keselamatan, bukan sebagai fitur model.
- HTTPS memakai `setInsecure()` (sertifikat tidak diverifikasi); paket gratis Blynk menyimpan riwayat 1 minggu (riwayat lengkap ada di Sheets).

## Sumber

- Reiss, A. (2012). *PAMAP2 Physical Activity Monitoring* [Dataset]. UCI Machine Learning Repository. https://doi.org/10.24432/C5NW2H (CC BY 4.0).
- Reiss, A., & Stricker, D. (2012). Introducing a new benchmarked dataset for activity monitoring. *ISWC 2012*.
- World Health Organization. (2011). *Pulse Oximetry Training Manual*.
- Kusumoto, F. M., dkk. (2018). 2018 ACC/AHA/HRS guideline on the evaluation and management of patients with bradycardia.
- Page, R. L., dkk. (2016). 2015 ACC/AHA/HRS guideline for the management of adult patients with supraventricular tachycardia.
- Manuaba, A., & Vanwonterghem, K. Klasifikasi beban kardiovaskular (%CVL).
