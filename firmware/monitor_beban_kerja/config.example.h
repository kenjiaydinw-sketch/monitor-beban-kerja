// =====================================================================
// config.example.h — CONTOH pengaturan. Salin menjadi config.h lalu isi.
// config.h berisi data rahasia dan TIDAK BOLEH diunggah ke GitHub
// (sudah tercantum di .gitignore).
// =====================================================================
#pragma once

// ---------- Identitas alat ----------
#define KODE_ALAT "MBK01"          // dipakai di id sesi: MBK01-<boot>-<sesi>

// ---------- Wi-Fi (WAJIB 2,4 GHz) ----------
#define WIFI_SSID     "nama_wifi_anda"
#define WIFI_PASSWORD "sandi_wifi_anda"

// ---------- Blynk IoT (salin dari blynk.cloud → Device → Device info) ----------
#define BLYNK_AKTIF 1               // 0 = Blynk dimatikan sama sekali
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxxxx"
#define BLYNK_TEMPLATE_NAME "Monitor Beban Kerja"
#define BLYNK_AUTH_TOKEN    "isi_token_device_blynk"
// Kosongkan ("") untuk memakai server bawaan. Isi misalnya "sgp1.blynk.cloud"
// jika konsol Blynk menampilkan server region tertentu.
#define BLYNK_SERVER ""
// 1 = memakai datastream tambahan V5–V9 (akun yang boleh > 5 datastream)
#define BLYNK_DATASTREAM_LENGKAP 0

// ---------- Google Sheets lewat Apps Script Web App ----------
#define SHEETS_AKTIF 1              // 0 = pengiriman ke Sheets dimatikan
#define SHEETS_URL   "https://script.google.com/macros/s/ISI_ID_DEPLOYMENT/exec"
#define SHEETS_KUNCI "isi_kunci_rahasia_yang_sama_dengan_script_properties"

// ---------- Pin (sesuaikan dengan rangkaian Anda) ----------
#define PIN_SDA_SENSOR 21           // MAX30102 → bus Wire
#define PIN_SCL_SENSOR 22
#define PIN_SDA_OLED   18           // OLED SSD1306 → bus Wire1
#define PIN_SCL_OLED   19
#define ALAMAT_OLED    0x3C         // alternatif 0x3D
#define FREKUENSI_I2C  100000       // kedua bus 100 kHz

// ---------- Kalibrasi ----------
// Selisih SpO2 alat terhadap oximeter jari pembanding (persen).
// Contoh: alat 96, oximeter 98 → isi 2.0
#define KOREKSI_SPO2 0.0f

// ---------- Daftar pekerja ----------
// { kode, usia, jenis kelamin 'L'/'P', DN istirahat awal (0 = belum diketahui) }
#define DAFTAR_PEKERJA {              \
    { "P01", 21, 'L', 0 },            \
    { "P02", 22, 'P', 0 },            \
    { "P03", 20, 'L', 0 },            \
  }
