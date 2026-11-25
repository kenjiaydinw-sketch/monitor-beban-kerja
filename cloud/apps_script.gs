/**
 * apps_script.gs — Basis data LIFETIME untuk Monitor Beban Kerja
 * (Google Sheets + Google Apps Script Web App, sesuai Bab 10.6 modul)
 *
 * ESP32 mengirim satu ringkasan sesi (JSON, HTTPS POST) → doPost() →
 * satu baris baru di lembar "Data". Data tidak pernah dihapus otomatis.
 *
 * Fungsi:
 *   doPost(e)      : terima JSON, cek kunci, validasi, cegah duplikat, simpan
 *   doGet(e)       : cek status singkat dari browser (TIDAK mengembalikan data)
 *   siapkanSheet() : jalankan SEKALI secara manual: header, format, lembar
 *                    "Ringkasan" + grafik. Aman dijalankan ulang.
 *
 * Kunci rahasia disimpan di Project Settings → Script Properties dengan
 * nama KUNCI_RAHASIA (bukan di kode ini).
 *
 * PENTING: setiap kali kode ini diubah, buat versi deployment baru
 * (Deploy → Manage deployments → Edit → Version: New version → Deploy)
 * agar URL Web App yang sama memakai kode terbaru.
 */

var NAMA_DATA = 'Data';
var NAMA_RINGKASAN = 'Ringkasan';
var KOLOM = ['id', 'waktu_server', 'waktu_perangkat', 'pekerja', 'label', 'bpm', 'spo2', 'bpm_sd',
             'delta_bpm', 'pi', 'n_valid', 'prediksi', 'cvl', 'status', 'alasan', 'versi_model'];
var TEKS_STATUS = ['AMAN', 'WASPADA', 'TIDAK AMAN'];
var WARNA_STATUS = { 'AMAN': '#23C48E', 'WASPADA': '#ED9D00', 'TIDAK AMAN': '#D3435C' };  // sama dengan Blynk
var BARIS_CEK_DUPLIKAT = 500;

// ---------------------------------------------------------------------
// doPost: dipanggil ESP32
// ---------------------------------------------------------------------
function doPost(e) {
  var data;
  try {
    data = JSON.parse(e.postData.contents);
  } catch (err) {
    return balas_('DITOLAK: JSON tidak valid');
  }
  var kunci = PropertiesService.getScriptProperties().getProperty('KUNCI_RAHASIA');
  if (!kunci || data.kunci !== kunci) return balas_('DITOLAK: kunci salah');

  var galat = validasi_(data);
  if (galat) return balas_('DITOLAK: ' + galat);

  var lock = LockService.getScriptLock();
  if (!lock.tryLock(10000)) return balas_('SIBUK');   // ESP32 akan mencoba lagi
  try {
    var sheet = ambilSheetData_();
    if (sudahAda_(sheet, data.id)) return balas_('DUPLIKAT');
    sheet.appendRow(barisDari_(data));
    return balas_('TERSIMPAN');
  } finally {
    lock.releaseLock();
  }
}

// ---------------------------------------------------------------------
// doGet: status singkat (Web App bisa diakses siapa saja → jangan kirim data)
// ---------------------------------------------------------------------
function doGet(e) {
  var sheet = SpreadsheetApp.getActiveSpreadsheet().getSheetByName(NAMA_DATA);
  var jumlah = sheet ? Math.max(0, sheet.getLastRow() - 1) : 0;
  var terakhir = '-';
  if (jumlah > 0) {
    var w = sheet.getRange(sheet.getLastRow(), 2).getValue();
    terakhir = (w instanceof Date)
      ? Utilities.formatDate(w, SpreadsheetApp.getActiveSpreadsheet().getSpreadsheetTimeZone(), 'yyyy-MM-dd HH:mm:ss')
      : String(w);
  }
  return balas_('OK | baris: ' + jumlah + ' | terakhir: ' + terakhir);
}

