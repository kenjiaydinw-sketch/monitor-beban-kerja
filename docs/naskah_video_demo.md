# Naskah Video Demo (±12 menit)

Sistem Monitoring Beban Kerja Fisiologis Pekerja Agroindustri — Edge + TinyML + IoT

**Cara memakai naskah ini:** kolom *Layar* = apa yang direkam; kolom *Narasi* = yang diucapkan (boleh diubah ke gaya bicara sendiri). Total ±12 menit. Bagian bertanda ⏳ diisi sendiri (nama, peran, tautan GitHub).

## Persiapan sebelum merekam
- [ ] ESP32 tercolok, OLED menampilkan layar **Menunggu** dengan `WiFi:OK Blynk:OK Q:0`
- [ ] Tab browser: (1) web dashboard Blynk, (2) lembar `Data` Google Sheets, (3) lembar `Ringkasan`, (4) `ml/HASIL.md` atau notebook Colab, (5) `docs/arsitektur.svg`
- [ ] HP dengan aplikasi Blynk (untuk notifikasi), jika mobile dashboard sudah dibuat
- [ ] Serial Monitor 115200 baud terbuka (untuk perintah `info` dan baris `SESI`)
- [ ] **Tutup/sembunyikan** `config.h`, token Blynk, URL Web App, dan email sebelum merekam layar
- [ ] Hotspot bisa dimatikan dari HP (untuk demo offline)

---

## 1. Masalah dan pengguna (0:00–1:30)

| Layar | Narasi |
|---|---|
| Judul proyek + nama anggota | "Halo, kami ⏳[nama]. Ini tugas akhir Algopro: sistem monitoring beban kerja fisiologis pekerja agroindustri." |
| Foto/ilustrasi pekerja angkut atau sortasi | "Pekerja agroindustri, misalnya pekerja angkut dan sortasi, melakukan kerja fisik berulang. Kalau bebannya terlalu berat, mereka cepat lelah dan risiko kecelakaan naik." |
| Rumus %CVL | "Di K3, beban kerja fisik bisa dinilai dari denyut nadi dengan %CVL: perbandingan detak saat kerja dengan detak istirahat dan detak maksimum. Masalahnya, kalau dihitung manual, prosesnya lambat dan tidak tercatat." |
| Alat di tangan | "Penggunanya pengawas K3 atau mandor. Pekerja cukup menempelkan jari 20 detik, lalu alat langsung bilang AMAN, WASPADA, atau TIDAK AMAN, dan datanya tersimpan permanen." |

## 2. Arsitektur dan peran (1:30–3:00)

| Layar | Narasi |
|---|---|
| `docs/arsitektur.svg` | "Arsitekturnya hibrida edge–cloud. Ada tiga konsep: edge computing, machine learning, dan Internet of Things." |
| Sorot kotak ESP32 | "Edge: ESP32 mengolah sinyal mentah dari sensor MAX30102 sampai jadi keputusan. Jadi keputusan tetap muncul walaupun internet putus." |
| Sorot TinyML | "Machine learning: model pohon keputusan yang dilatih di Google Colab, lalu diekspor otomatis jadi kode C++ dan dijalankan di ESP32. Ini yang disebut TinyML." |
| Sorot Blynk & Sheets | "IoT: hasilnya dikirim lewat Wi-Fi ke dua tujuan. Blynk untuk dashboard real-time dan notifikasi HP, Google Sheets untuk basis data seumur hidup, karena Blynk gratis hanya menyimpan riwayat seminggu." |
| `docs/diagram_pengkabelan.svg` | "Sensor dan OLED dipasang di dua bus I2C terpisah supaya tampilan OLED tidak rusak dan pembacaan sensor tidak tertunda." |
| Tabel peran anggota | ⏳ "Pembagian peran: [nama] mengerjakan …, [nama] mengerjakan …" |

## 3. Aliran data: dari jari sampai database (3:00–5:30) — DEMO LANGSUNG

