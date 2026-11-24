// Mock Arduino.h minimal untuk uji di komputer (g++)
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <stdlib.h>

#define PROGMEM
#define F(x) (x)

extern uint32_t g_millisTiruan;
inline uint32_t millis() { return g_millisTiruan; }
inline uint32_t micros() { return g_millisTiruan * 1000u; }
inline void delay(uint32_t ms) { g_millisTiruan += ms; }
inline void yield() {}
