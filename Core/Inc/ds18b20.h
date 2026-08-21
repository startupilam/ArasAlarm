#ifndef __DS18B20_H
#define __DS18B20_H

#include "stm32f1xx_hal.h"
#include "main.h"
#include <stdint.h>

// مقدار خطا — خارج از بازه دمایی واقعی
#define DS18B20_ERROR   ((int16_t)0x8000)

// آخرین دمای اندازه‌گیری‌شده توسط Task_Temp — واحد: 0.1°C
// DS18B20_ERROR یعنی سنسور در دسترس نیست
extern volatile int16_t g_temp_tenths;

// راه‌اندازی DWT برای تأخیر میکروثانیه‌ای — قبل از osKernelStart فراخوانی شود
void     DS18B20_Init(void);

// خواندن مستقیم دما — واحد: 0.1 درجه سانتیگراد (مثال: 235 = 23.5°C)
// در صورت خطا DS18B20_ERROR برمی‌گردد
int16_t  DS18B20_ReadTemp(void);

#endif
