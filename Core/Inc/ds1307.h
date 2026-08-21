#ifndef __DS1307_H
#define __DS1307_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

// آدرس 8بیتی برای HAL (7-bit=0x68 شیفت چپ)
#define DS1307_ADDR  (0x68 << 1)

typedef struct {
    uint8_t sec;    // ثانیه: 0-59
    uint8_t min;    // دقیقه: 0-59
    uint8_t hour;   // ساعت: 0-23  (24ساعته)
    uint8_t day;    // روز هفته: 1-7
    uint8_t date;   // روز ماه: 1-31
    uint8_t month;  // ماه: 1-12
    uint8_t year;   // سال: 0-99 (از 2000)
} DS1307_Time;

// راه‌اندازی: اسیلاتور را روشن می‌کند + حالت 24ساعته تنظیم می‌کند
// بازگشت: 1=موفق، 0=قطعه پیدا نشد یا خطای I2C
uint8_t DS1307_Init(void);

// نوشتن زمان — بازگشت: 1=موفق، 0=خطای I2C
uint8_t DS1307_SetTime(const DS1307_Time *t);

// خواندن زمان — بازگشت: 1=موفق، 0=خطای I2C
uint8_t DS1307_GetTime(DS1307_Time *t);

#endif
