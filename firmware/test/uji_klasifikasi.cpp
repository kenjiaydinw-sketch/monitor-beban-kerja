// uji_klasifikasi.cpp — UJI KESETARAAN TinyML (bagian 12.5):
// prediksiBeban() di klasifikasi.h harus SAMA PERSIS dengan prediksi sklearn
// untuk semua baris firmware/test/uji_klasifikasi.csv (dibuat notebook Colab).
// Lokasi file bisa diganti lewat variabel lingkungan UJI_KLASIFIKASI_CSV / KLASIFIKASI_H (untuk uji alat).
#include "uji.h"
#include <stdlib.h>
#ifdef KLASIFIKASI_H
#include KLASIFIKASI_H
#else
#include "../monitor_beban_kerja/klasifikasi.h"
#endif

static float bacaAngka(const char* s) { return (*s == 0) ? NAN : strtof(s, nullptr); }

int main() {
  printf("-- Kesetaraan klasifikasi.h vs sklearn --\n");
  printf("   VERSI_MODEL = %s, simpul = %d\n", VERSI_MODEL, JUMLAH_SIMPUL_MODEL);
  const char* jalur = getenv("UJI_KLASIFIKASI_CSV");
  if (!jalur) jalur = "uji_klasifikasi.csv";
  FILE* f = fopen(jalur, "r");
  if (!f) {
    if (MODEL_SEMENTARA) {
      printf("   %s belum ada; klasifikasi.h masih versi sementara → uji dilewati\n", jalur);
      return ringkasanUji("uji_klasifikasi");
    }
    CEK(false, "%s tidak ditemukan padahal model sudah hasil ekspor", jalur);
    return ringkasanUji("uji_klasifikasi");
  }
  char baris[256];
  CEK(fgets(baris, sizeof(baris), f) && !strncmp(baris, "bpm,bpm_sd,delta_bpm,prediksi", 29), "header CSV");
  int n = 0, cocok = 0;
  while (fgets(baris, sizeof(baris), f)) {
    char* kolom[4] = {0};
    int k = 0;
    char* p = baris;
    kolom[k++] = p;
    for (; *p && k < 4; p++) if (*p == ',') { *p = 0; kolom[k++] = p + 1; }
    if (k < 4) continue;
    kolom[3][strcspn(kolom[3], "\r\n")] = 0;
    const float bpm = bacaAngka(kolom[0]), sd = bacaAngka(kolom[1]), dl = bacaAngka(kolom[2]);
    const char* c = prediksiBeban(bpm, sd, dl);
    n++;
    if (!strcmp(c, kolom[3])) cocok++;
    else printf("   beda: bpm %s sd %s delta %s → C %s, sklearn %s\n", kolom[0], kolom[1], kolom[2], c, kolom[3]);
  }
  fclose(f);
  printf("   %d/%d baris cocok (%.1f%%)\n", cocok, n, n ? 100.0 * cocok / n : 0.0);
  CEK(n >= 200, "minimal 200 baris uji (ada %d)", n);
  CEK(cocok == n, "kesetaraan harus 100%%");
  return ringkasanUji("uji_klasifikasi");
}
