#ifndef __OUTPUTS_H__
#define __OUTPUTS_H__

#include "stm32f1xx_hal.h"
#include "cmsis_os.h"

void BUZZER_on(void);
void LED1_on(void);
void LED2_on(void);
void LED3_on(void);
void LOGO_on(void);

void BUZZER_off(void);
void LED1_off(void);
void LED2_off(void);
void LED3_off(void);
void LOGO_off(void);

void BUZZER_blink1(void);
void BUZZER_blink3(void);
void LED1_blink(void);
void LED2_blink(void);
void LED3_blink(void);
void LOGO_blink(void);

// اعلان ارسال/دریافت پیامک: LED3 دو چشمک + یک بوق کوتاه
void Notify_SMS(void);

#endif
