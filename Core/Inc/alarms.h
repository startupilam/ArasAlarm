#ifndef __ALARMS_H
#define __ALARMS_H

#include "stm32f1xx_hal.h"
#include "main.h"
#include <stdint.h>

// مدت زمان فعال ماندن آلارم قبل از خاموش شدن خودکار (میلی‌ثانیه)
#define ALARM_TIMEOUT_MS   180000U   // 3 دقیقه

// وضعیت آلارم — قابل خواندن از سایر ماژول‌ها (WS2812، SMS، ...)
extern volatile uint8_t AlarmActive;

// کنترل مستقل هر خروجی
void TPA3118_On(void);
void TPA3118_Off(void);
void SPK_On(void);
void SPK_Off(void);

// کنترل هر دو با هم
void Alarm_On(void);
void Alarm_Off(void);

// بوق اعلان کوتاه — بدون تغییر AlarmActive
void Alarm_Beep1(void);  // یک بوق
void Alarm_Beep2(void);  // دو بوق

#endif
