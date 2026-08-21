#ifndef __ZONES_H__
#define __ZONES_H__

#include "main.h"
#include <stdint.h>

// تعداد زون‌ها (در صورت نیاز قابل افزایش است)
#define ZONE_COUNT 8

// وضعیت زون‌ها
extern uint8_t zone_state[ZONE_COUNT];

// تابع‌های عمومی
void Zones_Init(void);
void Zones_Read(void);
uint8_t Zone_GetState(uint8_t zone);

#endif
