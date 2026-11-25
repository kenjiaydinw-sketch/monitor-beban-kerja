# Hasil Machine Learning — Intensitas Beban Kerja dari Detak Jantung (PAMAP2)

> Semua angka di dokumen ini **dibuat otomatis dari `ml/metrik_loso.json`** (keluaran notebook yang dijalankan di Google Colab, tanggal latih 2026-11-25). Tidak ada angka yang ditulis dari ingatan.

## 1. Data

- **Sumber:** PAMAP2 Physical Activity Monitoring (Reiss, 2012), UCI ML Repository, doi:10.24432/C5NW2H, CC BY 4.0.
- **Pustaka:** Python 3.13.18, numpy 2.4.6, pandas 2.2.3, scikit-learn 1.6.1.
- **Kolom yang dipakai:** `timestamp`, `activityID`, dan `heart rate` saja. **PAMAP2 tidak memiliki data SpO2**, jadi model hanya memakai fitur detak jantung; SpO2 dipakai sebagai aturan keselamatan berbasis ambang WHO di `keputusan.h`, bukan sebagai fitur model. Pada orang dewasa sehat, SpO2 umumnya tetap dalam rentang normal saat aktivitas fisik, sehingga tidak membedakan kelas intensitas.
- **Baris mentah:** 1.942.872 dari 9 subjek.
- **Jendela 15 detik** (tanpa tumpang tindih, ≥ 90% penuh, ≥ 50 sampel HR): 1.253 jendela. Dipakai untuk evaluasi: 1.249 jendela (yang `delta_bpm`-nya tersedia, agar semua set fitur dinilai pada data yang sama).

### Label (12 aktivitas protokol, Reiss & Stricker 2012)

| Kelas | MET | Aktivitas (activityID) |
|---|---|---|
| `ringan` | < 3 | lying (1), sitting (2), standing (3), ironing (17) |
| `sedang` | 3–6 | walking (4), cycling (6), Nordic walking (7), descending stairs (13), vacuum cleaning (16) |
| `berat` | > 6 | running (5), ascending stairs (12), rope jumping (24) |

Aktivitas opsional (watching TV, computer work, car driving, folding laundry, house cleaning, playing soccer) **dikeluarkan**: tidak termasuk tugas intensitas yang dipublikasikan, dan kelas *house cleaning* tidak bisa dipastikan (di sekitar batas 3 MET).

### Jumlah jendela per subjek

| Subjek | ringan | sedang | berat | DN istirahat (P10 HR saat lying) |
|---|---|---|---|---|
| 101 | 62 | 67 | 32 | 80 |
| 102 | 65 | 79 | 24 | 75 |
| 103 | 64 | 41 | 6 | 69 |
| 104 | 64 | 75 | 10 | 58 |
| 105 | 69 | 77 | 30 | 71 |
| 106 | 71 | 68 | 23 | 61 |
| 107 | 61 | 77 | 13 | 60 |
| 108 | 69 | 79 | 23 | 69 |
| 109 | 0 | 0 | 4 | – (tidak ada data lying) |
| **Total** | 525 | 563 | 165 | |

Subjek 109 hanya punya 4 jendela (semua `berat`) dan tidak punya data *lying*, sehingga DN istirahat dan `delta_bpm`-nya tidak ada. Akibatnya subjek 109 tidak ikut evaluasi LOSO (8 subjek dievaluasi).

## 2. Fitur

Fitur dihitung dari BPM per detik dalam satu jendela, **sama persis dengan `fitur.h` di firmware** (median, simpangan baku ddof = 1, detik pencilan > 15% dari median dibuang):

| Fitur | ringan (P5 / P50 / P95) | sedang | berat |
|---|---|---|---|
| `bpm` | 67,00 / 83,00 / 104,09 | 93,00 / 119,00 / 144,00 | 103,29 / 145,88 / 181,00 |
| `bpm_sd` | 0,38 / 1,15 / 3,79 | 0,41 / 1,00 / 3,38 | 0,38 / 2,02 / 6,68 |
| `delta_bpm` | 1,00 / 15,00 / 43,18 | 24,50 / 49,44 / 76,74 | 32,22 / 76,11 / 114,00 |

![Sebaran fitur](gambar/sebaran_fitur.png)

