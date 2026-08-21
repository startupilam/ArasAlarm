#ifndef __SIM800C_H__
#define __SIM800C_H__

#include "stm32f1xx_hal.h"
#include "cmsis_os.h"
#include <stdint.h>

// mutex محافظت از huart2 در برابر دسترسی همزمان Task_ConfigInit/Task_Alarm و Task_ReceiveSMS
extern osMutexId_t uart2_mutex;

extern UART_HandleTypeDef huart2;

#define SIM_RX_SIZE   512

extern char sim_rx[SIM_RX_SIZE];
extern volatile uint16_t sim_rx_index;

// توابع عمومی
void     SIM800_StartRX(void);
uint8_t  SIM800_WaitFor(const char *str, uint32_t timeout);
uint8_t  SIM800_SendCmd(const char *cmd, const char *expect, uint32_t timeout);

uint8_t  SIM800_Init(void);
uint8_t  SIM800_CheckSIM(void);
uint8_t  SIM800_WaitForNetwork(uint32_t timeout_ms);

// ارسال SMS انگلیسی — ورودی ASCII
uint8_t  SIM800_SendSMS_Text(const char *number, const char *text);

// ارسال SMS فارسی — ورودی UTF-8، تبدیل خودکار به UCS2
uint8_t  SIM800_SendSMS_Persian(const char *number, const char *utf8_text);

// شماره‌گیری صوتی و قطع پس از ring_ms — باید داخل uart2_mutex فراخوانی شود
void     SIM800_Call(const char *number, uint32_t ring_ms);

// خواندن RSSI — باید داخل uart2_mutex فراخوانی شود
// بازگشت: 0-31=مقدار RSSI، 99=نامشخص، 255=خطا
uint8_t  SIM800_GetRSSI(void);

// پارس URC دریافت SMS از بافر sim_rx
// فرمت ورودی: +CMT: "+98912...","","..."\r\n<text>\r\n
// بازگشت: 1=موفق، 0=فرمت نامعتبر
uint8_t  SIM800_ParseCMT(const char *buf,
                          char *number, uint8_t num_len,
                          char *text,   uint8_t text_len);

#endif
