# Metrik Edge Computing dan TinyML

Metrik wajib bagian 4.3 CLAUDE.md. Angka diisi dari hasil pengukuran sebenarnya; yang belum terukur ditandai **[menunggu]**.

## 1. Rasio reduksi data (dihitung dari kode)

| Data | Ukuran per sesi | Sumber |
|---|---|---|
| Sinyal mentah MAX30102 | 15 dtk × 50 sampel/dtk × 2 kanal (IR, Red) × 3 byte FIFO = **4.500 byte** | `BYTE_MENTAH_PER_SESI` di `fitur.h` |
| JSON ringkasan sesi ke Apps Script (contoh, kunci 32 karakter) | **312 byte** | `bangunJson()` di `kirim_sheets.h`, dicetak `firmware/test/uji_kirim_sheets.cpp` |
| Rasio | **14,4 : 1** (hemat 93,1%) | |

Ukuran JSON sebenarnya per sesi dicetak di Serial (`Sheets <id>: HTTP …, … byte`) dan di perintah `info`. Angka dari perangkat: **[menunggu Fase 5]**.

Blynk menerima ±7 pesan virtual pin per hasil sesi (V0–V4 + warna + event bila TIDAK AMAN), ditambah 2 pesan/detik selama 15 detik pengukuran. Tanpa edge computing, 750 sampel × 2 kanal per sesi harus dikirim ke cloud.

## 2. Waktu inferensi TinyML

Diukur dengan `micros()` sebagai rata-rata 1.000 panggilan `prediksiBeban(...)` (perintah Serial `info`).

| Besaran | Nilai |
|---|---|
| Waktu inferensi rata-rata (1.000 panggilan) | **[menunggu Fase 5]** µs |
| Waktu olah sinyal per detik (`PengolahSinyal::analisis`, rata-rata / maks) | **[menunggu Fase 5]** µs |
| Perbandingan | inferensi ≈ … % dari waktu olah sinyal per detik |

## 3. Ukuran model

| Besaran | Nilai |
|---|---|
| Flash firmware dengan `klasifikasi.h` hasil Colab | **[menunggu Fase 2]** byte |
| Flash firmware dengan `klasifikasi.h` kosong (fungsi mengembalikan konstanta) | **[menunggu Fase 2]** byte |
| Selisih = ukuran model | **[menunggu Fase 2]** byte |
| Jumlah simpul pohon (utama + cadangan) | **[menunggu Fase 2]** |

Referensi: firmware lengkap dengan model sementara (3 simpul) = 1.147.571 byte flash (87% partisi 1,25 MB), RAM global 83.020 byte (25%).

## 4. Uji ketahanan offline

Prosedur: matikan hotspot/router → ambil 3 sesi (OLED menampilkan `DISIMPAN`, `Q:3`) → nyalakan lagi → ketiga sesi harus muncul di Sheets **tanpa duplikat**.

| Langkah | Hasil |
|---|---|
| Uji di komputer (mock): 3 sesi offline, kiriman ke-2 gagal, kiriman ke-3 "diproses server tetapi klien timeout" | 3 baris tersimpan, urutan benar, 1 kiriman ulang ditolak server sebagai `DUPLIKAT` (`firmware/test/uji_antrean.cpp`) |
| Uji mati listrik di tengah penulisan antrean (14 titik potong) | file antrean tetap valid, isi sebelum gagal utuh |
| Uji di perangkat | **[menunggu Fase 5]** |
