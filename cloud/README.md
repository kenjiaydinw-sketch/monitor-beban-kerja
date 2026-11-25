# Google Sheets + Apps Script (basis data lifetime)

Blynk gratis hanya menyimpan riwayat **1 minggu**. Karena itu setiap ringkasan sesi juga dikirim ESP32 ke Google Sheets lewat **Google Apps Script Web App** (sesuai Bab 10.6 modul). Di Sheets, data tersimpan **selamanya**, satu baris per sesi.

| File | Isi |
|---|---|
| `apps_script.gs` | Kode Apps Script: `doPost` (terima & simpan), `doGet` (cek status), `siapkanSheet` (format + lembar Ringkasan + grafik) |
| `uji_lokal_apps_script.js` | Uji logika `doPost` tanpa Google (`node cloud/uji_lokal_apps_script.js`) |
| `uji_web_app.py` | Uji Web App **asli** dari komputer (`python cloud/uji_web_app.py`) |

## Langkah deploy (sekali saja)

1. **Buat spreadsheet.** Buka <https://sheets.google.com> → *Blank spreadsheet* → beri nama **Data Monitoring Beban Kerja**.
2. **Zona waktu.** *File → Settings → General → Time zone* → pilih **(GMT+07:00) Jakarta** → *Save settings*. (Fungsi `siapkanSheet()` juga mengaturnya otomatis.)
3. **Buka editor Apps Script.** *Extensions → Apps Script*. Hapus isi `Code.gs`, lalu tempel seluruh isi `cloud/apps_script.gs`. Klik ikon disket (*Save*).
4. **Isi kunci rahasia.** Di editor Apps Script: ikon roda gigi *Project Settings* → bagian *Script Properties* → *Add script property*:
   - Property: `KUNCI_RAHASIA`
   - Value: nilai `SHEETS_KUNCI` dari `firmware/monitor_beban_kerja/config.h`

   Lalu klik *Save script properties*. Kunci harus **sama persis** di kedua tempat. Jangan menulis kunci di kode.
5. **Jalankan `siapkanSheet()`.** Kembali ke *Editor* → pilih fungsi `siapkanSheet` di menu atas → *Run*.
   - Muncul **Authorization required** → *Review permissions* → pilih akun Google Anda → *Advanced* → *Go to … (unsafe)* → *Allow*. Peringatan ini muncul karena skrip buatan sendiri belum diverifikasi Google; skrip hanya mengakses spreadsheet ini.
   - Setelah selesai, spreadsheet punya lembar **Data** (header + format warna status) dan **Ringkasan** (tabel + 3 grafik).
6. **Deploy sebagai Web App.** *Deploy → New deployment* → ikon roda gigi → **Web app**:
   - Description: `v1`
   - Execute as: **Me**
   - Who has access: **Anyone**

   Klik *Deploy* → salin **Web app URL** (berakhiran `/exec`).
7. **Isi `config.h`.** Tempel URL tadi ke `#define SHEETS_URL "…"` di `firmware/monitor_beban_kerja/config.h`.
8. **Uji dari komputer** (tanpa ESP32): `python cloud/uji_web_app.py`. Hasil yang benar: `2 tersimpan, 1 DUPLIKAT, 1 ditolak` lalu `LULUS`. Baris uji memakai pekerja `UJI` dan boleh dihapus manual.
9. **Cek cepat dari browser:** buka URL Web App → tampil `OK | baris: N | terakhir: …`. `doGet` sengaja **tidak** menampilkan data karena URL bisa dibuka siapa saja.

## PENTING: setiap kali kode Apps Script diubah

URL lama tetap memakai versi lama sampai Anda membuat **versi deployment baru**:
*Deploy → Manage deployments → (pilih deployment) → ikon pensil Edit → Version: **New version** → Deploy.*
Dengan cara ini URL tetap sama, jadi `config.h` tidak perlu diubah.

## Cara kerja `doPost`

1. Parse JSON → cek `kunci` = `KUNCI_RAHASIA` → validasi (`bpm` 20–250, `spo2` 50–100 atau kosong, `status` 0–2, `prediksi` ringan/sedang/berat, `id` aman).
2. `LockService` mengunci skrip agar dua kiriman bersamaan tidak saling menimpa.
3. **Cegah duplikat:** cari `id` di 500 baris terakhir (`TextFinder`). Jika ada → balas `DUPLIKAT`.
4. `appendRow` → balas `TERSIMPAN`. Jika ditolak → `DITOLAK: <alasan>`.

ESP32 menganggap HTTP **200 atau 302** sebagai berhasil, karena Apps Script membalas POST dengan redirect 302 *setelah* `doPost` selesai. Pengiriman ulang selalu aman karena duplikat ditolak di server. Balasan `DITOLAK: kunci salah` dan `SIBUK` membuat entri tetap di antrean ESP32 untuk dicoba lagi.

## Kolom lembar Data

`id | waktu_server | waktu_perangkat | pekerja | label | bpm | spo2 | bpm_sd | delta_bpm | pi | n_valid | prediksi | cvl | status | alasan | versi_model`

- `waktu_server`: waktu Apps Script menerima data (WIB).
- `waktu_perangkat`: waktu pengukuran sebenarnya dari NTP ESP32 (kosong jika jam belum tersinkron). Untuk data yang terkirim ulang dari antrean offline, kolom inilah yang benar.
- `status`: teks `AMAN` / `WASPADA` / `TIDAK AMAN` (dikirim ESP32 sebagai angka 0–2), diwarnai hijau/kuning/merah seperti Blynk.
- `versi_model`: versi pohon keputusan di `klasifikasi.h`, untuk membedakan data jika model dilatih ulang.

## Batasan keamanan prototipe

- ESP32 memakai `WiFiClientSecure::setInsecure()` (sertifikat server tidak diverifikasi), sama seperti modul. Cukup untuk prototipe tugas kuliah, tetapi tidak untuk sistem produksi.
- Web App bisa diakses siapa saja yang tahu URL-nya. Perlindungannya adalah `KUNCI_RAHASIA` dan validasi data. Jangan membagikan URL atau kunci.

## Temuan saat penyiapan asli (25 Nov 2026)

- **Lokal spreadsheet Indonesia.** Pada lokal Indonesia (desimal koma), rumus yang dipasang dengan `setFormula` memakai pemisah koma gagal diurai (`#ERROR!`, "Error mengurai formula"). `siapkanSheet()` kini memakai `pasangRumus_()`: rumus dicoba dengan koma dulu, dan jika hasilnya `#ERROR!` dipasang ulang dengan `;`. Koma di dalam teks berkutip, misalnya string `QUERY`, tidak diubah. Cara ini berlaku untuk lokal apa pun.
- **Redirect 302 di ESP32.** Dengan `HTTPC_FORCE_FOLLOW_REDIRECTS`, `HTTPClient` (core ESP32 3.3.12) mengikuti 302 ke host `script.googleusercontent.com` sambil memakai koneksi TLS lama ke `script.google.com`, sehingga balasannya selalu **HTTP 400** (walaupun `doPost` sudah menyimpan baris). `kirim_sheets.h` kini mengikuti redirect secara manual: POST tanpa redirect → baca header `Location` → tutup koneksi → GET dengan koneksi baru. Hasil di perangkat: `HTTP 302 (GET 200)` dengan balasan `TERSIMPAN`/`DUPLIKAT` terbaca, ±4–6 detik per kiriman.
- Jika pilihan fungsi di editor tampak sudah diganti tetapi yang berjalan tetap `doPost`, cek di menu **Eksekusi** fungsi mana yang benar-benar dijalankan.
