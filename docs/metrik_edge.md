# Metrik Edge Computing dan TinyML

Metrik edge computing dan TinyML yang wajib dilaporkan. Semua angka diisi dari hasil pengukuran sebenarnya (25 Nov 2026).

## 1. Rasio reduksi data (dihitung dari kode)

| Data | Ukuran per sesi | Sumber |
|---|---|---|
| Sinyal mentah MAX30102 | 15 dtk × 50 sampel/dtk × 2 kanal (IR, Red) × 3 byte FIFO = **4.500 byte** | `BYTE_MENTAH_PER_SESI` di `fitur.h` |
| JSON ringkasan sesi ke Apps Script (contoh, kunci 32 karakter) | **312 byte** | `bangunJson()` di `kirim_sheets.h`, dicetak `firmware/test/uji_kirim_sheets.cpp` |
| Rasio | **14,4 : 1** (hemat 93,1%) | |

Ukuran JSON sebenarnya per sesi dicetak di Serial (`Sheets <id>: HTTP …, … byte`) dan di perintah `info`. Angka dari perangkat (25 Nov 2026, 3 sesi asli `MBK01-5-1..3`): **295 / 301 / 298 byte** → rasio **15,0–15,3 : 1** (hemat ±93,4%).

Blynk menerima ±7 pesan virtual pin per hasil sesi (V0–V4 + warna + event bila TIDAK AMAN), ditambah 2 pesan/detik selama 15 detik pengukuran. Tanpa edge computing, 750 sampel × 2 kanal per sesi harus dikirim ke cloud.

## 2. Waktu inferensi TinyML

Diukur dengan `micros()` sebagai rata-rata 1.000 panggilan `prediksiBeban(...)` (perintah Serial `info`).

| Besaran | Nilai |
|---|---|
| Waktu inferensi rata-rata (1.000 panggilan, model `dt3-pamap2-2026-11-25`) | **0,51 µs** |
| Waktu olah sinyal per detik (`PengolahSinyal::analisis`, rata-rata / maks) | **41.402 / 41.798 µs** |
| Perbandingan | inferensi ≈ **0,001%** dari waktu olah sinyal per detik (sekitar 80.000 kali lebih cepat) |

## 3. Ukuran model

| Besaran | Nilai |
|---|---|
| Flash firmware dengan `klasifikasi.h` hasil Colab | **1.149.699** byte |
| Flash firmware dengan `klasifikasi.h` kosong (fungsi mengembalikan konstanta) | **1.149.507** byte |
| Selisih = ukuran model | **192 byte** flash, 0 byte RAM tambahan |
| Jumlah simpul pohon | **15** (pohon utama berfitur `bpm`; pohon cadangan tidak diperlukan karena model tidak memakai `delta_bpm`) |

Referensi: firmware lengkap dengan model asli = 1.149.699 byte flash (87% partisi 1,25 MB), RAM global 83.020 byte (25%).

## 4. Uji ketahanan offline

Prosedur: matikan hotspot/router → ambil 3 sesi (OLED menampilkan `DISIMPAN`, `Q:3`) → nyalakan lagi → ketiga sesi harus muncul di Sheets **tanpa duplikat**.

| Langkah | Hasil |
|---|---|
| Uji di komputer (mock): 3 sesi offline, kiriman ke-2 gagal, kiriman ke-3 "diproses server tetapi klien timeout" | 3 baris tersimpan, urutan benar, 1 kiriman ulang ditolak server sebagai `DUPLIKAT` (`firmware/test/uji_antrean.cpp`) |
| Uji mati listrik di tengah penulisan antrean (14 titik potong) | file antrean tetap valid, isi sebelum gagal utuh |
| Kejadian nyata di perangkat (25 Nov 2026): 3 sesi diukur sebelum URL Sheets tersedia, alat dinyalakan ulang beberapa kali | antrean LittleFS bertahan (`Antrean dimuat: 3 entri` setelah upload ulang), lalu ketiganya terkirim: 1 `DUPLIKAT` (sudah masuk saat percobaan yang terbaca HTTP 400), 2 `TERSIMPAN`; antrean 0, hilang 0, tanpa baris ganda di Sheets |
| **Uji formal di perangkat (25 Nov 2026)**: hotspot dimatikan pengguna, 3 sesi diukur (`MBK01-16-1..3`, waktu perangkat 08.46, 08.48, 08.48), hotspot dinyalakan lagi | ketiganya masuk Sheets pada **08.49** (waktu server), urutan benar, **tanpa duplikat**, antrean 0, hilang 0. Kolom `waktu_perangkat` tetap menunjukkan waktu pengukuran sebenarnya → **LULUS** |
