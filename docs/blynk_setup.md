# Panduan Penyiapan Blynk IoT

Blynk dipakai sebagai **dashboard real-time** (web dan HP): nilai detak jantung dan SpO2 saat mengukur, status keselamatan berwarna, prediksi intensitas beban kerja dari TinyML, %CVL, dan notifikasi saat TIDAK AMAN. Riwayat Blynk gratis hanya **1 minggu**; riwayat lebih lama ada di Google Sheets (`cloud/README.md`).

> Batas paket Free (halaman harga Blynk, diakses 24 Nov 2026): 5 perangkat, 100.000 pesan/bulan, riwayat 1 minggu, 5 event. Batas datastream per template tidak dicantumkan. Sebagian akun gratis hanya boleh **5 datastream**. Karena itu dashboard dibuat bertingkat: **inti V0–V4 (wajib)** dan **tambahan V5–V9 (opsional)**.

## 1. Buat akun
Buka <https://blynk.cloud> → *Sign up* → konfirmasi email → login.

## 2. Buat Template
*Developer Zone → My Templates → + New Template*:
- Name: **Monitor Beban Kerja**
- Hardware: **ESP32**
- Connection Type: **WiFi**

Klik *Done*.

## 3. Buat datastream (Template → Datastreams → + New Datastream → Virtual Pin)

| Pin | Nama | Tipe data | Satuan | Min–Maks | Desimal | Tingkat |
|---|---|---|---|---|---|---|
| V0 | Detak Jantung | Double | BPM | 0–220 | #.# | Inti |
| V1 | SpO2 | Double | % | 0–100 | #.# | Inti |
| V2 | Status Keselamatan | String | – | – | – | Inti |
| V3 | Intensitas Beban Kerja (ML) | String | – | – | – | Inti |
| V4 | %CVL | Double | % | 0–120 | # | Inti |
| V5 | Info Alat | String | – | – | – | Tambahan |
| V6 | Pilih Pekerja | Integer | – | 0–2 | – | Tambahan |
| V7 | Kategori Detak | String | – | – | – | Tambahan |
| V8 | Kategori SpO2 | String | – | – | – | Tambahan |
| V9 | Kualitas Sinyal (PI) | Double | % | 0–10 | #.## | Tambahan |

- **Penting (konsol Blynk versi 2026):** bagian *History* pada form datastream bawaannya **"Last Value"**, artinya riwayat **tidak disimpan** dan Chart akan kosong. Untuk V0, V1, dan V4 pilih **"1 Minute AVG"** (opsi *High-Resolution (RAW)* bertanda oranye = paket berbayar).
- Satuan BPM belum ada di daftar bawaan: ketik `BPM` di kolom *Unit* lalu pilih *Create new unit: BPM*. Untuk V1, V4, V9 pilih satuan bawaan **Percentage (%)**.
- Nama datastream (*Datastream name*) tidak boleh berisi tanda kurung. Tulis `Intensitas Beban Kerja ML` dan `Kualitas Sinyal PI`, lalu isi **Display Name** dengan versi bertanda kurung.
- Coba buat datastream ke-6 (V5). **Jika Blynk menolak**, akun Anda dibatasi 5 datastream: biarkan `#define BLYNK_DATASTREAM_LENGKAP 0` di `config.h`. Jika berhasil, buat V5–V9 lalu ubah menjadi `1`.

## 4. Buat event notifikasi
*Template → Events & Notifications → + Add New Event*:
- Event name: **Tidak Aman**, Event code: **`tidak_aman`** (harus sama persis)
- Type: **Critical**
- Tab *Notifications*: aktifkan *Enable notifications* → *Push notifications* ke pemilik perangkat.
- Bagian *Limits*: ubah "Event will be sent to user only once per" dari **1 hour** (bawaan) menjadi **1 minute**. Dengan bawaan 1 jam, sesi TIDAK AMAN kedua dalam satu jam tidak akan memunculkan notifikasi.

Firmware mengirim satu event per sesi TIDAK AMAN, misalnya `P02: Perlu tindakan segera (BPM 165, SpO2 96%)`.

## 5. Susun Web Dashboard (Template → Web Dashboard → Edit)

