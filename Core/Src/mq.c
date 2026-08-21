#include "mq.h"

extern ADC_HandleTypeDef hadc1;

// خواندن مقدار ADC — با بررسی خطا و stop صحیح
uint16_t MQ2_Read(void)
{
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK)
    {
        HAL_ADC_Stop(&hadc1);
        return 0;
    }
    uint16_t val = HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    return val;
}

// تشخیص گاز/دود — فقط بر اساس آستانه بالا
uint8_t MQ2_IsGasDetected(void)
{
    return (MQ2_Read() > MQ2_THRESHOLD) ? 1 : 0;
}
