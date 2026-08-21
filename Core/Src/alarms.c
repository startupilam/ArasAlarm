#include "alarms.h"
#include "cmsis_os.h"

volatile uint8_t AlarmActive = 0;
extern  volatile uint8_t SlntMode;

void TPA3118_On(void)
{
    HAL_GPIO_WritePin(ALARM_GPIO_Port, ALARM_Pin, GPIO_PIN_SET);
}

void TPA3118_Off(void)
{
    HAL_GPIO_WritePin(ALARM_GPIO_Port, ALARM_Pin, GPIO_PIN_RESET);
}

void SPK_On(void)
{
    HAL_GPIO_WritePin(SPK_GPIO_Port, SPK_Pin, GPIO_PIN_SET);
}

void SPK_Off(void)
{
    HAL_GPIO_WritePin(SPK_GPIO_Port, SPK_Pin, GPIO_PIN_RESET);
}

void Alarm_On(void)
{
    AlarmActive = 1;
    if (!SlntMode) { TPA3118_On(); SPK_On(); }
}

void Alarm_Off(void)
{
    TPA3118_Off();
    SPK_Off();
    AlarmActive = 0;
}

// بوق کوتاه روی آمپلیفایر TPA3118 — بدون تغییر AlarmActive
void Alarm_Beep1(void)
{
    if (SlntMode) return;
    TPA3118_On(); SPK_On();
    osDelay(150);
    TPA3118_Off(); SPK_Off();
    osDelay(100);
}

void Alarm_Beep2(void)
{
    Alarm_Beep1();
    Alarm_Beep1();
}
