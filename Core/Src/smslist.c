#include "smslist.h"
#include "sim800.h"
#include "memory.h"
#include "outputs.h"
#include <stdio.h>

extern volatile uint8_t SimMode;
extern volatile uint8_t notify_abort;
extern volatile uint8_t notify_zone_bits;
extern volatile uint8_t notify_wireless_bits;

// زبان فعال — پیش‌فرض فارسی
static uint8_t sms_lang = SMS_LANG_FA;

void    SMS_SetLang(uint8_t lang) { sms_lang = (lang <= SMS_LANG_EN) ? lang : SMS_LANG_FA; }
uint8_t SMS_GetLang(void)         { return sms_lang; }

// ---- جدول پیام‌های فارسی (UTF-8) ----
static const char * const MSG_FA[SMS_EVT_COUNT] = {
    [SMS_EVT_BOOT]        = "دستگاه فعال و آماده است ",
    [SMS_EVT_ARM]         = "هشدار: سیستم فعال شد.",
    [SMS_EVT_DISARM]      = "هشدار : سیستم غیرفعال شد.",
    [SMS_EVT_ALARM_ZONE]  = "هشدار: زون فعال شد!",
    [SMS_EVT_ALARM_GAS]   = "هشدار: نشت گاز تشخیص داده شد!",
    [SMS_EVT_ALARM_BOTH]  = "هشدار: زون فعال و نشت گاز!",
    [SMS_EVT_LOW_BATTERY]  = "هشدار: باتری ضعیف است.",
    [SMS_EVT_ALARM_TEMP]     = "هشدار: دمای دستگاه از 70 درجه بیشتر شد!",
    [SMS_EVT_PANIC]          = "هشدار اضطراری: دستور آژیر موقت فعال شد!",
    [SMS_EVT_ALARM_WIRELESS] = "هشدار: زون بیسیم فعال شد!",
};

// ---- جدول پیام‌های انگلیسی (ASCII) ----
static const char * const MSG_EN[SMS_EVT_COUNT] = {
    [SMS_EVT_BOOT]        = "Alarm System: Device is online and ready.",
    [SMS_EVT_ARM]         = "Alarm System: System is ARMED.",
    [SMS_EVT_DISARM]      = "Alarm System: System is DISARMED.",
    [SMS_EVT_ALARM_ZONE]  = "ALARM: Zone sensor triggered!",
    [SMS_EVT_ALARM_GAS]   = "ALARM: Gas leak detected!",
    [SMS_EVT_ALARM_BOTH]  = "ALARM: Zone + Gas leak detected!",
    [SMS_EVT_LOW_BATTERY]  = "Warning: Battery critically low (<25%).",
    [SMS_EVT_ALARM_TEMP]     = "WARNING: Device temperature exceeded 70 C!",
    [SMS_EVT_PANIC]          = "EMERGENCY: Panic alarm activated!",
    [SMS_EVT_ALARM_WIRELESS] = "ALARM: Wireless sensor triggered!",
};

// ساخت پیام فارسی برای زون‌های تریگرشده
// bits: بیت‌ماسک زون‌ها (bit0=زون1 ... bit7=زون8)
static void Build_ZoneMsg_FA(uint8_t bits, char *buf, uint8_t len)
{
    uint8_t count = 0;
    for (uint8_t i = 0; i < 8; i++)
        if (bits & (1u << i)) count++;

    if (count == 0) { snprintf(buf, len, "هشدار: زون فعال شد!"); return; }

    if (count == 1)
    {
        uint8_t zn = 0;
        while (!(bits & (1u << zn))) zn++;
        snprintf(buf, len, "هشدار: زون شماره %u فعال شده است!", (unsigned)(zn + 1u));
    }
    else
    {
        int pos = snprintf(buf, len, "هشدار: زون‌های ");
        uint8_t first = 1;
        for (uint8_t i = 0; i < 8 && pos < (int)len - 20; i++)
        {
            if (!(bits & (1u << i))) continue;
            if (!first) pos += snprintf(buf + pos, len - (uint8_t)pos, "، ");
            pos += snprintf(buf + pos, len - (uint8_t)pos, "%u", (unsigned)(i + 1u));
            first = 0;
        }
        snprintf(buf + pos, len - (uint8_t)pos, " فعال شده‌اند!");
    }
}

// ساخت پیام انگلیسی برای زون‌های تریگرشده
static void Build_ZoneMsg_EN(uint8_t bits, char *buf, uint8_t len)
{
    uint8_t count = 0;
    for (uint8_t i = 0; i < 8; i++)
        if (bits & (1u << i)) count++;

    if (count == 0) { snprintf(buf, len, "ALARM: Zone triggered!"); return; }

    if (count == 1)
    {
        uint8_t zn = 0;
        while (!(bits & (1u << zn))) zn++;
        snprintf(buf, len, "ALARM: Zone %u triggered!", (unsigned)(zn + 1u));
    }
    else
    {
        int pos = snprintf(buf, len, "ALARM: Zones ");
        uint8_t first = 1;
        for (uint8_t i = 0; i < 8 && pos < (int)len - 15; i++)
        {
            if (!(bits & (1u << i))) continue;
            if (!first) pos += snprintf(buf + pos, len - (uint8_t)pos, ", ");
            pos += snprintf(buf + pos, len - (uint8_t)pos, "%u", (unsigned)(i + 1u));
            first = 0;
        }
        snprintf(buf + pos, len - (uint8_t)pos, " triggered!");
    }
}

