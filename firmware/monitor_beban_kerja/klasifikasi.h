// =====================================================================
// klasifikasi.h — LAPISAN EDGE PROCESSING: TinyML (pohon keputusan)
//
// >>> VERSI SEMENTARA (Fase 1) <<<
// File ini akan DITIMPA OTOMATIS oleh notebook ml/ML_Beban_Kerja_PAMAP2.ipynb
// (fungsi ekspor_ke_c) setelah model dilatih dengan data PAMAP2 di Colab.
// Aturan sementara: BPM ≤ 100 → "ringan", selain itu → "sedang".
// =====================================================================
#pragma once
#include <math.h>

#define VERSI_MODEL "sementara-v0"
#define MODEL_SEMENTARA 1
#define JUMLAH_SIMPUL_MODEL 3

// bpm, bpmSd, deltaBpm: fitur sesi dari fitur.h (deltaBpm boleh NAN)
inline const char* prediksiBeban(float bpm, float bpmSd, float deltaBpm) {
  (void)bpmSd; (void)deltaBpm;
  return (bpm <= 100.0f) ? "ringan" : "sedang";
}
