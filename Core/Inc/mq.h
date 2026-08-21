#ifndef __MQ_H__
#define __MQ_H__

#include "stm32f1xx_hal.h"

// آستانه تشخیص گاز (ADC 12bit: 0-4095)
#define MQ2_THRESHOLD        1000   // بالای این → گاز تشخیص داده شد
#define MQ2_CLEAR_THRESHOLD   900   // پایین این → هوا پاک شد (hysteresis)
#define MQ2_CONFIRM_COUNT       3   // تعداد نمونه‌های متوالی لازم برای تأیید

// مقدار خام ADC
uint16_t MQ2_Read(void);

// تشخیص گاز/دود
uint8_t MQ2_IsGasDetected(void);

#endif