// ---------------------------------------------------------------------
// Validasi tipe & rentang (bagian 11.2)
// ---------------------------------------------------------------------
function validasi_(d) {
  if (typeof d.id !== 'string' || !/^[A-Za-z0-9_-]{3,23}$/.test(d.id)) return 'id tidak valid';
  if (!angkaDalam_(d.bpm, 20, 250)) return 'bpm di luar rentang';
  if (d.spo2 !== null && d.spo2 !== undefined && !angkaDalam_(d.spo2, 50, 100)) return 'spo2 di luar rentang';
  if ([0, 1, 2].indexOf(d.status) < 0) return 'status tidak valid';
  if (['ringan', 'sedang', 'berat'].indexOf(d.prediksi) < 0) return 'prediksi tidak valid';
  if (typeof d.pekerja !== 'string' || d.pekerja.length < 1 || d.pekerja.length > 5) return 'pekerja tidak valid';
  if (d.waktu_perangkat !== null && d.waktu_perangkat !== undefined && !angkaDalam_(d.waktu_perangkat, 1600000000, 4102444800))
    return 'waktu_perangkat tidak valid';
  var opsional = ['bpm_sd', 'delta_bpm', 'pi', 'cvl'];
  for (var i = 0; i < opsional.length; i++) {
    var v = d[opsional[i]];
    if (v !== null && v !== undefined && (typeof v !== 'number' || !isFinite(v))) return opsional[i] + ' bukan angka';
  }
  if (typeof d.n_valid !== 'number' || d.n_valid < 0 || d.n_valid > 60) return 'n_valid tidak valid';
  return '';
}

function angkaDalam_(v, min, maks) {
  return typeof v === 'number' && isFinite(v) && v >= min && v <= maks;
}

// ---------------------------------------------------------------------
// Pembantu
// ---------------------------------------------------------------------
function balas_(teks) {
  return ContentService.createTextOutput(teks).setMimeType(ContentService.MimeType.TEXT);
}

function ambilSheetData_() {
  var ss = SpreadsheetApp.getActiveSpreadsheet();
  var sheet = ss.getSheetByName(NAMA_DATA);
  if (!sheet) {
    sheet = ss.insertSheet(NAMA_DATA);
    sheet.appendRow(KOLOM);
    sheet.setFrozenRows(1);
  }
  return sheet;
}

// Cari id di 500 baris terakhir saja (tetap cepat walau data bertambah bertahun-tahun)
function sudahAda_(sheet, id) {
  var akhir = sheet.getLastRow();
  if (akhir < 2) return false;
  var awal = Math.max(2, akhir - BARIS_CEK_DUPLIKAT + 1);
  var hasil = sheet.getRange(awal, 1, akhir - awal + 1, 1)
    .createTextFinder(id).matchEntireCell(true).matchCase(true).findNext();
  return hasil !== null;
}

// Cegah injeksi rumus: teks yang diawali = + - @ diberi apostrof
function aman_(v) {
  if (v === null || v === undefined) return '';
  var s = String(v).substring(0, 64);
  return /^[=+\-@]/.test(s) ? "'" + s : s;
}

function angkaAtauKosong_(v) {
  return (typeof v === 'number' && isFinite(v)) ? v : '';
}

function barisDari_(d) {
  var waktuPerangkat = (typeof d.waktu_perangkat === 'number') ? new Date(d.waktu_perangkat * 1000) : '';
  return [
    d.id,
    new Date(),                       // waktu_server (zona waktu spreadsheet: Asia/Jakarta)
    waktuPerangkat,                   // waktu pengukuran sebenarnya (NTP ESP32)
    aman_(d.pekerja),
    aman_(d.label === undefined ? '-' : d.label),
    d.bpm,
    angkaAtauKosong_(d.spo2),
    angkaAtauKosong_(d.bpm_sd),
    angkaAtauKosong_(d.delta_bpm),
    angkaAtauKosong_(d.pi),
    d.n_valid,
    d.prediksi,
    angkaAtauKosong_(d.cvl),
    TEKS_STATUS[d.status],
    aman_(d.alasan),
    aman_(d.versi_model)
  ];
}

