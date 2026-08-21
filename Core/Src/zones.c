#include "zones.h"

// آرایه وضعیت زون‌ها
uint8_t zone_state[ZONE_COUNT] = {0};

// پین‌های زون‌ها (در صورت نیاز تغییر بده)

static uint16_t ZONE_PIN[ZONE_COUNT] = {
    GPIO_PIN_1, GPIO_PIN_2, GPIO_PIN_10, GPIO_PIN_11,
    GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_14, GPIO_PIN_15
};

// مقداردهی اولیه (در صورت نیاز)
void Zones_Init(void)
{
    for (int i = 0; i < ZONE_COUNT; i++)
        zone_state[i] = 0;
}

// خواندن وضعیت زون‌ها
void Zones_Read(void)
{
    for (int i = 0; i < ZONE_COUNT; i++)
    {
        if (HAL_GPIO_ReadPin(GPIOB, ZONE_PIN[i]) == GPIO_PIN_SET)
            zone_state[i] = 1;
        else
            zone_state[i] = 0;
    }
}

// گرفتن وضعیت یک زون
uint8_t Zone_GetState(uint8_t zone)
{
    if (zone >= ZONE_COUNT)
        return 0;

    return zone_state[zone];
}
