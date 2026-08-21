#include "ws2812.h"
#include "zones.h"
#include "FreeRTOS.h"
#include "task.h"

extern TIM_HandleTypeDef htim3;

#define WS_ZERO  29
#define WS_ONE   58

uint16_t ws_buffer[LED_COUNT * 24 + 50];
uint8_t  led_data[8][3];

static void WS2812_Encode(void)
{
    uint16_t idx = 0;

    for (int i = 0; i < LED_COUNT; i++)
    {
        uint8_t g = led_data[i][1];
        uint8_t r = led_data[i][0];
        uint8_t b = led_data[i][2];

        uint8_t colors[3] = {g, r, b};

        for (int c = 0; c < 3; c++)
        {
            for (int bit = 0; bit < 8; bit++)
            {
                if (colors[c] & (1 << (7 - bit)))
                    ws_buffer[idx++] = WS_ONE;
                else
                    ws_buffer[idx++] = WS_ZERO;
            }
        }
    }

    for (int i = 0; i < 50; i++)
        ws_buffer[idx++] = 0;
}
void WS2812_SetLED(uint16_t index, uint8_t r, uint8_t g, uint8_t b)
{
    if (index >= LED_COUNT) return;

    led_data[index][0] = r;
    led_data[index][1] = g;
    led_data[index][2] = b;
}

void WS2812_Init(void)
{
	for(int i =0;i<LED_COUNT;i++)
	 {
	        WS2812_SetLED(i, 0, 0, 0); // Clear
	 }
	 WS2812_Send();
}

void WS2812_Send(void)
{
    // صبر برای اتمام DMA فریم قبلی
    // انتقال 8 LED ≈ 300µs — 20 تلاش × 1ms بیش از کافی است
    if (htim3.hdma[TIM_DMA_ID_CC1])
    {
        uint8_t tries = 0;
        while (htim3.hdma[TIM_DMA_ID_CC1]->State == HAL_DMA_STATE_BUSY && tries < 20)
        {
            osDelay(1);
            tries++;
        }
        if (htim3.hdma[TIM_DMA_ID_CC1]->State == HAL_DMA_STATE_BUSY)
            HAL_TIM_PWM_Stop_DMA(&htim3, TIM_CHANNEL_1);
    }

    // critical section: ISR‌های TIM2 و DMA هم mask می‌شوند (~20µs)
    // مانع از تأخیر encode→DMA start توسط RF ISR می‌شود
    taskENTER_CRITICAL();

    WS2812_Encode();

    htim3.State = HAL_TIM_STATE_READY;

    HAL_TIM_PWM_Start_DMA(&htim3, TIM_CHANNEL_1,
                          (uint32_t*)ws_buffer,
                          LED_COUNT * 24 + 50);

    taskEXIT_CRITICAL();
}






void WS2812_off(void)
{
    for(int i = 0; i < LED_COUNT; i++)
        WS2812_SetLED(i, 0, 0, 0);
    WS2812_Send();
}



