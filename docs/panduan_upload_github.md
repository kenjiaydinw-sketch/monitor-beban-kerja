# Panduan Mengunggah Proyek ke GitHub

Repositori git **lokal** sudah dibuat dan berisi riwayat commit per fase. Yang perlu kamu lakukan hanya membuat repositori di GitHub lalu mengunggahnya. Pilih **salah satu** cara di bawah.

## Sebelum mengunggah: pastikan data rahasia TIDAK ikut

Buka terminal (PowerShell) di folder proyek, lalu jalankan:

```powershell
git status
git check-ignore -v firmware/monitor_beban_kerja/config.h RAHASIA.local.md
git ls-files | Select-String -Pattern "config.h$|RAHASIA"
```

- `git check-ignore` harus menampilkan **dua baris** (artinya kedua file diabaikan git).
- Perintah terakhir **tidak boleh** menampilkan apa pun. Kalau `config.example.h` muncul, itu aman (hanya berisi contoh).

| Harus ikut | **Tidak boleh** ikut |
|---|---|
| `firmware/` (kecuali `config.h`), `cloud/`, `ml/`, `analisis/`, `docs/` | `firmware/monitor_beban_kerja/config.h` (Wi-Fi, token Blynk, URL, kunci) |
| `README.md`, `.gitignore`, `.gitattributes` | `RAHASIA.local.md`, `CLAUDE.md`, `PROGRESS.md` (catatan kerja lokal) |
| `config.example.h` (nilai contoh) | data mentah PAMAP2 (`*.zip`, `PAMAP2_Dataset/`), `.venv/`, `__pycache__/` |
| | laporan akhir (`docs/Laporan_Akhir_*.docx/.pdf`, `docs/laporan_akhir.md`): dikumpulkan terpisah ke asprak dan berisi nama & NIM |
| | PDF materi kuliah (`Buku Algopro*.pdf`, `Panduan Tugas Akhir*.pdf`) |

Semua yang ada di kolom kanan sudah tercantum di `.gitignore`, jadi otomatis tidak ikut selama kamu tidak memaksanya (`git add -f`).

## Cara A — GitHub Desktop (paling mudah)

1. Pasang **GitHub Desktop** dari <https://desktop.github.com> → login dengan akun GitHub.
2. *File → Add local repository…* → pilih folder `monitor-beban-kerja` → *Add repository*.
3. Pastikan daftar *Changes* kosong (semua sudah di-commit). Di tab *History* terlihat commit `fase 0`, `fase 1`, dan seterusnya.
4. Klik **Publish repository**:
   - Name: `monitor-beban-kerja`
   - Description: `Monitoring beban kerja fisiologis pekerja agroindustri — ESP32, TinyML, Blynk, Google Sheets`
   - Centang/hapus centang *Keep this code private* sesuai arahan asprak.
5. Klik *Publish repository*. Selesai: buka repositori di github.com untuk memeriksa.

## Cara B — Perintah git

1. Buka <https://github.com/new> → Repository name `monitor-beban-kerja` → **jangan** centang *Add a README* (README sudah ada) → *Create repository*.
2. Di PowerShell, di folder proyek (ganti `NAMA_AKUN` dengan username GitHub kamu):
   ```powershell
   git branch -M main
   git remote add origin https://github.com/NAMA_AKUN/monitor-beban-kerja.git
   git push -u origin main
   ```
   Jika diminta login, ikuti jendela login GitHub yang muncul.

## Setelah mengunggah

- Buka repositori di github.com, lalu cari file `config.h` lewat tombol *Go to file*. File itu **tidak boleh ada**. Kalau ternyata ikut terunggah, segera ganti sandi Wi-Fi, buat token Blynk baru (*Device → Device info → Auth token → Regenerate*), ganti `KUNCI_RAHASIA` di Apps Script, lalu hapus file tersebut dari riwayat repositori.
- Notebook `ml/ML_Beban_Kerja_PAMAP2.ipynb` dan `analisis/Analisis_Riwayat_Sheets.ipynb` tampil beserta outputnya di GitHub. Tambahkan tautan Colab di README jika asprak meminta.
- Perubahan berikutnya: commit di GitHub Desktop (*Commit to main* → *Push origin*) atau `git add …`, `git commit -m "…"`, `git push`.
