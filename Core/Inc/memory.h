#ifndef __MEMORY_H
#define __MEMORY_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

#define MAX_REMOTES      10
#define MAX_SENSORS      10
#define MAX_PHONES       10

#define FLASH_ADDR 0x0807F800

// ------------------ ساختار داده ------------------

typedef struct {
    uint32_t arm_code;    // کد کامل دکمه ARM
    uint32_t disarm_code; // کد کامل دکمه DISARM
} RemotePair;

extern RemotePair remote_pairs[MAX_REMOTES];
extern uint8_t    remote_count;

extern uint32_t sensor_list[MAX_SENSORS];
extern uint8_t  sensor_count;

extern char phone_list[MAX_PHONES][16];
extern uint8_t phone_count;

// ------------------ توابع عمومی ------------------
uint8_t Memory_Load(void);
uint8_t Memory_Save(void);

// مقایسه دو شماره تلفن با نادیده گرفتن کد کشور/صفر ابتدایی (فقط ۱۰ رقم آخر)
uint8_t Phone_NumbersMatch(const char *a, const char *b);

// ------------------ ریموت ------------------
uint8_t RemoteArmExists(uint32_t code);
uint8_t RemoteDisarmExists(uint32_t code);
uint8_t RemoteAdd(uint32_t arm_code, uint32_t disarm_code);
uint8_t RemoteDelete(uint32_t code);
void    RemoteClearAll(void);

// ------------------ سنسور ------------------
uint8_t SensorExists(uint32_t id);
uint8_t SensorAdd(uint32_t id);
uint8_t SensorDelete(uint32_t id);
void    SensorClearAll(void);

// ------------------ شماره تلفن ------------------
uint8_t PhoneExists(char *num);
uint8_t PhoneAdd(char *num);
uint8_t PhoneDelete(char *num);
void    PhoneClearAll(void);

// ------------------ زون‌های 24 ساعته ------------------
// هر بیت = یک زون: bit 0 = zone 1, bit 7 = zone 8
// زون 24h بدون نیاز به Activemode آلارم را تریگر می‌کند

#define HR24_MAGIC        0x000000B6UL
extern uint8_t zone_hr24_mask;

// ------------------ زون‌های غیرفعال (Bypass) ------------------
// زون bypass شده در هیچ حالتی (ARM/DISARM/24h) اخطار نمی‌دهد

#define BYPASS_MAGIC      0x000000C7UL
extern uint8_t zone_bypass_mask;

// ------------------ حالت سکوت ------------------
// وقتی فعال: هیچ بوق/آژیری نمی‌زند — فقط SMS و تماس صوتی
#define SILENT_MAGIC          0x000000D9UL
extern uint8_t silent_saved;

// ------------------ حالت فعال/غیرفعال ------------------
// در آدرس ثابت آخر صفحه flash ذخیره می‌شود — مستقل از طول سایر داده‌ها
// صفحه: 2048 بایت — داده‌های متغیر حداکثر ~600 بایت → آدرس +2040 کاملاً ایمن است
#define ACTIVEMODE_MAGIC       0x000000E1UL
#define ACTIVEMODE_FIXED_ADDR  (FLASH_ADDR + 2040U)
extern uint8_t activemode_saved;

// ------------------ مستر ------------------
// شماره‌ای که سیستم را جفت‌سازی کرده و می‌تواند آن را تنظیم کند

#define MASTER_TOKEN_LEN  10
#define MASTER_MAGIC      0x000000A5UL   // مقدار نگهبان در flash

extern char    master_phone[16];
extern char    master_token[MASTER_TOKEN_LEN + 1];
extern uint8_t master_set;

uint8_t Master_IsSet(void);
void    Master_Set(const char *phone, const char *token);
void    Master_Clear(void);
uint8_t Master_PhoneIs(const char *phone);

#endif
