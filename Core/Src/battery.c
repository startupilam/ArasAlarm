#include "battery.h"

extern ADC_HandleTypeDef hadc2;

// mutex محافظت از hadc2 در برابر دسترسی همزمان Task_MQ2 و Task_Alarm
static osMutexId_t s_adc2_mutex = NULL;

void Battery_Init(void)
{
    s_adc2_mutex = osMutexNew(NULL);
}

// میانگین BAT_SAMPLES نمونه برای کاهش نویز ADC
uint16_t Battery_ReadADC(void)
{
    if (s_adc2_mutex) osMutexAcquire(s_adc2_mutex, osWaitForever);

    uint32_t sum = 0;

    for (int i = 0; i < BAT_SAMPLES; i++)
    {
        HAL_ADC_Start(&hadc2);
        if (HAL_ADC_PollForConversion(&hadc2, 10) != HAL_OK)
        {
            HAL_ADC_Stop(&hadc2);
            if (s_adc2_mutex) osMutexRelease(s_adc2_mutex);
            return 0;
        }
        sum += HAL_ADC_GetValue(&hadc2);
        HAL_ADC_Stop(&hadc2);
    }

    if (s_adc2_mutex) osMutexRelease(s_adc2_mutex);
    return (uint16_t)(sum / BAT_SAMPLES);
}

// تبدیل ADC به ولتاژ باتری (میلی‌ولت) — بدون float
// V_adc  = adc * 3300 / 4095
// V_bat  = V_adc * (R1 + R2) / R2
uint16_t Battery_GetVoltage_mV(void)
{
    uint16_t adc     = Battery_ReadADC();
    uint32_t v_adc   = ((uint32_t)adc * 3300) / 4095;
    uint32_t v_bat   = v_adc * (BAT_R1_K + BAT_R2_K) / BAT_R2_K;
    return (uint16_t)v_bat;
}

// تبدیل ولتاژ به درصد شارژ
uint8_t Battery_GetPercent(uint16_t mv)
{
    if (mv >= BAT_V_100) return 100;
    if (mv >= BAT_V_75)  return 75;
    if (mv >= BAT_V_50)  return 50;
    if (mv >= BAT_V_25)  return 25;
    return 0;
}

// خواندن درصد شارژ در یک فراخوانی
uint8_t Battery_ReadPercent(void)
{
    return Battery_GetPercent(Battery_GetVoltage_mV());
}
