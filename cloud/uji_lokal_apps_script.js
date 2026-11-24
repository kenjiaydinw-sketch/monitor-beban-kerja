// uji_lokal_apps_script.js — uji logika doPost/doGet TANPA Google (mock layanan).
// Jalankan: node cloud/uji_lokal_apps_script.js
// (Uji ke Web App asli ada di cloud/uji_web_app.py)
const fs = require('fs');
const path = require('path');
const vm = require('vm');

// ---------- Mock layanan Google Apps Script ----------
function buatSheet(nama) {
  const baris = [];
  const sheet = {
    nama, baris,
    appendRow: (r) => baris.push(r),
    getLastRow: () => baris.length,
    getMaxRows: () => 1000,
    setFrozenRows: () => {},
    getRange: (r, c, nr = 1, nc = 1) => ({
      getValue: () => baris[r - 1][c - 1],
      createTextFinder: (teks) => {
        const f = {
          matchEntireCell: () => f, matchCase: () => f,
          findNext: () => {
            for (let i = r; i < r + nr; i++) if (baris[i - 1] && String(baris[i - 1][c - 1]) === teks) return {};
            return null;
          },
        };
        return f;
      },
    }),
  };
  return sheet;
}
const sheets = {};
const ss = {
  getSheetByName: (n) => sheets[n] || null,
  insertSheet: (n) => (sheets[n] = buatSheet(n)),
  getSpreadsheetTimeZone: () => 'Asia/Jakarta',
};
const konteks = {
  SpreadsheetApp: { getActiveSpreadsheet: () => ss },
  PropertiesService: { getScriptProperties: () => ({ getProperty: (k) => (k === 'KUNCI_RAHASIA' ? 'kunci-uji' : null) }) },
  LockService: { getScriptLock: () => ({ tryLock: () => true, releaseLock: () => {} }) },
  ContentService: {
    MimeType: { TEXT: 'text' },
    createTextOutput: (t) => ({ teks: t, setMimeType() { return this; } }),
  },
  Utilities: { formatDate: (d) => d.toISOString() },
  Date, JSON, Math, String, isFinite, Object,
};
vm.createContext(konteks);
vm.runInContext(fs.readFileSync(path.join(__dirname, 'apps_script.gs'), 'utf8'), konteks);

// ---------- Uji ----------
let lolos = 0, gagal = 0;
function cek(kondisi, pesan) { if (kondisi) lolos++; else { gagal++; console.log('  GAGAL:', pesan); } }
const post = (obj) => konteks.doPost({ postData: { contents: typeof obj === 'string' ? obj : JSON.stringify(obj) } }).teks;

const dasar = {
  kunci: 'kunci-uji', id: 'MBK01-1-1', waktu_perangkat: 1764000000, pekerja: 'UJI', label: '-',
  bpm: 82.5, spo2: 97.1, bpm_sd: 2.1, delta_bpm: null, pi: 1.2, n_valid: 12, prediksi: 'ringan',
  cvl: null, status: 0, alasan: 'Saturasi oksigen normal', versi_model: 'sementara-v0',
};

cek(post(dasar) === 'TERSIMPAN', 'sesi pertama tersimpan');
cek(post(dasar) === 'DUPLIKAT', 'id sama → DUPLIKAT');
cek(post({ ...dasar, id: 'MBK01-1-2', bpm: 999 }).startsWith('DITOLAK: bpm'), 'bpm 999 ditolak');
cek(post({ ...dasar, id: 'MBK01-1-3', status: 2, spo2: null, prediksi: 'berat', cvl: 85.2 }) === 'TERSIMPAN', 'sesi kedua (spo2 null) tersimpan');
cek(post({ ...dasar, id: 'MBK01-1-4', kunci: 'salah' }) === 'DITOLAK: kunci salah', 'kunci salah ditolak');
cek(post('bukan json') === 'DITOLAK: JSON tidak valid', 'JSON rusak ditolak');
cek(post({ ...dasar, id: 'MBK01-1-5', spo2: 30 }).startsWith('DITOLAK: spo2'), 'spo2 30 ditolak');
cek(post({ ...dasar, id: 'MBK01-1-6', status: 3 }).startsWith('DITOLAK: status'), 'status 3 ditolak');
cek(post({ ...dasar, id: 'MBK01-1-7', prediksi: 'x' }).startsWith('DITOLAK: prediksi'), 'prediksi asing ditolak');
cek(post({ ...dasar, id: '=HYPERLINK(1)' }).startsWith('DITOLAK: id'), 'id berbahaya ditolak');
cek(post({ ...dasar, id: 'MBK01-1-8', alasan: '=1+1' }) === 'TERSIMPAN', 'alasan berawalan = tetap diterima');

const data = sheets['Data'].baris;
cek(data.length === 1 + 3, `lembar Data: header + 3 baris (ada ${data.length})`);
cek(data[0].join(',') === konteks.KOLOM.join(','), 'header sesuai bagian 11.1');
cek(data[1][13] === 'AMAN' && data[2][13] === 'TIDAK AMAN', 'status disimpan sebagai teks');
cek(data[2][6] === '' && data[2][12] === 85.2, 'null → sel kosong, angka tetap angka');
cek(data[1][2] instanceof Date && data[1][2].getTime() === 1764000000 * 1000, 'waktu_perangkat → Date');
cek(data[3][14] === "'=1+1", 'injeksi rumus dinetralkan');
cek(konteks.doGet({}).teks.startsWith('OK | baris: 3'), 'doGet: ' + konteks.doGet({}).teks);

console.log(`[uji_lokal_apps_script] lolos ${lolos}, gagal ${gagal}`);
process.exit(gagal ? 1 : 0);
