#include "memory.h"
#include <string.h>

// مقایسه دو شماره با نادیده گرفتن کد کشور/پیشوند + یا صفر ابتدایی — فقط ۱۰ رقم آخر مقایسه می‌شود
// رفع مشکل: SIM800 گاهی شماره فرستنده را با فرمت متفاوت از شماره ذخیره‌شده گزارش می‌کند
// (مثلاً +989121234567 در مقابل 09121234567 یا 989121234567) و strcmp دقیق باعث رد شدن می‌شود
uint8_t Phone_NumbersMatch(const char *a, const char *b)
{
    uint8_t la = (uint8_t)strlen(a);
    uint8_t lb = (uint8_t)strlen(b);
    if (la < 7 || lb < 7) return (strcmp(a, b) == 0);  // شماره خیلی کوتاه — مقایسه دقیق

    uint8_t n = 10;
    if (la < n) n = la;
    if (lb < n) n = lb;

    return (strcmp(a + la - n, b + lb - n) == 0);
}

// ------------------ حافظه RAM ------------------
RemotePair remote_pairs[MAX_REMOTES];
uint8_t    remote_count = 0;

uint32_t sensor_list[MAX_SENSORS];
uint8_t  sensor_count = 0;

char phone_list[MAX_PHONES][16];
uint8_t phone_count = 0;

// bitmask زون‌های 24h: bit i = 1 یعنی zone (i+1) همیشه فعال است
uint8_t zone_hr24_mask = 0;

// bitmask زون‌های bypass: bit i = 1 یعنی zone (i+1) کاملاً غیرفعال است
uint8_t zone_bypass_mask = 0;

// حالت فعال/غیرفعال ذخیره‌شده در flash
uint8_t activemode_saved = 0;

// حالت سکوت ذخیره‌شده در flash
uint8_t silent_saved = 0;

// =====================================================
//                  ریموت‌ها
// =====================================================
uint8_t RemoteArmExists(uint32_t code)
{
    for (int i = 0; i < remote_count; i++)
        if (remote_pairs[i].arm_code == code) return 1;
    return 0;
}

uint8_t RemoteDisarmExists(uint32_t code)
{
    for (int i = 0; i < remote_count; i++)
        if (remote_pairs[i].disarm_code == code) return 1;
    return 0;
}

// بازگشت: 1=موفق | 2=تکراری | 3=پر | 4=نامعتبر
uint8_t RemoteAdd(uint32_t arm_code, uint32_t disarm_code)
{
    if (arm_code == 0 || disarm_code == 0) return 4;
    if (arm_code == disarm_code)           return 4;

    for (int i = 0; i < remote_count; i++)
        if (remote_pairs[i].arm_code == arm_code) return 2;

    if (remote_count >= MAX_REMOTES) return 3;

    remote_pairs[remote_count].arm_code    = arm_code;
    remote_pairs[remote_count].disarm_code = disarm_code;
    remote_count++;
    return 1;
}

// با هر یک از دو کد (arm یا disarm) ریموت پیدا و حذف می‌شود
uint8_t RemoteDelete(uint32_t code)
{
    for (int i = 0; i < remote_count; i++)
    {
        if (remote_pairs[i].arm_code == code || remote_pairs[i].disarm_code == code)
        {
            for (int j = i; j < remote_count - 1; j++)
                remote_pairs[j] = remote_pairs[j + 1];
            remote_count--;
            return 1;
        }
    }
    return 0;
}

void RemoteClearAll(void)
{
    remote_count = 0;
    memset(remote_pairs, 0, sizeof(remote_pairs));
}

// =====================================================
//                  سنسورهای بی‌سیم
// =====================================================
uint8_t SensorExists(uint32_t id)
{
    for (int i = 0; i < sensor_count; i++)
        if (sensor_list[i] == id)
            return 1;
    return 0;
}

uint8_t SensorAdd(uint32_t id)
{
    if (SensorExists(id)) return 2;
    if (sensor_count >= MAX_SENSORS) return 3;

    sensor_list[sensor_count++] = id;
    return 1;
}

uint8_t SensorDelete(uint32_t id)
{
    for (int i = 0; i < sensor_count; i++)
    {
        if (sensor_list[i] == id)
        {
            for (int j = i; j < sensor_count - 1; j++)
                sensor_list[j] = sensor_list[j + 1];
            sensor_count--;
            return 1;
        }
    }
    return 0;
}