| Layar | Narasi |
|---|---|
| Kamera ke alat, jari ditempel | "Sekarang saya ukur. Begitu jari menempel, alat pemanasan 5 detik, lalu mengukur 15 detik." |
| OLED: `MENGUKUR 8/15` + layar Blynk V0/V1 bergerak | "Setiap detik ESP32 menghitung BPM dan SpO2 dari jendela sinyal 5 detik. Nilai sementaranya langsung muncul di Blynk." |
| OLED: layar HASIL | "Selesai. Di OLED: BPM, SpO2, prediksi intensitas dari model, %CVL, alasan singkat, dan status besar di bawah." |
| Serial Monitor: baris `SESI,...` | "Ringkasan sesi ini disimpan dulu ke antrean di memori flash, baru dikirim. Ini barisnya di Serial: id unik, BPM, SpO2, prediksi, %CVL, status." |
| Tab Blynk | "Di Blynk, status dan warnanya ikut berubah." |
| Tab Google Sheets `Data` (baris baru) | "Dan di Google Sheets muncul satu baris baru dengan nilai yang sama persis. Cloud tidak menghitung ulang; yang tersimpan adalah keputusan dari perangkat." |
| Serial `info` → baris "Data: mentah 4500 byte/sesi vs JSON …" | "Data mentah satu sesi 4.500 byte, yang dikirim cuma sekitar 300 byte JSON. Hemat kira-kira 93%. Itulah manfaat edge computing." |

## 4. Model vs baseline (5:30–7:30)

| Layar | Narasi |
|---|---|
| `ml/HASIL.md` bagian Data & Label | "Data latih dari dataset publik PAMAP2: 9 subjek, detak jantung dari sabuk dada. Aktivitasnya kami kelompokkan berdasarkan MET jadi ringan, sedang, dan berat. PAMAP2 tidak punya SpO2, jadi model hanya pakai detak jantung; SpO2 dipakai di aturan keselamatan WHO." |
| Tabel LOSO | "Evaluasinya Leave-One-Subject-Out: setiap orang diuji oleh model yang belum pernah melihat datanya. Baseline yang selalu menebak kelas terbanyak hanya dapat F1 0,21. Pohon keputusan depth 3 kami dapat F1 0,77." |
| `ml/gambar/confusion_perangkat.png` | "Kesalahannya kebanyakan di kelas yang bersebelahan, ringan dengan sedang dan sedang dengan berat, karena detak istirahat tiap orang berbeda." |
| `ml/gambar/pohon_keputusan.png` | "Model terbaik, Random Forest, hanya 0,045 lebih tinggi. Kami pilih pohon depth 3 karena aturannya bisa dijelaskan: BPM sampai 94 ringan, sampai 136 sedang, di atasnya berat." |
| Serial `info`: model, 15 simpul, 0,51 µs | "Di ESP32, model ini cuma 192 byte dan sekali prediksi 0,51 mikrodetik. Uji kesetaraan memastikan 200 dari 200 prediksi C++ sama persis dengan Python." |

## 5. Dashboard dan keputusan (7:30–9:00)

| Layar | Narasi |
|---|---|
| Web dashboard Blynk lengkap | "Dashboard Blynk: gauge detak dan SpO2 dengan zona warna, status keselamatan berwarna, intensitas dari model, %CVL, dan grafik riwayat." |
| Tabel aturan keputusan (laporan 3.6) | "Keputusan akhir diambil dari aturan dengan tingkat tertinggi: SpO2 menurut WHO, detak lambat, takikardia saat istirahat, dan %CVL." |
| Sorot aturan C | "Yang menarik: detak di atas 100 setelah bekerja itu wajar. Jadi aturan takikardia hanya berlaku kalau model bilang aktivitasnya ringan. Kalau sedang atau berat, yang dipakai %CVL. Dengan begini, prediksi ML benar-benar ikut menentukan keputusan." |
| Lembar `Ringkasan` Sheets | "Di Google Sheets ada lembar Ringkasan dengan grafik yang ikut terbarui otomatis: tren BPM, jumlah status per pekerja, dan distribusi prediksi." |
| HP: notifikasi `tidak_aman` (jika ada) | "Kalau hasilnya TIDAK AMAN, pengawas langsung dapat notifikasi di HP." |

