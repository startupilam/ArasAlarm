#include "outputs.h"

extern volatile uint8_t SlntMode;



void LED1_on(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_RESET);
    osDelay(100);
}

void LED2_on(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET);
    //osDelay(100);
}

void LED3_on(void)
{
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_RESET);
    osDelay(100);
}


void LOGO_on(void)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
    osDelay(100);
}


void BUZZER_on(void)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
    osDelay(100);
}

/////////////////////////////////////////////////////////////
/////////////////////////OFF/////////////////////////////////
void LED1_off(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_SET);
    osDelay(100);
}

void LED2_off(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET);
    //osDelay(100);
}

void LED3_off(void)
{
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_SET);
    osDelay(100);
}


void LOGO_off(void)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
    osDelay(100);
}


void BUZZER_off(void)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
    osDelay(100);
}
//////////////////////////////////////////////////////////////
//////////////////BLINK///////////////////////////////////////
//////////////////////////////////////////////////////////////


void LED1_blink(void)
{
    HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_3);
    osDelay(100);
}

void LED2_blink(void)
{
	 HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_4);
	 osDelay(100);
}

void LED3_blink(void)
{
	HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_12);
    osDelay(100);
}


void LOGO_blink(void)
{
	HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_6);
    osDelay(100);
}


void BUZZER_blink1(void)
{
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
	osDelay(100);
}

void Notify_SMS(void)
{
    // LED3 دو چشمک (روشن/خاموش × 2)
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_RESET); osDelay(100);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_SET);   osDelay(100);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_RESET); osDelay(100);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_SET);   osDelay(100);
    // یک بوق کوتاه — در حالت سکوت بوق نمی‌زند
    if (!SlntMode)
    {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);  osDelay(80);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
    }
}

void BUZZER_blink3(void)
{
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
	osDelay(100);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
	osDelay(100);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
	osDelay(100);
}