## 3. Evaluasi Leave-One-Subject-Out (LOSO)

Setiap subjek diuji oleh model yang **tidak pernah** melihat data subjek itu (`LeaveOneGroupOut`, grup = subjek). Semua prapemrosesan ada di dalam `Pipeline`; `class_weight="balanced"`, `random_state=42`.

| Set fitur | Model | Akurasi | Presisi macro | Recall macro | **F1 macro** |
|---|---|---|---|---|---|
| 1: bpm | Baseline (most frequent) | 0,451 | 0,150 | 0,333 | **0,207** |
| 1: bpm | Logistic Regression | 0,742 | 0,691 | 0,728 | **0,702** |
| 1: bpm | Decision Tree (depth 3) | 0,816 | 0,782 | 0,764 | **0,771** |
| 1: bpm | Decision Tree (depth 4) | 0,788 | 0,734 | 0,746 | **0,739** |
| 1: bpm | Random Forest (200, depth 6) | 0,771 | 0,725 | 0,722 | **0,723** |
| 2: bpm + bpm_sd | Baseline (most frequent) | 0,451 | 0,150 | 0,333 | **0,207** |
| 2: bpm + bpm_sd | Logistic Regression | 0,800 | 0,766 | 0,806 | **0,781** |
| 2: bpm + bpm_sd | Decision Tree (depth 3) | 0,817 | 0,778 | 0,820 | **0,792** |
| 2: bpm + bpm_sd | Decision Tree (depth 4) | 0,821 | 0,784 | 0,812 | **0,794** |
| 2: bpm + bpm_sd | Random Forest (200, depth 6) | 0,838 | 0,818 | 0,816 | **0,817** |
| 3a: delta_bpm | Baseline (most frequent) | 0,451 | 0,150 | 0,333 | **0,207** |
| 3a: delta_bpm | Logistic Regression | 0,789 | 0,732 | 0,763 | **0,742** |
| 3a: delta_bpm | Decision Tree (depth 3) | 0,795 | 0,742 | 0,760 | **0,750** |
| 3a: delta_bpm | Decision Tree (depth 4) | 0,792 | 0,737 | 0,752 | **0,743** |
| 3a: delta_bpm | Random Forest (200, depth 6) | 0,807 | 0,757 | 0,754 | **0,755** |
| 3b: delta_bpm + bpm_sd | Baseline (most frequent) | 0,451 | 0,150 | 0,333 | **0,207** |
| 3b: delta_bpm + bpm_sd | Logistic Regression | 0,817 | 0,774 | 0,821 | **0,789** |
| 3b: delta_bpm + bpm_sd | Decision Tree (depth 3) | 0,786 | 0,740 | 0,793 | **0,752** |
| 3b: delta_bpm + bpm_sd | Decision Tree (depth 4) | 0,830 | 0,791 | 0,813 | **0,800** |
| 3b: delta_bpm + bpm_sd | Random Forest (200, depth 6) | 0,832 | 0,799 | 0,813 | **0,806** |

**Baseline wajib** (`DummyClassifier`, selalu menebak kelas terbanyak): F1 macro 0,207. Semua model jauh di atas baseline.

## 4. Model untuk ESP32 (TinyML)

- **Model perangkat:** Decision Tree depth 3, fitur `bpm`, 15 simpul, **F1 macro LOSO 0,771** (baseline 0,207).
- Depth 4 mengubah F1 sebesar -0,032 (syarat dipakai: naik ≥ 0,03), jadi depth 3 dipertahankan.
- **Model terbaik keseluruhan:** Random Forest (200, depth 6) dengan set 2: bpm + bpm_sd: F1 0,817, akurasi 0,838. Selisih dengan model perangkat: 0,045. Model kecil dipilih karena muat di mikrokontroler, sangat cepat, dan aturannya bisa dijelaskan.
- Ambang dibulatkan 2 desimal; kecocokan prediksi setelah pembulatan: 100,0%. Uji kesetaraan C (`klasifikasi.h`) vs sklearn: **200/200 baris cocok** (`firmware/test/uji_klasifikasi.cpp`).
- **Versi model:** `dt3-pamap2-2026-11-25` (ikut dikirim ke kolom `versi_model` di Google Sheets).