1. Baris 1: **Gauge "Detak Jantung"** (V0, 40–200). Warna: < 50 merah, 50–59 kuning, 60–100 hijau, > 100 kuning. **Gauge "SpO2"** (V1, 80–100). Warna: ≤ 90 merah, 91–94 kuning, ≥ 95 hijau.
2. Baris 2: **Label "Status Keselamatan"** (V2, ukuran besar). Warna diatur otomatis oleh firmware lewat `setProperty`: hijau `#23C48E`, kuning `#ED9D00`, merah `#D3435C`. **Label "Intensitas Beban Kerja (ML)"** (V3).
3. Baris 3: **Gauge "%CVL"** (V4, 0–120; zona 30/60/80/100) dan, jika ada, **Label "Info Alat"** (V5).
4. Baris 4: **Chart** berisi V0, V1, V4; rentang 1 jam, 1 hari, 1 minggu. Tulis keterangan: *"Riwayat lebih dari 1 minggu ada di Google Sheets."*
5. (Tambahan) **Menu "Pilih Pekerja"** (V6, item P01, P02, P03), label V7 & V8, nilai V9.
6. Status online/offline perangkat tampil otomatis di bagian atas dashboard.

Cara mengatur zona warna gauge: aktifkan *Change color based on value* → klik ikon pensil di samping bar gradien → klik bar untuk menambah titik warna → isi angka di kotak `≥` dan pilih warna dari palet → klik ikon *Switch gradient type* agar batas zona tegas (bukan gradasi halus). Bar teks bertingkat yang dipakai: Detak `≥40` merah, `≥50` oranye, `≥60` hijau, `≥101` oranye; SpO2 `≥80` merah, `≥91` oranye, `≥95` hijau; %CVL `≥0` hijau, `≥30` oranye, `≥60` merah.

Untuk Chart pakai widget **Custom Chart** (bisa berisi hingga 6 datastream sekaligus).

Klik **Save And Apply** (perubahan template langsung diterapkan ke device).

## 6. Mobile dashboard (di aplikasi Blynk IoT di HP)
Pasang **Blynk IoT** dari Play Store/App Store → login dengan akun yang sama → buka template **Monitor Beban Kerja** (ikon kunci inggris) → tambahkan widget dengan susunan seperti web dashboard (Gauge V0, V1, V4; Value/Label V2, V3; SuperChart V0, V1, V4). Izinkan notifikasi dari aplikasi Blynk agar event `tidak_aman` muncul di HP.

## 7. Buat Device
*Devices → + New Device → From template → Monitor Beban Kerja* → beri nama **Alat Monitor 1** → *Create*. Blynk menampilkan tiga baris kode:

```cpp
#define BLYNK_TEMPLATE_ID "TMPL…"
#define BLYNK_TEMPLATE_NAME "Monitor Beban Kerja"
#define BLYNK_AUTH_TOKEN "…"
```

Salin ketiganya ke `firmware/monitor_beban_kerja/config.h` (menggantikan nilai contoh). **Jangan** menyalin token ke file lain atau ke GitHub.

## 8. Jika ESP32 tidak tersambung ke Blynk
Ketik `info` di Serial Monitor, lalu cek berturut-turut:
1. **Wi-Fi**: nama/sandi benar dan jaringan **2,4 GHz** (ESP32 tidak mendukung 5 GHz).
2. **Token**: sama dengan *Device → Device info*.
3. **Server region**: jika konsol Blynk menampilkan alamat seperti `sgp1.blynk.cloud`, isi `#define BLYNK_SERVER "sgp1.blynk.cloud"` di `config.h`.
4. Firmware mencoba sambung ulang tiap 30 detik, **hanya saat tidak ada jari di sensor**, supaya pengukuran tidak terganggu.

## Catatan stempel waktu
Sesi yang tersimpan di antrean offline dikirim ulang dengan stempel waktu aslinya (`Blynk.beginGroup(ms)`, tersedia di library Blynk 1.4.0). Jika jam belum tersinkron NTP, data dikirim tanpa stempel dan tercatat di Blynk pada waktu diterima. Waktu yang benar selalu ada di kolom `waktu_perangkat` Google Sheets.
