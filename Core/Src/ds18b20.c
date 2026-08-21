#include "ds18b20.h"
#include "cmsis_os.h"

// تعداد چرخه CPU در هر میکروثانیه — یک‌بار در DS18B20_Init محاسبه می‌شود
static uint32_t _hclk_per_us = 72;

// ---------------- INIT ----------------
void DS18B20_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    _hclk_per_us = HAL_RCC_GetHCLKFreq() / 1000000U;
}

// ---------------- GPIO MODE SWITCH ----------------
static void Set_Pin_Output(void)
{
    GPIO_InitTypeDef s = {0};
    s.Pin   = TEMP_Pin;
    s.Mode  = GPIO_MODE_OUTPUT_PP;
    s.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(TEMP_GPIO_Port, &s);
}

static void Set_Pin_Input(void)
{
    GPIO_InitTypeDef s = {0};
    s.Pin  = TEMP_Pin;
    s.Mode = GPIO_MODE_INPUT;
    s.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(TEMP_GPIO_Port, &s);
}

// ---------------- DELAY ----------------
static void delay_us(uint16_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = (uint32_t)us * _hclk_per_us;
    while ((DWT->CYCCNT - start) < ticks);
}

// ---------------- 1-WIRE PRIMITIVES ----------------
static uint8_t OneWire_Reset(void)
{
    Set_Pin_Output();
    HAL_GPIO_WritePin(TEMP_GPIO_Port, TEMP_Pin, GPIO_PIN_RESET);
    delay_us(480);

    Set_Pin_Input();
    delay_us(80);

    uint8_t present = !HAL_GPIO_ReadPin(TEMP_GPIO_Port, TEMP_Pin);
    delay_us(400);
    return present;
}

static void OneWire_WriteBit(uint8_t bit)
{
    Set_Pin_Output();
    HAL_GPIO_WritePin(TEMP_GPIO_Port, TEMP_Pin, GPIO_PIN_RESET);
    delay_us(bit ? 5 : 60);

    Set_Pin_Input();
    delay_us(bit ? 55 : 5);
}

static uint8_t OneWire_ReadBit(void)
{
    Set_Pin_Output();
    HAL_GPIO_WritePin(TEMP_GPIO_Port, TEMP_Pin, GPIO_PIN_RESET);
    delay_us(2);

    Set_Pin_Input();
    delay_us(10);

    uint8_t bit = (uint8_t)HAL_GPIO_ReadPin(TEMP_GPIO_Port, TEMP_Pin);
    delay_us(50);
    return bit;
}

static void OneWire_WriteByte(uint8_t data)
{
    for (int i = 0; i < 8; i++)
    {
        OneWire_WriteBit(data & 0x01);
        data >>= 1;
    }
}

static uint8_t OneWire_ReadByte(void)
{
    uint8_t value = 0;
    for (int i = 0; i < 8; i++)
    {
        value >>= 1;
        if (OneWire_ReadBit())
            value |= 0x80;
    }
    return value;
}

// ---------------- READ TEMPERATURE ----------------
// بازگشت: واحد 0.1 درجه سانتیگراد — مثال: 235 = 23.5°C، 100- = 10.0-°C
// DS18B20_ERROR در صورت قطع سنسور یا خطای باس
int16_t DS18B20_ReadTemp(void)
{
    // ریست اول: شروع فرمان تبدیل دما
    if (!OneWire_Reset())
        return DS18B20_ERROR;

    OneWire_WriteByte(0xCC); // Skip ROM
    OneWire_WriteByte(0x44); // Convert T

    osDelay(750); // زمان تبدیل 12bit = 750ms

    // ریست دوم: اگر سنسور حین تبدیل قطع شده باشد اینجا خطا برمی‌گردد
    if (!OneWire_Reset())
        return DS18B20_ERROR;

    OneWire_WriteByte(0xCC);
    OneWire_WriteByte(0xBE); // Read Scratchpad

    uint8_t temp_l = OneWire_ReadByte();
    uint8_t temp_h = OneWire_ReadByte();

    int16_t raw = (int16_t)((uint16_t)(temp_h << 8) | temp_l);

    // raw واحد: 0.0625°C → raw * 10 / 16 = دما × 10
    return (int16_t)((raw * 10) / 16);
}
