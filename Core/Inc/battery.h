#ifndef __BATTERY_H__
#define __BATTERY_H__

#include "stm32f1xx_hal.h"
#include "cmsis_os.h"
#include <stdint.h>

// مقاومت‌های تقسیم‌کننده ولتاژ (کیلواهم)
#define BAT_R1_K     100    // 100kΩ
#define BAT_R2_K      33    //  33kΩ

// آستانه‌های شارژ باتری 12V سرب‌اسید (میلی‌ولت)
#define BAT_V_100   12600
#define BAT_V_75    12400
#define BAT_V_50    12200
#define BAT_V_25    12000

// آستانه تشخیص برق شهری: شارژر وصل → ولتاژ بالای ۱۳V
// باتری تنها حتی ۱۰۰٪ شارژ هم زیر ۱۲.۷V می‌ماند
#define BAT_MAINS_MV  13000

// تعداد نمونه برای میانگین‌گیری
#define BAT_SAMPLES     8

// راه‌اندازی mutex — بعد از osKernelInitialize و قبل از osKernelStart فراخوانی شود
void Battery_Init(void);

// خواندن میانگین ADC
uint16_t Battery_ReadADC(void);

// ولتاژ باتری به میلی‌ولت (بدون float)
uint16_t Battery_GetVoltage_mV(void);

// درصد شارژ از روی ولتاژ
uint8_t Battery_GetPercent(uint16_t mv);

// ترکیب هر سه: خواندن + تبدیل + درصد
uint8_t Battery_ReadPercent(void);

#endif