## 6. Skenario kegagalan dan pemulihan (9:00–10:45) — DEMO LANGSUNG

| Layar | Narasi |
|---|---|
| HP: matikan hotspot; OLED `WiFi:--` | "Sekarang skenario internet putus. Saya matikan hotspot." |
| Ukur 1–2 sesi; OLED bar `DISIMPAN`, `Q:2` | "Alat tetap mengukur dan tetap memberi keputusan, karena semuanya dihitung di perangkat. Hasilnya disimpan di antrean; Q menunjukkan jumlah sesi yang menunggu." |
| Nyalakan hotspot; Serial `Sheets …: TERSIMPAN`; OLED `Q:0` | "Begitu Wi-Fi kembali, antrean dikirim satu per satu." |
| Lembar `Data`: kolom `waktu_perangkat` vs `waktu_server` | "Di Sheets, waktu pengukuran asli tetap tercatat. Tidak ada baris ganda, karena setiap sesi punya id unik dan Apps Script menolak id yang sudah ada." |
| Angkat jari di tengah pengukuran → OLED `GAGAL` | "Kalau jari bergerak atau lepas, alat tidak mengarang angka: sesi dinyatakan gagal dan pekerja diminta mengulang." |
| (Opsional) kabel sensor dicabut → `CEK KABEL` | "Kalau kabel sensor lepas, alat memberi tahu dan pulih sendiri begitu disambung lagi." |
| Grafik sebelum/sesudah perbaikan setengah detak (laporan 5.4) | "Dari uji di perangkat kami juga menemukan bug: detak 84 terbaca 42 karena denyut kuat–lemah berselang. Bug ini kami reproduksi di uji komputer lalu kami perbaiki; sekarang 0 kasus." |

## 7. Kontribusi, batasan, dan pengembangan (10:45–12:00)

| Layar | Narasi |
|---|---|
| Tabel validasi vs nadi manual (`docs/validasi_alat.md`) | "Kami uji ke 3 orang dalam 3 kondisi. Dibandingkan hitungan nadi manual, rata-rata selisihnya 2,8 BPM dari 13 sesi, dan alat tidak cenderung terlalu tinggi atau rendah." |
| `analisis/hasil/confusion_validasi_alat.png` | "Prediksi model di data alat lebih rendah, akurasinya 46%. Penyebab utamanya: detak baru bisa diukur setelah aktivitas berhenti, jadi kerja berat selalu terbaca sedang. Ada juga yang jalan 2 menit tapi detaknya hampir tidak naik. Untungnya keputusan keselamatan tetap wajar karena memakai %CVL." |
| Daftar batasan | "Batasannya: ini prototipe, bukan alat medis, dan SpO2 belum dikalibrasi. Karena jari harus diam, detak diukur setelah aktivitas berhenti, jadi kerja berat cenderung terbaca sedang. Model juga dilatih dari sabuk dada, bukan sensor jari." |
| Daftar pengembangan | "Ke depan: melatih model dengan data detak setelah aktivitas, mencoba dataset sensor optik seperti PPG-DaLiA, mengkalibrasi SpO2, dan menguji langsung di pekerja agroindustri." |
| Tabel kontribusi anggota | ⏳ "Kontribusi masing-masing anggota: …" |
| Penutup | "Terima kasih. Kode lengkap ada di GitHub ⏳[tautan]." |

---

## Daftar cek setelah merekam
- [ ] Durasi ≤ 12 menit
- [ ] Tidak ada token Blynk, URL Web App, kunci rahasia, atau email yang terlihat
- [ ] Angka di narasi sama dengan `docs/laporan_akhir.md` (terutama setelah validasi 3 orang)
