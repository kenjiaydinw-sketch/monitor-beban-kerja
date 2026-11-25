// sinyal_tiruan.h — pembangkit sinyal PPG tiruan untuk uji di komputer.
// Bentuk denyut: puncak sistolik + gelombang dikrotik (dua Gaussian).
// Nilai mentah meniru MAX30102: turun saat volume darah naik.
#pragma once
#include <math.h>
#include <stdint.h>
#include <random>

struct ParamPpg {
  float bpm = 75;
  float spo2 = 97;          // target SpO2 → menentukan rasio R
  float dcIr = 120000, dcRed = 90000;
  float piIr = 1.0f;        // amplitudo AC IR (% DC)
  float derau = 10;         // simpangan baku derau putih (hitungan ADC)
  float driftLinear = 0;    // perubahan DC per 5 detik (fraksi, mis. 0,01 = 1%)
  float driftSinus = 0;     // amplitudo goyangan baseline (fraksi DC)
  float fDrift = 0.25f;     // Hz (napas)
  float jitter = 0;         // variasi interval antardetak (fraksi)
  float selangSeling = 0;   // denyut ke-2, 4, … dikecilkan sebesar fraksi ini (meniru denyut lemah berselang)
  float fase0 = 0;
};

// R dari target SpO2 memakai kurva Maxim (akar yang lebih besar)
inline float rDariSpo2(float s) {
  const float a = 45.060f, b = -30.354f, c = s - 94.845f;
  const float d = b * b - 4 * a * c;
  return (-b + sqrtf(d > 0 ? d : 0)) / (2 * a);
}

inline float bentukDenyut(float fase) {      // fase 0..1
  const float s = (fase - 0.20f) / 0.07f, d = (fase - 0.50f) / 0.10f;
  return expf(-s * s) + 0.45f * expf(-d * d);
}

class PembangkitPpg {
 public:
  PembangkitPpg(const ParamPpg& p, uint32_t benih) : p_(p), rng_(benih), n01_(0, 1) {
    fase_ = p.fase0;
    periode_ = 60.0f / p.bpm;
    r_ = rDariSpo2(p.spo2);
  }
  void berikut(uint32_t& red, uint32_t& ir) {
    const float t = n_ / 50.0f;
    const float pulsa = bentukDenyut(fase_) * ((nDenyut_ % 2) ? (1.0f - p_.selangSeling) : 1.0f);
    const float base = 1.0f + p_.driftLinear * (t / 5.0f) + p_.driftSinus * sinf(2 * 3.14159265f * p_.fDrift * t);
    const float aIr = p_.piIr / 100.0f, aRed = aIr * r_;
    const float vIr = p_.dcIr * base * (1 - aIr * pulsa) + p_.derau * n01_(rng_);
    const float vRed = p_.dcRed * base * (1 - aRed * pulsa) + p_.derau * n01_(rng_);
    ir = (uint32_t)(vIr < 0 ? 0 : vIr);
    red = (uint32_t)(vRed < 0 ? 0 : vRed);
    fase_ += (1.0f / 50.0f) / periode_;
    if (fase_ >= 1.0f) {
      fase_ -= 1.0f;
      nDenyut_++;
      periode_ = 60.0f / p_.bpm * (1.0f + p_.jitter * n01_(rng_));
    }
    n_++;
  }
 private:
  ParamPpg p_;
  std::mt19937 rng_;
  std::normal_distribution<float> n01_;
  float fase_, periode_, r_;
  long n_ = 0;
  long nDenyut_ = 0;
};