void SensorClearAll(void)
{
    sensor_count = 0;
    memset(sensor_list, 0, sizeof(sensor_list));
}

// =====================================================
//                  شماره تلفن‌ها
// =====================================================
uint8_t PhoneExists(char *num)
{
    for (int i = 0; i < phone_count; i++)
        if (Phone_NumbersMatch(phone_list[i], num))
            return 1;
    return 0;
}

uint8_t PhoneAdd(char *num)
{
    if (PhoneExists(num)) return 2;
    if (phone_count >= MAX_PHONES) return 3;

    strncpy(phone_list[phone_count], num, 15);
    phone_list[phone_count][15] = '\0';
    phone_count++;
    return 1;
}

uint8_t PhoneDelete(char *num)
{
    for (int i = 0; i < phone_count; i++)
    {
        if (Phone_NumbersMatch(phone_list[i], num))
        {
            for (int j = i; j < phone_count - 1; j++)
                strcpy(phone_list[j], phone_list[j + 1]);
            phone_count--;
            return 1;
        }
    }
    return 0;
}

void PhoneClearAll(void)
{
    phone_count = 0;
    memset(phone_list, 0, sizeof(phone_list));
}

// =====================================================
//                  مستر
// =====================================================
char    master_phone[16]                   = {0};
char    master_token[MASTER_TOKEN_LEN + 1] = {0};
uint8_t master_set = 0;

uint8_t Master_IsSet(void) { return master_set; }

void Master_Clear(void)
{
    master_set = 0;
    memset(master_phone, 0, sizeof(master_phone));
    memset(master_token, 0, sizeof(master_token));
}

void Master_Set(const char *phone, const char *token)
{
    strncpy(master_phone, phone, 15);
    master_phone[15] = '\0';
    strncpy(master_token, token, MASTER_TOKEN_LEN);
    master_token[MASTER_TOKEN_LEN] = '\0';
    master_set = 1;
}

uint8_t Master_PhoneIs(const char *phone)
{
    return master_set && Phone_NumbersMatch(master_phone, phone);
}

// =====================================================
//                  ذخیره در Flash
// =====================================================
uint8_t Memory_Save(void)
{
	HAL_FLASH_Unlock();

    FLASH_EraseInitTypeDef Erase;
    uint32_t PageError;

    Erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    Erase.PageAddress = FLASH_ADDR;
    Erase.NbPages     = 1;

    if (HAL_FLASHEx_Erase(&Erase, &PageError) != HAL_OK)
    {
    	for(int i=0;i<10;i++)
        	BUZZER_blink3();
        HAL_FLASH_Lock();

        return 0;
    }

    uint32_t addr = FLASH_ADDR;

    // ذخیره تعدادها — هر کدام WORD (4 بایت) برای تراز‌بندی صحیح
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, remote_count); addr += 4;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, sensor_count); addr += 4;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, phone_count);  addr += 4;

    // ذخیره ریموت‌ها: WORD=arm_code | WORD=disarm_code (هر ریموت ۸ بایت)
    for (int i = 0; i < remote_count; i++)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, remote_pairs[i].arm_code);    addr += 4;
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, remote_pairs[i].disarm_code); addr += 4;
    }
    // ذخیره سنسورها
    for (int i = 0; i < sensor_count; i++)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, sensor_list[i]);
        addr += 4;
    }

    // ذخیره شماره‌ها
    for (int i = 0; i < phone_count; i++)
    {
        for (int j = 0; j < 16; j++)
        {
            HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr, phone_list[i][j]);
            addr += 2;
        }
    }

    // ذخیره مستر — فقط اگه تنظیم شده
    if (master_set)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, MASTER_MAGIC);
        addr += 4;
        for (int j = 0; j < 16; j++)
        {
            HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr, (uint16_t)master_phone[j]);
            addr += 2;
        }
        for (int j = 0; j <= MASTER_TOKEN_LEN; j++)
        {
            HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr, (uint16_t)master_token[j]);
            addr += 2;
        }
        // MASTER_TOKEN_LEN+1 = 11 halfwords = 22 bytes → 2 bytes padding برای 4-byte alignment
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr, 0x0000);
        addr += 2;
    }

    // ذخیره زون‌های 24h — داده به‌صورت WORD برای حفظ 4-byte alignment
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, HR24_MAGIC);                  addr += 4;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)zone_hr24_mask);    addr += 4;

    // ذخیره زون‌های bypass
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, BYPASS_MAGIC);                addr += 4;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)zone_bypass_mask);  addr += 4;

    // ذخیره حالت سکوت
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, SILENT_MAGIC);                addr += 4;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)silent_saved);      addr += 4;

    // ذخیره حالت فعال/غیرفعال — آدرس ثابت، مستقل از طول سایر داده‌ها
    {
        uint32_t am = ACTIVEMODE_FIXED_ADDR;
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,     am,     ACTIVEMODE_MAGIC);
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, am + 4, activemode_saved);
    }

    HAL_FLASH_Lock();
    return 1;
}

