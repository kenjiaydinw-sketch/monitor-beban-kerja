"""uji_web_app.py — uji Apps Script Web App ASLI tanpa ESP32 (Fase 4).

Mengirim 4 JSON contoh (pekerja = "UJI"):
  1. sesi valid A            → harap TERSIMPAN
  2. sesi A lagi (duplikat)  → harap DUPLIKAT
  3. sesi tidak valid        → harap DITOLAK
  4. sesi valid B            → harap TERSIMPAN
Hasil yang benar: 2 baris tersimpan, 1 DUPLIKAT, 1 ditolak.

URL dan kunci dibaca dari firmware/monitor_beban_kerja/config.h (tidak dicetak).
Hanya pustaka bawaan Python. Jalankan dari folder proyek:
    python cloud/uji_web_app.py
Setelah uji, baris ber-pekerja "UJI" boleh dihapus manual dari lembar Data.
"""
import json
import pathlib
import re
import sys
import time
import urllib.request

AKAR = pathlib.Path(__file__).resolve().parent.parent
CONFIG = AKAR / "firmware" / "monitor_beban_kerja" / "config.h"


def baca_define(teks, nama):
    m = re.search(r'#define\s+' + nama + r'\s+"([^"]*)"', teks)
    return m.group(1) if m else ""


def kirim(url, data):
    req = urllib.request.Request(url, data=json.dumps(data).encode("utf-8"),
                                 headers={"Content-Type": "application/json"}, method="POST")
    # urllib mengikuti redirect 302 Apps Script sebagai GET (seperti HTTPC_FORCE_FOLLOW_REDIRECTS)
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.status, r.read().decode("utf-8", "replace").strip()


def main():
    # Konsol Windows bawaan memakai cp1252 sehingga panah "→" gagal dicetak.
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    teks = CONFIG.read_text(encoding="utf-8")
    url, kunci = baca_define(teks, "SHEETS_URL"), baca_define(teks, "SHEETS_KUNCI")
    if "ISI_ID_DEPLOYMENT" in url or not url.startswith("https://script.google.com/"):
        sys.exit("SHEETS_URL di config.h belum diisi URL Web App.")
    stempel = int(time.time())
    dasar = {"kunci": kunci, "id": f"UJI-{stempel}-1", "waktu_perangkat": stempel, "pekerja": "UJI",
             "label": "-", "bpm": 78.4, "spo2": 97.6, "bpm_sd": 1.85, "delta_bpm": None, "pi": 1.12,
             "n_valid": 13, "prediksi": "ringan", "cvl": None, "status": 0,
             "alasan": "Saturasi oksigen normal", "versi_model": "uji-web-app"}
    kasus = [
        ("valid A", dasar, "TERSIMPAN"),
        ("duplikat A", dasar, "DUPLIKAT"),
        ("tidak valid (bpm 999)", {**dasar, "id": f"UJI-{stempel}-2", "bpm": 999}, "DITOLAK"),
        ("valid B", {**dasar, "id": f"UJI-{stempel}-3", "bpm": 131.0, "prediksi": "berat",
                     "status": 2, "cvl": 82.5, "delta_bpm": 61.0,
                     "alasan": "Perlu tindakan segera"}, "TERSIMPAN"),
    ]
    hitung = {"TERSIMPAN": 0, "DUPLIKAT": 0, "DITOLAK": 0}
    semua_ok = True
    for nama, data, harap in kasus:
        t0 = time.time()
        kode, isi = kirim(url, data)
        ok = isi.startswith(harap)
        semua_ok &= ok
        for k in hitung:
            if isi.startswith(k):
                hitung[k] += 1
        print(f"{'OK ' if ok else 'XX '} {nama:24s} HTTP {kode}  {time.time() - t0:4.1f} dtk  → {isi}")
    with urllib.request.urlopen(url, timeout=30) as r:
        print("doGet:", r.read().decode("utf-8", "replace").strip())
    print(f"Ringkasan: {hitung['TERSIMPAN']} tersimpan, {hitung['DUPLIKAT']} DUPLIKAT, {hitung['DITOLAK']} ditolak")
    print("LULUS" if semua_ok else "GAGAL")
    sys.exit(0 if semua_ok else 1)


if __name__ == "__main__":
    main()
