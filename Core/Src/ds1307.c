#include "ds1307.h"

extern I2C_HandleTypeDef hi2c1;

static uint8_t BCD2DEC(uint8_t val) { return (val >> 4) * 10 + (val & 0x0F); }
static uint8_t DEC2BCD(uint8_t val) { return ((val / 10) << 4) | (val % 10); }

uint8_t DS1307_Init(void)
{
    if (HAL_I2C_IsDeviceReady(&hi2c1, DS1307_ADDR, 3, 100) != HAL_OK)
        return 0;

    // پاک کردن CH bit (bit7 رجیستر 0x00) — اگر 1 باشد اسیلاتور متوقف است
    uint8_t sec_reg;
    if (HAL_I2C_Mem_Read(&hi2c1, DS1307_ADDR, 0x00, 1, &sec_reg, 1, 100) != HAL_OK)
        return 0;
    sec_reg &= 0x7F;
    if (HAL_I2C_Mem_Write(&hi2c1, DS1307_ADDR, 0x00, 1, &sec_reg, 1, 100) != HAL_OK)
        return 0;

    // تنظیم صریح حالت 24ساعته: bit6 رجیستر 0x02 باید 0 باشد
    uint8_t hour_reg;
    if (HAL_I2C_Mem_Read(&hi2c1, DS1307_ADDR, 0x02, 1, &hour_reg, 1, 100) != HAL_OK)
        return 0;
    if (hour_reg & 0x40)  // اگر در حالت 12ساعته است اصلاح می‌شود
    {
        hour_reg &= 0x3F;
        if (HAL_I2C_Mem_Write(&hi2c1, DS1307_ADDR, 0x02, 1, &hour_reg, 1, 100) != HAL_OK)
            return 0;
    }

    return 1;
}

uint8_t DS1307_SetTime(const DS1307_Time *t)
{
    uint8_t data[7];
    data[0] = DEC2BCD(t->sec)   & 0x7F;  // CH=0 — اسیلاتور در حال کار
    data[1] = DEC2BCD(t->min);
    data[2] = DEC2BCD(t->hour)  & 0x3F;  // bit6=0 — حالت 24ساعته
    data[3] = DEC2BCD(t->day);
    data[4] = DEC2BCD(t->date);
    data[5] = DEC2BCD(t->month);
    data[6] = DEC2BCD(t->year);

    return (HAL_I2C_Mem_Write(&hi2c1, DS1307_ADDR, 0x00, 1, data, 7, 100) == HAL_OK) ? 1 : 0;
}

uint8_t DS1307_GetTime(DS1307_Time *t)
{
    uint8_t data[7];

    if (HAL_I2C_Mem_Read(&hi2c1, DS1307_ADDR, 0x00, 1, data, 7, 100) != HAL_OK)
        return 0;

    t->sec   = BCD2DEC(data[0] & 0x7F);  // ماسک CH bit
    t->min   = BCD2DEC(data[1]);
    t->hour  = BCD2DEC(data[2] & 0x3F);  // ماسک بیت‌های حالت 12/24ساعته
    t->day   = BCD2DEC(data[3]);
    t->date  = BCD2DEC(data[4]);
    t->month = BCD2DEC(data[5]);
    t->year  = BCD2DEC(data[6]);

    return 1;
}