// ساخت پیام فارسی برای سنسورهای بی‌سیم تریگرشده
static void Build_WirelessMsg_FA(uint8_t bits, char *buf, uint8_t len)
{
    uint8_t count = 0;
    for (uint8_t i = 0; i < 8; i++)
        if (bits & (1u << i)) count++;

    if (count == 0) { snprintf(buf, len, "هشدار: زون بیسیم فعال شد!"); return; }

    if (count == 1)
    {
        uint8_t zn = 0;
        while (!(bits & (1u << zn))) zn++;
        snprintf(buf, len, "هشدار: زون بیسیم شماره %u تحریک شد!", (unsigned)(zn + 1u));
    }
    else
    {
        int pos = snprintf(buf, len, "هشدار: زون‌های بیسیم ");
        uint8_t first = 1;
        for (uint8_t i = 0; i < 8 && pos < (int)len - 20; i++)
        {
            if (!(bits & (1u << i))) continue;
            if (!first) pos += snprintf(buf + pos, len - (uint8_t)pos, "، ");
            pos += snprintf(buf + pos, len - (uint8_t)pos, "%u", (unsigned)(i + 1u));
            first = 0;
        }
        snprintf(buf + pos, len - (uint8_t)pos, " تحریک شدند!");
    }
}

// ساخت پیام انگلیسی برای سنسورهای بی‌سیم تریگرشده
static void Build_WirelessMsg_EN(uint8_t bits, char *buf, uint8_t len)
{
    uint8_t count = 0;
    for (uint8_t i = 0; i < 8; i++)
        if (bits & (1u << i)) count++;

    if (count == 0) { snprintf(buf, len, "ALARM: Wireless sensor triggered!"); return; }

    if (count == 1)
    {
        uint8_t zn = 0;
        while (!(bits & (1u << zn))) zn++;
        snprintf(buf, len, "ALARM: Wireless zone %u triggered!", (unsigned)(zn + 1u));
    }
    else
    {
        int pos = snprintf(buf, len, "ALARM: Wireless zones ");
        uint8_t first = 1;
        for (uint8_t i = 0; i < 8 && pos < (int)len - 15; i++)
        {
            if (!(bits & (1u << i))) continue;
            if (!first) pos += snprintf(buf + pos, len - (uint8_t)pos, ", ");
            pos += snprintf(buf + pos, len - (uint8_t)pos, "%u", (unsigned)(i + 1u));
            first = 0;
        }
        snprintf(buf + pos, len - (uint8_t)pos, " triggered!");
    }
}

uint8_t SMS_SendAll(SMS_Event event)
{
    if (!SimMode)               return 0;
    if (event >= SMS_EVT_COUNT) return 0;

    uint8_t sent = 0;

    // برای زون آلارم: پیام داینامیک با شماره زون(ها)
    static char zone_fa[120];
    static char zone_en[80];
    const char *msg_fa = MSG_FA[event];
    const char *msg_en = MSG_EN[event];

    if (event == SMS_EVT_ALARM_ZONE && notify_zone_bits)
    {
        Build_ZoneMsg_FA(notify_zone_bits, zone_fa, sizeof(zone_fa));
        Build_ZoneMsg_EN(notify_zone_bits, zone_en, sizeof(zone_en));
        msg_fa = zone_fa;
        msg_en = zone_en;
    }
    else if (event == SMS_EVT_ALARM_WIRELESS && notify_wireless_bits)
    {
        Build_WirelessMsg_FA(notify_wireless_bits, zone_fa, sizeof(zone_fa));
        Build_WirelessMsg_EN(notify_wireless_bits, zone_en, sizeof(zone_en));
        msg_fa = zone_fa;
        msg_en = zone_en;
    }

    for (uint8_t i = 0; i < phone_count; i++)
    {
        uint8_t ok;
        if (sms_lang == SMS_LANG_FA)
            ok = SIM800_SendSMS_Persian(phone_list[i], msg_fa);
        else
            ok = SIM800_SendSMS_Text(phone_list[i], msg_en);
        if (ok) sent++;
    }

    // اگر مستر در phone_list نیست، مستقیماً به master_phone ارسال می‌شود
    if (master_set && master_phone[0] && !PhoneExists(master_phone))
    {
        uint8_t ok;
        if (sms_lang == SMS_LANG_FA)
            ok = SIM800_SendSMS_Persian(master_phone, msg_fa);
        else
            ok = SIM800_SendSMS_Text(master_phone, msg_en);
        if (ok) sent++;
    }

    if (sent > 0) Notify_SMS();
    return sent;
}

// تماس صوتی با همه شماره‌های ذخیره‌شده — هر شماره ring_ms میلی‌ثانیه زنگ می‌خورد
// اگر notify_abort ست شود (پایان آلارم) تماس‌های باقی‌مانده لغو می‌شوند
void SMS_CallAll(uint32_t ring_ms)
{
    if (!SimMode) return;
    if (phone_count == 0 && !(master_set && master_phone[0])) return;

    if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
    for (uint8_t i = 0; i < phone_count; i++)
    {
        if (notify_abort) break;  // آلارم پایان یافت — تماس‌های باقی‌مانده لغو
        SIM800_Call(phone_list[i], ring_ms);
    }
    // اگر مستر در phone_list نیست، مستقیماً تماس گرفته می‌شود
    if (!notify_abort && master_set && master_phone[0] && !PhoneExists(master_phone))
        SIM800_Call(master_phone, ring_ms);
    if (uart2_mutex) osMutexRelease(uart2_mutex);
}
