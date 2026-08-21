#ifndef __WS2812_H__
#define __WS2812_H__

#include "main.h"
#include <stdint.h>

#define LED_COUNT   8

void WS2812_Init(void);
void WS2812_SetLED(uint16_t index, uint8_t r, uint8_t g, uint8_t b);
void WS2812_Send(void);
void WS2812_off(void);

#endif
