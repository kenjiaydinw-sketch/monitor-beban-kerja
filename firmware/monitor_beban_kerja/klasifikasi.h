// =====================================================================
// klasifikasi.h — LAPISAN EDGE PROCESSING: TinyML (pohon keputusan)
// DIBUAT OTOMATIS oleh ml/ML_Beban_Kerja_PAMAP2.ipynb (ekspor_ke_c). JANGAN DIEDIT MANUAL.
//
// Sumber data : PAMAP2 Physical Activity Monitoring (Reiss, 2012), UCI ML Repository, doi:10.24432/C5NW2H, CC BY 4.0
// Tanggal latih: 2026-11-25
// Jendela     : 15 detik, 12 aktivitas protokol, 1253 jendela, 9 subjek
// Pohon utama : Decision Tree depth 3, fitur ['bpm'], 15 simpul,
//               F1 macro LOSO 0.771 (baseline 0.207)
// Pohon cadangan (dipakai jika deltaBpm = NAN): fitur ['bpm'], 15 simpul,
//               F1 macro LOSO 0.771
// Ambang dibulatkan 2 desimal (juga di model sklearn) dan ditulis sebagai literal double
// agar prediksi sama persis dengan sklearn (diuji firmware/test/uji_klasifikasi.cpp).
// =====================================================================
#pragma once
#include <math.h>

#define VERSI_MODEL "dt3-pamap2-2026-11-25"
#define MODEL_SEMENTARA 0
#define JUMLAH_SIMPUL_MODEL 15

inline const char* pohonUtama_(float bpm, float bpmSd, float deltaBpm) {
  (void)bpm; (void)bpmSd; (void)deltaBpm;
  if (bpm <= 93.94) {
    if (bpm <= 91.94) {
      if (bpm <= 82.06) {
        return "ringan";
      } else {
        return "ringan";
      }
    } else {
      if (bpm <= 93.05) {
        return "ringan";
      } else {
        return "ringan";
      }
    }
  } else {
    if (bpm <= 136.33) {
      if (bpm <= 107.83) {
        return "sedang";
      } else {
        return "sedang";
      }
    } else {
      if (bpm <= 159.59) {
        return "berat";
      } else {
        return "berat";
      }
    }
  }
}

// bpm, bpmSd, deltaBpm: fitur sesi dari fitur.h (deltaBpm boleh NAN)
inline const char* prediksiBeban(float bpm, float bpmSd, float deltaBpm) {
  return pohonUtama_(bpm, bpmSd, deltaBpm);
}
