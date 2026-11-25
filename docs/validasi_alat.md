# Validasi Alat dengan Data Asli

Validasi dilakukan pada 25 November 2026 dengan **3 orang × 3 kondisi** aktivitas. Data alat hanya dipakai untuk **menguji**, tidak untuk melatih model (model dilatih dari PAMAP2).

- **Sumber angka:** `analisis/Analisis_Riwayat_Sheets.ipynb`, dijalankan di Google Colab pada lembar `Data` Google Sheets (hasil di `analisis/hasil/`), dan `docs/data_validasi_pembanding.csv` (hitungan nadi manual).
- **Firmware:** sudah berisi perbaikan galat "setengah detak". Model `dt3-pamap2-2026-11-25`: BPM ≤ 93,94 → ringan; ≤ 136,33 → sedang; > 136,33 → berat.

## 1. Subjek dan prosedur

| Kode | Keterangan | Usia | Jenis kelamin | DN istirahat tersimpan |
|---|---|---|---|---|
| P01 | pengguna (penulis) | 21 | L | 68,1 |
| P02 | teman | 19 | L | 68,6 |
| P03 | teman | 19 | L | 68,4 |

| Label | Aktivitas sebelum diukur |
|---|---|
| `ringan` | duduk diam (P01 juga sesi istirahat 5 menit) |
| `sedang` | jalan biasa / angkat barang ringan ±2 menit |
| `berat` | naik turun tangga / *jumping jack* ±2 menit |

Setiap sesi: jari ditempel di sensor (5 detik pemanasan + 15 detik pengukuran) **segera setelah** aktivitas berhenti. Pada saat yang sama, nadi dihitung manual di leher selama 15 detik × 4 sebagai pembanding (resolusi ±4 BPM). Label dan pekerja diatur lewat Serial (`pekerja P0x`, `label …`).

## 2. Pembersihan dan koreksi data (transparan)

Lembar `Data` berisi 29 baris. Setelah pembersihan di notebook: **23 sesi**, **13 di antaranya berlabel**.

| Tindakan | Baris | Alasan |
|---|---|---|
| Dibuang | 5 baris `UJI` | uji Web App dari komputer |
| Dikecualikan | `MBK01-22-3` | galat setengah detak (42,7 BPM, nadi asli ±84) **sebelum** perbaikan firmware |
| Dikoreksi → P02 `ringan` | `MBK01-26-4` | operator lupa mengganti pekerja aktif (tercatat P01 `sedang`) |
| Dikoreksi → P03 `sedang` | `MBK01-27-2` | pekerja tertimpa P01 oleh sinkronisasi Menu V6 Blynk (bug, sudah diperbaiki) |

Data mentah di Sheets **tidak diubah**. Koreksi ditulis di notebook (`SESI_DIKECUALIKAN`, `KOREKSI_SESI`) beserta alasannya. Untuk sesi yang dikoreksi, `delta_bpm` dan `%CVL` dikosongkan karena dihitung perangkat dengan usia dan DN istirahat pekerja yang salah. Prediksi (hanya dari BPM) dan status tetap sah.

## 3. Akurasi detak jantung: alat vs nadi manual

| Sesi | Pekerja | Label | Alat (BPM) | Manual (BPM) | Selisih |
|---|---|---|---|---|---|
| MBK01-22-2 | P01 | ringan | 90,6 | 89 | +1,6 |
| MBK01-22-4 | P01 | ringan | 83,5 | 84 | −0,5 |
| MBK01-25-1 | P01 | ringan | 111,7 | 104 | +7,7 |
| MBK01-26-1 | P01 | berat | 121,2 | 120 | +1,2 |
| MBK01-26-2 | P01 | ringan | 112,9 | 108 | +4,9 |
| MBK01-26-3 | P01 | sedang | 103,9 | 112 | −8,1 |
| MBK01-26-4 | P02 | ringan | 68,6 | 68 | +0,6 |
| MBK01-26-5 | P02 | sedang | 103,3 | 100 | +3,3 |
| MBK01-26-6 | P02 | berat | 104,6 | 104 | +0,6 |
| MBK01-27-1 | P03 | ringan | 68,4 | 68 | +0,4 |
| MBK01-27-2 | P03 | sedang | 76,7 | 80 | −3,3 |
| MBK01-29-1 | P03 | sedang | 72,4 | 72 | +0,4 |
| MBK01-29-2 | P03 | berat | 103,4 | 100 | +3,4 |

| Ukuran (13 sesi, 3 orang) | Hasil |
|---|---|
| Rata-rata selisih mutlak (MAE) | **2,77 BPM** |
| Rata-rata selisih bertanda (bias) | **+0,94 BPM** |
| Simpangan baku selisih | 3,83 BPM |
| Batas kesepakatan 95% (bias ± 1,96 SD) | **−6,6 s.d. +8,4 BPM** |
| Selisih terbesar | 8,1 BPM |
| MAE per orang | P01 4,00 (6 sesi) · P02 1,50 (3 sesi) · P03 1,88 (4 sesi) |

**Interpretasi.** Bias kurang dari 1 BPM, jadi alat tidak cenderung terlalu tinggi atau terlalu rendah. Selisih terbesar (±8 BPM) setara 2 denyut dalam 15 detik dan muncul pada sesi ketika detak sedang turun cepat setelah aktivitas (sesi `MBK01-26-3`: 108,7 → 100,3 BPM dalam satu sesi), sehingga waktu mulai hitung manual ikut memengaruhi selisih. Untuk sensor optik jari yang murah, hasil ini memadai untuk tujuan prototipe. **SpO2 belum divalidasi** karena tidak ada oksimeter pembanding (semua sesi 98,1–99,9%).

