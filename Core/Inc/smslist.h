#ifndef __SMSLIST_H
#define __SMSLIST_H

#include <stdint.h>

// ---- زبان پیام‌ها ----
#define SMS_LANG_FA  0   // فارسی (پیش‌فرض)
#define SMS_LANG_EN  1   // English

void    SMS_SetLang(uint8_t lang);
uint8_t SMS_GetLang(void);

// ---- رویدادها ----
typedef enum {
    SMS_EVT_BOOT         = 0,  // دستگاه روشن و آماده
    SMS_EVT_ARM,               // سیستم arm شد
    SMS_EVT_DISARM,            // سیستم disarm شد
    SMS_EVT_ALARM_ZONE,        // زون تریگر شد
    SMS_EVT_ALARM_GAS,         // گاز تشخیص داده شد
    SMS_EVT_ALARM_BOTH,        // زون + گاز همزمان
    SMS_EVT_LOW_BATTERY,       // باتری کمتر از ۲۵٪
    SMS_EVT_ALARM_TEMP,        // دمای بیش از حد بالا
    SMS_EVT_PANIC,             // دستور panic از مستر
    SMS_EVT_ALARM_WIRELESS,    // سنسور بی‌سیم تریگر شد
    SMS_EVT_COUNT
} SMS_Event;

// ارسال پیام رویداد به همه شماره‌های ذخیره‌شده
// بازگشت: تعداد پیام‌های ارسال‌شده — 0 یعنی شکست یا بدون شماره
uint8_t SMS_SendAll(SMS_Event event);

// تماس صوتی با همه شماره‌های ذخیره‌شده — هر شماره ring_ms میلی‌ثانیه زنگ می‌خورد
void SMS_CallAll(uint32_t ring_ms);

#endif