// ---------------------------------------------------------------------
// siapkanSheet: jalankan SEKALI dari editor (pilih fungsi → Run).
// Aman dijalankan ulang: header ditulis ulang, aturan format diganti,
// lembar Ringkasan dibangun ulang tanpa menggandakan grafik.
// ---------------------------------------------------------------------
// Pasang rumus yang aman untuk semua lokal spreadsheet. Diuji 25 Nov 2026:
// pada lokal Indonesia (desimal koma) setFormula dengan pemisah "," gagal
// ("Error mengurai formula"). Coba versi koma dulu; jika hasilnya #ERROR!,
// pasang ulang dengan pemisah ";" (koma di dalam teks berkutip tidak diubah).
function pasangRumus_(range, rumus) {
  range.setFormula(rumus);
  SpreadsheetApp.flush();
  if (String(range.getDisplayValue()).indexOf('#ERROR') === 0) {
    range.setFormula(keTitikKoma_(rumus));
  }
}

function keTitikKoma_(rumus) {
  var hasil = '', dalamKutip = false;
  for (var i = 0; i < rumus.length; i++) {
    var c = rumus.charAt(i);
    if (c === '"') dalamKutip = !dalamKutip;
    hasil += (c === ',' && !dalamKutip) ? ';' : c;
  }
  return hasil;
}

