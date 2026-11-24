// uji.h — kerangka uji mini untuk g++ (tanpa pustaka luar)
#pragma once
#include <stdio.h>
#include <math.h>
#include <string.h>

static int g_lolos = 0, g_gagal = 0;

#define CEK(kondisi, ...) do {                                         \
    if (kondisi) { g_lolos++; }                                        \
    else { g_gagal++; printf("  GAGAL %s:%d: ", __FILE__, __LINE__);   \
           printf(__VA_ARGS__); printf("\n"); }                        \
  } while (0)

#define CEK_SAMA_STR(a, b) CEK(strcmp((a), (b)) == 0, "'%s' != '%s'", (a), (b))

static inline int ringkasanUji(const char* nama) {
  printf("[%s] lolos %d, gagal %d\n", nama, g_lolos, g_gagal);
  return g_gagal == 0 ? 0 : 1;
}