Aturan efektif pohon (dibaca dari `firmware/monitor_beban_kerja/klasifikasi.h`): **BPM ≤ 93,94 → ringan; 93,94 < BPM ≤ 136,33 → sedang; BPM > 136,33 → berat.**

![Pohon keputusan](gambar/pohon_keputusan.png)

### Mengapa `bpm_sd` tidak dipakai di perangkat (pergeseran domain)

Pada run pertama, notebook memilih set `bpm + bpm_sd` (F1 DT3 0,792). Pohon itu memakai ambang `bpm_sd ≤ 3,08` untuk memisahkan *sedang* dan *berat*. Perbandingan dengan data alat (bagian 12.3):

| `bpm_sd` saat istirahat | Nilai |
|---|---|
| PAMAP2 `ringan` (sabuk dada), median / P95 | 1,15 / 3,79 |
| Alat (sensor optik jari, 3 sesi istirahat P01, 25 Nov 2026) | 5,12 / 3,59 / 4,10 |

`bpm_sd` alat saat istirahat sudah melewati ambang 3,08 dan P95 PAMAP2, sehingga sesi kerja *sedang* hampir pasti terbaca *berat*. Karena itu `PAKAI_BPM_SD_DI_ALAT = False` dan notebook dijalankan ulang di Colab. Set `delta_bpm` hanya diutamakan bila F1-nya paling banyak 0,02 di bawah set terbaik; F1 DT3 `delta_bpm` tidak memenuhi syarat itu, sehingga set `bpm` dipakai dan pohon cadangan tidak diperlukan. **Batasan:** pembandingnya baru 3 sesi dari 1 orang; tinjau ulang setelah sesi validasi (Fase 5).

## 5. Confusion matrix (gabungan semua lipatan LOSO)

**Model perangkat** (baris = label sebenarnya, kolom = prediksi)

| | ringan | sedang | berat |
|---|---|---|---|
| **ringan** | 442 | 83 | 0 |
| **sedang** | 30 | 481 | 52 |
| **berat** | 4 | 61 | 96 |

**Model terbaik** (baris = label sebenarnya, kolom = prediksi)

| | ringan | sedang | berat |
|---|---|---|---|
| **ringan** | 445 | 73 | 7 |
| **sedang** | 46 | 482 | 35 |
| **berat** | 7 | 34 | 120 |

**Baseline** (baris = label sebenarnya, kolom = prediksi)

| | ringan | sedang | berat |
|---|---|---|---|
| **ringan** | 0 | 525 | 0 |
| **sedang** | 0 | 563 | 0 |
| **berat** | 0 | 161 | 0 |

![Confusion matrix model perangkat](gambar/confusion_perangkat.png)

## 6. Akurasi per subjek (model perangkat)

| Subjek | 101 | 102 | 103 | 104 | 105 | 106 | 107 | 108 |
|---|---|---|---|---|---|---|---|---|
| Akurasi | 62,7% | 89,3% | 83,8% | 69,1% | 86,9% | 85,2% | 82,8% | 91,2% |

## 7. Metrik edge yang diukur di ESP32

| Metrik | Hasil |
|---|---|
| Ukuran model di flash | 192 byte (1.149.699 − 1.149.507 byte; `klasifikasi.h` asli vs versi kosong) |
| RAM tambahan | 0 byte |
| Waktu inferensi | 0,51 µs rata-rata dari 1.000 panggilan `prediksiBeban` (perintah Serial `info`) |

## 8. Interpretasi singkat

- Detak jantung saja sudah cukup untuk memisahkan tiga kelas intensitas jauh di atas baseline (F1 0,77 vs 0,21) pada orang yang **tidak pernah** dilihat model.
- Kesalahan terbesar terjadi antara kelas yang bersebelahan (ringan↔sedang, sedang↔berat). Ini wajar karena detak jantung tiap orang berbeda dan berubah perlahan setelah aktivitas.
- Model hanya menentukan **intensitas**; keputusan keselamatan akhir (AMAN/WASPADA/TIDAK AMAN) tetap menggabungkan prediksi ini dengan SpO2, BPM, dan %CVL di `keputusan.h`.
- Alat ini prototipe tugas kuliah, **bukan alat medis**.