function siapkanSheet() {
  var ss = SpreadsheetApp.getActiveSpreadsheet();
  ss.setSpreadsheetTimeZone('Asia/Jakarta');

  // ----- Lembar Data -----
  var data = ambilSheetData_();
  data.getRange(1, 1, 1, KOLOM.length).setValues([KOLOM]).setFontWeight('bold').setBackground('#E8EAED');
  data.setFrozenRows(1);
  var n = data.getMaxRows() - 1;
  data.getRange(2, 2, n, 2).setNumberFormat('yyyy-mm-dd hh:mm:ss');   // waktu_server, waktu_perangkat
  data.getRange(2, 6, n, 2).setNumberFormat('0.0');                   // bpm, spo2
  data.getRange(2, 8, n, 1).setNumberFormat('0.00');                  // bpm_sd
  data.getRange(2, 9, n, 1).setNumberFormat('0.0');                   // delta_bpm
  data.getRange(2, 10, n, 1).setNumberFormat('0.00');                 // pi
  data.getRange(2, 13, n, 1).setNumberFormat('0.0');                  // cvl
  var kolomStatus = data.getRange('N2:N');
  var aturan = Object.keys(WARNA_STATUS).map(function (teks) {
    return SpreadsheetApp.newConditionalFormatRule()
      .whenTextEqualTo(teks).setBackground(WARNA_STATUS[teks]).setFontColor('#FFFFFF')
      .setRanges([kolomStatus]).build();
  });
  data.setConditionalFormatRules(aturan);

  // ----- Lembar Ringkasan -----
  var r = ss.getSheetByName(NAMA_RINGKASAN);
  if (!r) r = ss.insertSheet(NAMA_RINGKASAN);
  r.getCharts().forEach(function (c) { r.removeChart(c); });   // cegah grafik ganda
  r.clear();

  r.getRange('A1').setValue('Ringkasan Monitoring Beban Kerja (diperbarui otomatis)').setFontWeight('bold').setFontSize(14);
  r.getRange('A2').setValue('Sumber: lembar Data. Riwayat Blynk hanya 1 minggu; di sini semua sesi tersimpan permanen.');

  // 4. Tabel ringkas per pekerja
  r.getRange('A4').setValue('Ringkasan per pekerja').setFontWeight('bold');
  pasangRumus_(r.getRange('A5'),
    '=IFERROR(QUERY(Data!A1:P, "select D, count(A), avg(F), avg(M), max(B) where A is not null ' +
    'group by D label D \'pekerja\', count(A) \'jumlah_sesi\', avg(F) \'rata_bpm\', avg(M) \'rata_cvl\', ' +
    'max(B) \'sesi_terakhir\'", 1), "Belum ada data")');
  r.getRange('C6:D50').setNumberFormat('0.0');
  r.getRange('E6:E50').setNumberFormat('yyyy-mm-dd hh:mm');

  // 2. Jumlah sesi per status per pekerja (kolom tetap → grafik stabil)
  r.getRange('G4').setValue('Sesi per status').setFontWeight('bold');
  r.getRange('G5:J5').setValues([['pekerja', 'AMAN', 'WASPADA', 'TIDAK AMAN']]).setFontWeight('bold');
  pasangRumus_(r.getRange('G6'), '=IFERROR(SORT(UNIQUE(FILTER(Data!D2:D, Data!D2:D<>""))), "")');
  pasangRumus_(r.getRange('H6'), '=ARRAYFORMULA(IF(G6:G50="", "", COUNTIFS(Data!D2:D, G6:G50, Data!N2:N, "AMAN")))');
  pasangRumus_(r.getRange('I6'), '=ARRAYFORMULA(IF(G6:G50="", "", COUNTIFS(Data!D2:D, G6:G50, Data!N2:N, "WASPADA")))');
  pasangRumus_(r.getRange('J6'), '=ARRAYFORMULA(IF(G6:G50="", "", COUNTIFS(Data!D2:D, G6:G50, Data!N2:N, "TIDAK AMAN")))');

  // 3. Distribusi prediksi TinyML
  r.getRange('L4').setValue('Prediksi intensitas (TinyML)').setFontWeight('bold');
  r.getRange('L5:M5').setValues([['prediksi', 'jumlah']]).setFontWeight('bold');
  r.getRange('L6:L8').setValues([['ringan'], ['sedang'], ['berat']]);
  pasangRumus_(r.getRange('M6'), '=COUNTIF(Data!L2:L, L6)');
  pasangRumus_(r.getRange('M7'), '=COUNTIF(Data!L2:L, L7)');
  pasangRumus_(r.getRange('M8'), '=COUNTIF(Data!L2:L, L8)');

  // 1. Tren BPM & SpO2 per sesi (semua waktu; rentang terbuka ikut bertambah)
  var tren = r.newChart().asLineChart()
    .addRange(data.getRange('B1:B')).addRange(data.getRange('F1:G'))
    .setTitle('Tren BPM dan SpO2 per sesi')
    .setOption('hAxis', { title: 'waktu server' })
    .setOption('legend', { position: 'bottom' })
    .setNumHeaders(1)
    .setPosition(12, 1, 0, 0).setOption('width', 720).setOption('height', 320)
    .build();
  r.insertChart(tren);

  var status = r.newChart().asBarChart()
    .addRange(r.getRange('G5:J50'))
    .setStacked()
    .setTitle('Jumlah sesi per status per pekerja')
    .setOption('colors', [WARNA_STATUS['AMAN'], WARNA_STATUS['WASPADA'], WARNA_STATUS['TIDAK AMAN']])
    .setOption('legend', { position: 'bottom' })
    .setNumHeaders(1)
    .setPosition(30, 1, 0, 0).setOption('width', 480).setOption('height', 300)
    .build();
  r.insertChart(status);

  var prediksi = r.newChart().asColumnChart()
    .addRange(r.getRange('L5:M8'))
    .setTitle('Distribusi prediksi ringan / sedang / berat')
    .setOption('legend', { position: 'none' })
    .setNumHeaders(1)
    .setPosition(30, 8, 0, 0).setOption('width', 420).setOption('height', 300)
    .build();
  r.insertChart(prediksi);

  SpreadsheetApp.flush();
  return 'siapkanSheet selesai';
}