// =====================================================
//                  لود از Flash
// =====================================================
uint8_t Memory_Load(void)
{
    uint32_t addr = FLASH_ADDR;

    uint32_t rc = *(uint32_t*)addr; addr += 4;
    uint32_t sc = *(uint32_t*)addr; addr += 4;
    uint32_t pc = *(uint32_t*)addr; addr += 4;

    // Flash خام (0xFFFFFFFF) یا اطلاعات نامعتبر → بدون داده
    if (rc > MAX_REMOTES || sc > MAX_SENSORS || pc > MAX_PHONES)
    {
        remote_count = 0;
        sensor_count = 0;
        phone_count  = 0;
        return 1;
    }

    remote_count = (uint8_t)rc;
    sensor_count = (uint8_t)sc;
    phone_count  = (uint8_t)pc;
    //BUZZER_blink1();

    for (int i = 0; i < remote_count; i++)
    {
        remote_pairs[i].arm_code    = *(uint32_t*)addr; addr += 4;
        remote_pairs[i].disarm_code = *(uint32_t*)addr; addr += 4;
    }

    for (int i = 0; i < sensor_count; i++)
    {
        sensor_list[i] = *(uint32_t*)addr;
        addr += 4;
    }

    for (int i = 0; i < phone_count; i++)
    {
        for (int j = 0; j < 16; j++)
        {
            phone_list[i][j] = (char)(*(uint16_t*)addr);
            addr += 2;
        }
    }

    // لود مستر — 0xFFFFFFFF یا هر مقدار غیر از MASTER_MAGIC یعنی مستر تنظیم نشده
    uint32_t magic_m = *(uint32_t*)addr;
    if (magic_m == MASTER_MAGIC)
    {
        addr += 4;
        master_set = 1;
        for (int j = 0; j < 16; j++)                { master_phone[j]  = (char)(*(uint16_t*)addr); addr += 2; }
        for (int j = 0; j <= MASTER_TOKEN_LEN; j++) { master_token[j]  = (char)(*(uint16_t*)addr); addr += 2; }
        addr += 2;  // 2-byte alignment padding (matches Memory_Save)
    }
    else
    {
        Master_Clear();
        // addr پیشروی نمی‌کند — HR24 block بلافاصله بعد از phone data است
    }

    // لود زون‌های 24h
    uint32_t magic_h = *(uint32_t*)addr;
    if (magic_h == HR24_MAGIC)
    {
        addr += 4;
        zone_hr24_mask = (uint8_t)(*(uint32_t*)addr); addr += 4;
    }
    else
    {
        zone_hr24_mask = 0;
        addr += 8;
    }

    // لود زون‌های bypass
    uint32_t magic_b = *(uint32_t*)addr;
    if (magic_b == BYPASS_MAGIC)
    {
        addr += 4;
        zone_bypass_mask = (uint8_t)(*(uint32_t*)addr); addr += 4;
    }
    else
    {
        zone_bypass_mask = 0;
        addr += 8;
    }

    // لود حالت سکوت
    uint32_t magic_s = *(uint32_t*)addr;
    if (magic_s == SILENT_MAGIC)
    {
        addr += 4;
        silent_saved = (uint8_t)(*(uint32_t*)addr); addr += 4;
    }
    else
    {
        silent_saved = 0;
    }

    // لود حالت فعال/غیرفعال — از آدرس ثابت، مستقل از طول سایر داده‌ها
    {
        uint32_t am      = ACTIVEMODE_FIXED_ADDR;
        uint32_t magic_am = *(uint32_t*)am;
        activemode_saved  = (magic_am == ACTIVEMODE_MAGIC)
                            ? (uint8_t)(*(uint16_t*)(am + 4))
                            : 0;
    }

    return 1;
}