## 4. Prediksi TinyML vs label aktivitas

![Confusion matrix validasi alat](../analisis/hasil/confusion_validasi_alat.png)

| Label ↓ / Prediksi → | ringan | sedang | berat |
|---|---|---|---|
| **ringan** (6) | **4** | 2 | 0 |
| **sedang** (4) | 2 | **2** | 0 |
| **berat** (3) | 0 | 3 | **0** |

**Akurasi 0,462 (6/13)**, F1 macro 0,34. Sebagai pembanding, F1 macro LOSO pada PAMAP2 adalah 0,771. Tabel per pekerja ada di `analisis/hasil/tabel_validasi.csv`.

| Label | BPM alat (min / median / maks) |
|---|---|
| ringan | 68,4 / 87,0 / 112,9 |
| sedang | 72,4 / 90,0 / 103,9 |
| berat | 103,4 / 104,6 / 121,2 |

### Mengapa akurasinya lebih rendah daripada di PAMAP2

1. **`berat` → `sedang` (3/3).** Model belajar dari detak *selama* aktivitas (PAMAP2, kelas berat median 145,9 BPM). Sensor jari mengharuskan pekerja diam, sehingga detak baru diukur *setelah* aktivitas berhenti, saat sudah turun. Detak tertinggi setelah aktivitas "berat" hanya 103–121 BPM, jauh di bawah ambang 136,33. Untuk P02 dan P03, catatan waktu alat juga menunjukkan jeda antarsesi hanya ±1,3–1,5 menit, sehingga aktivitasnya kemungkinan kurang dari 2 menit.
2. **`ringan` → `sedang` (2/6).** Kedua sesi milik P01, dan hitungan manualnya sendiri sudah > 100 BPM (104 dan 108). Subjek belum benar-benar pulih atau beristirahat; prediksi sesuai dengan detak yang terukur.
3. **`sedang` → `ringan` (2/4).** Keduanya milik P03, yang detaknya hanya naik 4–8 BPM di atas DN istirahat setelah jalan 2 menit (72,4 dan 76,7 BPM). Label `sedang` berasal dari jenis aktivitas (MET), bukan dari respons tubuh. Pada orang muda yang bugar, jalan santai hampir tidak menaikkan detak.

Jadi sebagian besar "salah kelas" terjadi karena **label aktivitas tidak sejalan dengan detak yang benar-benar terukur**, bukan karena sensor salah ukur. Dari 13 sesi, hanya 6 yang labelnya sejalan dengan detak di saat pengukuran.

### Peran %CVL dan aturan keputusan

Semua 13 sesi berstatus **AMAN** atau **WASPADA**, tanpa TIDAK AMAN. Ketika model salah kelas, keputusan keselamatan tetap masuk akal karena memakai %CVL yang relatif terhadap DN istirahat masing-masing orang. Contohnya, sesi `berat` P01 punya %CVL 40,5% → WASPADA "Beban kerja perlu perbaikan".

## 5. Rentang `bpm_sd`: memperkuat keputusan tidak memakai fitur ini

| `bpm_sd` | Nilai |
|---|---|
| PAMAP2 `ringan` (sabuk dada), median / P95 | 1,15 / 3,79 |
| Alat `ringan` (6 sesi), min / median / maks | 2,41 / 2,57 / 4,72 |
| Alat semua sesi berlabel, median | 2,90 |
| Ambang pohon `bpm + bpm_sd` (run 1) | 3,08 |

Saat istirahat, variabilitas BPM dari sensor jari kira-kira **2,2 kali** median PAMAP2. Ini menguatkan keputusan di `ml/HASIL.md` untuk tidak memakai `bpm_sd` di perangkat.

## 6. Grafik riwayat

![Tren BPM, SpO2, %CVL per pekerja](../analisis/hasil/tren_per_pekerja.png)

![Status per pekerja](../analisis/hasil/status_per_pekerja.png)

## 7. Batasan validasi

1. Hanya 3 orang (semua laki-laki, 19–21 tahun) dan 13 sesi berlabel; P01 punya lebih banyak sesi daripada P02 dan P03.
2. Pembanding berupa hitungan nadi manual 15 detik (resolusi ±4 BPM), bukan EKG atau oksimeter klinis.
3. Durasi dan intensitas aktivitas tidak dikontrol ketat (lihat jeda antarsesi P02 dan P03).
4. SpO2 tidak divalidasi.
5. Dua sesi harus dikoreksi atribusinya karena kesalahan operasional dan bug (sudah diperbaiki). Koreksi ditulis terbuka di notebook.

## 8. Kesimpulan

- **Sensor dan pengolahan sinyal di edge akurat:** MAE 2,77 BPM, bias +0,94 BPM terhadap nadi manual pada 3 orang.
- **Model TinyML memprediksi sesuai detak yang terukur**, tetapi label aktivitas berbasis MET tidak selalu sejalan dengan detak, terutama karena pengukuran dilakukan setelah aktivitas berhenti. Pengembangan berikutnya: melatih model dengan detak setelah aktivitas atau laju pemulihan detak, dan memakai protokol aktivitas yang lebih terkontrol.
