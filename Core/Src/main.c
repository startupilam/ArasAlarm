/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "battery.h"
#include "ds18b20.h"
#include "ds1307.h"
#include "alarms.h"
#include "zones.h"
#include "mq.h"
#include "sim800.h"
#include "memory.h"
#include "smslist.h"
#include "inputs.h"
#include "outputs.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */



volatile uint8_t LearnMode = 0;
volatile uint8_t sLearnMode = 0;
volatile uint8_t Activemode = 0;
volatile uint8_t SlntMode = 0;
volatile uint8_t GasMode = 0;
volatile uint8_t SimMode = 0;


typedef struct {
    char number[16];
    char text[160];
} SMS_Message;




//////////////////////////////////////////////////////////////////////
volatile uint32_t LearnTimeout = 1000;
volatile uint8_t wsupdate=1;
volatile uint32_t ASK_DATA_GET     = 0;   // 315MHz (PC8)
volatile uint32_t ASK_DATA_GET_433 = 0;   // 433MHz (PC10)
volatile uint8_t sensor_trigger_mask = 0; // بیت i: سنسور بیسیم i تریگر شده — تا disarm بنفش می‌ماند

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
ADC_HandleTypeDef hadc2;
DMA_HandleTypeDef hdma_adc1;

I2C_HandleTypeDef hi2c1;


TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;
DMA_HandleTypeDef hdma_tim3_ch1_trig;

UART_HandleTypeDef huart2;

/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};




/* USER CODE BEGIN PV */

osThreadId_t taskConfigInitHandle;
osThreadId_t taskAlarmHandle;
osThreadId_t taskMQ2Handle;
osThreadId_t taskTempHandle;
osThreadId_t taskReceiveSMSHandle;
osThreadId_t taskKeyLearnHandle;
osThreadId_t taskAskLearnHandle;
osThreadId_t taskWS2812Handle;

static const osThreadAttr_t attrConfigInit  = { .name="ConfigInit",  .stack_size=768,  .priority=osPriorityHigh };  // SMS_SendAll+PDU chain ~420 bytes — 512 tight
static const osThreadAttr_t attrAlarm       = { .name="Alarm",       .stack_size=1024, .priority=osPriorityHigh };
static const osThreadAttr_t attrMQ2         = { .name="MQ2",         .stack_size=512,  .priority=osPriorityHigh };
static const osThreadAttr_t attrTemp        = { .name="Temp",        .stack_size=512,  .priority=osPriorityHigh };  // DS18B20 chain: 220 bytes — 256 too tight
static const osThreadAttr_t attrRecvSMS     = { .name="ReceiveSMS",  .stack_size=2048, .priority=osPriorityHigh };
static const osThreadAttr_t attrKeyLearn    = { .name="KeyLearn",    .stack_size=512,  .priority=osPriorityHigh };
static const osThreadAttr_t attrAskLearn    = { .name="AskLearn",    .stack_size=1024, .priority=osPriorityHigh };  // SMS_SendAll+PDU chain overtops 512 — 256 OVERFLOWS too
static const osThreadAttr_t attrWS2812      = { .name="WS2812",      .stack_size=1024, .priority=osPriorityHigh };  // max 260 bytes — 3072 was wasteful
static const osThreadAttr_t attrNotify      = { .name="Notify",      .stack_size=1024, .priority=osPriorityNormal }; // پس‌زمینه: SMS + تماس آلارم
static const osThreadAttr_t attrCSQ         = { .name="CSQ",         .stack_size=256,  .priority=osPriorityLow    }; // بررسی دوره‌ای آنتن هر ۳۰ ثانیه

// mutex محافظت از huart2 — جلوگیری از دسترسی همزمان Task_Alarm و Task_ReceiveSMS
osMutexId_t uart2_mutex = NULL;

osThreadId_t taskNotifyHandle;

// رویداد آلارم برای Task_Notify و پرچم لغو تماس هنگام پایان آلارم
volatile SMS_Event notify_event     = SMS_EVT_COUNT;  // رویداد آلارم (SMS + تماس)
volatile SMS_Event notify_sms_event = SMS_EVT_COUNT;  // رویداد وضعیت (فقط SMS، بدون تماس)
volatile uint8_t   notify_abort     = 0;
volatile uint8_t   notify_zone_bits     = 0;  // بیت‌ماسک زون‌های سیمی تریگرشده
volatile uint8_t   notify_wireless_bits = 0;  // بیت‌ماسک سنسورهای بی‌سیم تریگرشده

// فلگ‌های Task_Notify: 0x01=آلارم(SMS+تماس)  0x02=وضعیت(فقط SMS)
#define NOTIFY_FLAG_ALARM  0x01U
#define NOTIFY_FLAG_SMS    0x02U

// نمایش موقت شارژ باطری روی RGB — ۱۰ تیک × ۵۰۰ms = ۵ ثانیه
volatile uint8_t batt_show_ticks = 0;  // وقتی > 0 نمایش باطری فعال است
volatile uint8_t batt_show_pct   = 0;  // درصد شارژ برای نمایش

// وضعیت آنتن — توسط Task_CSQ هر ۳۰ ثانیه به‌روز می‌شود
volatile uint8_t signal_weak = 0;  // 1 = RSSI ≤ 9 (آنتن خیلی ضعیف)

// تأخیر ورود/خروج — توسط Task_WS2812 برای نمایش چشمک استفاده می‌شود
volatile uint8_t exit_delay_active  = 0;  // در حال شمارش معکوس خروج (arm شد، منتظر خروج)
volatile uint8_t entry_delay_active = 0;  // در حال شمارش معکوس ورود (زون تریگر، فرصت disarm)

// دستور اضطراری panic — ۲۰ ثانیه آلارم فوری بدون نیاز به arm
volatile uint8_t panic_active = 0;

// تریگر سنسور بی‌سیم — توسط Task_AskLearn هنگام دریافت کد سنسور شناخته‌شده در حالت arm ست می‌شود
volatile uint8_t wireless_alarm        = 0;
volatile uint8_t wireless_trigger_mask = 0;  // بیت‌ماسک سنسورهایی که آلارم را تریگر کردند


/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_TIM3_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
static void MX_ADC2_Init(void);
static void MX_IWDG_Init(void);
void StartDefaultTask(void *argument);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */





// --- RF decoder دو کانال: PC8=315MHz  PC10=433MHz ---
typedef struct { uint32_t code; uint8_t bits; } RF_State;

static RF_State rf_315 = {0, 0};
static RF_State rf_433 = {0, 0};

static void RF_Decode(RF_State *s, uint32_t p, uint8_t was_high, volatile uint32_t *out)
{
    if (!was_high) {
        if (p > 400 && p < 700) { s->code = 0; s->bits = 0; }
        return;
    }
    if      (p > 10 && p < 30) { s->code <<= 1;               s->bits++; }
    else if (p > 45 && p < 75) { s->code <<= 1; s->code |= 1; s->bits++; }
    else                       { s->code = 0; s->bits = 0; return; }

    if (s->bits == 24) { *out = s->code; s->code = 0; s->bits = 0; }
}

void RF_ReadPulse_315(uint32_t p, uint8_t was_high) { RF_Decode(&rf_315, p, was_high, &ASK_DATA_GET);     }
void RF_ReadPulse_433(uint32_t p, uint8_t was_high) { RF_Decode(&rf_433, p, was_high, &ASK_DATA_GET_433); }


void Task_ConfigInit(void *argument)
{
	Zones_Init();
	LED1_off();
	LED2_off();
	LED3_off();

	osDelay(1000);  // فرصت settle برای SIM800 بعد از هر نوع ریست

	if(SIM800_Init())
	{
		//BUZZER_blink1();  // 1 بوق = ماژول پاسخ داد
	}
	else
	{
		// بوق بوق = ماژول جواب نداد (UART قطع یا SIM800 تغذیه ندارد)
		BUZZER_blink1(); osDelay(300); BUZZER_blink1();
	}
	osDelay(2000);

	if(SIM800_CheckSIM())
	{
		// انتظار تا ۶۰ ثانیه برای ثبت در شبکه
		SIM800_WaitForNetwork(60000);
		SimMode=1;
		wsupdate=1;
		BUZZER_blink1();  // بوق دوم = سیم‌کارت آماده است
	}
	else
	{
		// بوق بوق بوق = ماژول OK ولی سیم‌کارت شناسایی نشد
		BUZZER_blink3();
	}
	osDelay(2000);

	Memory_Load();
	Activemode = activemode_saved;  // بازگرداندن حالت قبل از قطع برق
	SlntMode   = silent_saved;      // بازگرداندن حالت سکوت
	wsupdate = 1;
	if (Master_IsSet()) LOGO_on();  // مستر از قبل تعریف شده — نشانگر روشن

	DS1307_Init();

	// همه تنظیمات تمام شد — پیام آمادگی به همه شماره‌های ذخیره‌شده
	//SIM800_SendSMS_Text("09180689868","SALAM!");

	SMS_SendAll(SMS_EVT_BOOT);

	// کار تمام شد — task در خواب می‌ماند
	while(1) { osDelay(5000); }
}


void Task_WS2812(void *argument)
{
    WS2812_Init();

    uint8_t  leds[8][3];
    uint8_t  zone_alarm_mask = 0;
    uint8_t  prev_activemode = 0;

    while (1)
    {

        // یک‌بار خواندن همه فلگ‌های volatile — ثبات در طول فریم
        uint8_t act   = Activemode;
        uint8_t alarm = AlarmActive;
        uint8_t gas   = GasMode;
        uint8_t sim   = SimMode;

        // ---- تشخیص تغییر حالت پایه — هر تغییری فوری wsupdate می‌زند ----
        {
            static uint8_t p_act=0xFF, p_alarm=0, p_gas=0, p_sim=0, p_bypass=0xFF;
            if (act    != p_act   || alarm != p_alarm ||
                gas    != p_gas   || sim   != p_sim   ||
                zone_bypass_mask != p_bypass)
            {
                wsupdate = 1;
                p_act    = act;   p_alarm  = alarm;
                p_gas    = gas;   p_sim    = sim;
                p_bypass = zone_bypass_mask;
            }
        }

        // ---- ثبت پایدار زون‌های تریگرشده در حالت فعال ----
        // هر 500ms: هر زونی که در حالت arm تریگر شود OR می‌شود — تا disarm پاک نمی‌شود
        // پوشش کامل: قبل از آلارم، حین آلارم، زون‌های اضافه‌شده بعد از شروع آلارم
        if (act)
        {
            Zones_Read();
            uint8_t old_mask = zone_alarm_mask;
            for (int i = 0; i < 8; i++)
                if (Zone_GetState(i) && !(zone_bypass_mask & (1u << i)))
                    zone_alarm_mask |= (1u << i);
            if (zone_alarm_mask != old_mask)
                wsupdate = 1;  // زون جدید تریگر شد — نمایش فوری به‌روز شود
        }

        // ---- پاکسازی mask‌ها هنگام disarm ----
        if (prev_activemode && !act)
        {
            zone_alarm_mask = 0;
            taskENTER_CRITICAL();
            sensor_trigger_mask = 0;
            taskEXIT_CRITICAL();
            wsupdate = 1;
        }
        prev_activemode = act;

        // ---- رنگ پایه ----
        uint8_t r, g, b;
        if      (alarm) { r=255; g=0;   b=0;   }
        else if (gas)   { r=255; g=80;  b=0;   }
        else if (act)   { r=0;   g=255; b=0;   }
        else if (sim)   { r=0;   g=0;   b=255; }
        else            { r=255; g=60;  b=0;   }

        for (int i = 0; i < 8; i++)
        {
            leds[i][0] = r;
            leds[i][1] = g;
            leds[i][2] = b;
        }

        // ---- زون‌های تریگرشده: قرمز تا disarm ----
        for (int i = 0; i < 8; i++)
            if (zone_alarm_mask & (1u << i))
            {
                leds[i][0] = 255; leds[i][1] = 0; leds[i][2] = 0;
            }

        // ---- سنسورهای بیسیم: بنفش تا disarm ----
        for (int i = 0; i < 8; i++)
            if ((sensor_trigger_mask & (1u << i)) && !(zone_alarm_mask & (1u << i)))
            {
                leds[i][0] = 128; leds[i][1] = 0; leds[i][2] = 128;
            }

        // ---- زون‌های لحظه‌ای در حالت غیرفعال: قرمز تا زمانی که تریگر است ----
        // فقط وقتی disarm و بدون آلارم — wsupdate فقط روی تغییر واقعی mask ست می‌شود
        // (قبلاً wsupdate=1 بدون قید و شرط بود → ارسال WS2812 هر 500ms برای همیشه در حالت disarm
        //  و افزایش بی‌مورد برخورد با ISR تایمر RF → پرش رنگ گاه‌به‌گاه)
        if (!act && !alarm)
        {
            static uint8_t prev_idle_zone_mask = 0;
            Zones_Read();
            uint8_t idle_zone_mask = 0;
            for (int i = 0; i < 8; i++)
            {
                if (Zone_GetState(i))
                {
                    idle_zone_mask |= (1u << i);
                    leds[i][0] = 255; leds[i][1] = 0; leds[i][2] = 0;
                }
            }
            if (idle_zone_mask != prev_idle_zone_mask) wsupdate = 1;
            prev_idle_zone_mask = idle_zone_mask;
        }

        // ---- bypass: همیشه خاموش — بالاترین اولویت ----
        for (int i = 0; i < 8; i++)
            if (zone_bypass_mask & (1u << i))
                leds[i][0] = leds[i][1] = leds[i][2] = 0;

        // ---- چشمک زرد: آنتن خیلی ضعیف — اولویت بالا (نه آلارم) ----
        // هر 500ms toggle می‌شود: یک تیک زرد، یک تیک رنگ پایه
        {
            static uint8_t sig_blink = 0;
            if (signal_weak && !alarm)
            {
                sig_blink ^= 1;
                wsupdate = 1;
                if (sig_blink)
                    for (int i = 0; i < 8; i++)
                    { leds[i][0] = 255; leds[i][1] = 200; leds[i][2] = 0; }
            }
            else
            {
                if (sig_blink) wsupdate = 1;  // چشمک تازه متوقف شد — رنگ پایه بازگردانده شود
                sig_blink = 0;
            }
        }

        // ---- تأخیر خروج: چشمک نارنجی ← سیستم arm شد، در حال شمارش ۵ ثانیه ----
        {
            static uint8_t exit_blink = 0;
            if (exit_delay_active)
            {
                exit_blink ^= 1;
                for (int i = 0; i < 8; i++)
                {
                    leds[i][0] = exit_blink ? 255 : 0;
                    leds[i][1] = exit_blink ?  80 : 0;
                    leds[i][2] = 0;

                    wsupdate=1;
                }
            }
            else { exit_blink = 0; }
        }

        // ---- تأخیر ورود: چشمک قرمز سریع ← زون تریگر، فرصت disarm ----
        {
            static uint8_t entry_blink = 0;
            if (entry_delay_active)
            {
                entry_blink ^= 1;
                for (int i = 0; i < 8; i++)
                {
                    leds[i][0] = entry_blink ? 255 : 0;
                    leds[i][1] = 0;
                    leds[i][2] = 0;
                    wsupdate=1;
                }
            }
            else { entry_blink = 0; }
        }

        // ---- نمایش موقت شارژ باطری — بالاترین اولویت (روی همه حالت‌ها) ----
        {
            static uint8_t prev_batt_show = 0;
            if (batt_show_ticks > 0)
            {
                batt_show_ticks--;
                wsupdate = 1;
                prev_batt_show = 1;
                uint8_t pct = batt_show_pct;
                for (int i = 0; i < 8; i++) leds[i][0] = leds[i][1] = leds[i][2] = 0;
                // تعداد جفت‌های روشن: >25%→1, >50%→2, >75%→3, 100%→4
                uint8_t pairs = (pct >= 100) ? 4 :
                                (pct >   75) ? 3 :
                                (pct >   50) ? 2 :
                                (pct >   25) ? 1 : 0;
                // هر جفت: LED p و LED p+4 — زرد R=255 G=200 B=0
                for (uint8_t p = 0; p < pairs; p++)
                {
                    leds[p  ][0] = 255; leds[p  ][1] = 200; leds[p  ][2] = 0;
                    leds[p+4][0] = 255; leds[p+4][1] = 200; leds[p+4][2] = 0;
                }
            }
            else if (prev_batt_show)
            {
                wsupdate = 1;      // نمایش تمام شد — یک فریم رنگ پایه برگردانده شود
                prev_batt_show = 0;
            }
        }

        if(wsupdate)
        {
        	osDelay(100);

			for (int i = 0; i < 8; i++)
				WS2812_SetLED(i, leds[i][0], leds[i][1], leds[i][2]);
			WS2812_Send();
			wsupdate = 0;
        }

        osDelay(500);
    }
}



void Task_MQ2(void *argument)
{
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_SET);   // روشن کردن هیتر MQ2
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_SET);   // LED1 خاموش — هنوز گرم نشده

    osDelay(30000);  // 30 ثانیه warmup — هیتر MQ2 باید گرم شود

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_RESET); // LED1 روشن — سنسور آماده است

    uint8_t detect_count = 0;
    uint8_t clear_count  = 0;
    uint8_t mq2_enabled  = 1;  // وضعیت فعال بودن سنسور

    while (1)
    {
        // ---- بررسی باتری: زیر 50% → سنسور خاموش ----
        uint8_t batt = Battery_ReadPercent();

        if (batt < 50 && mq2_enabled)
        {
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_RESET);  // خاموش کردن هیتر
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_SET);    // LED1 خاموش
            mq2_enabled  = 0;
            detect_count = 0;
            clear_count  = 0;
            if (GasMode) { GasMode = 0; wsupdate = 1; }
            osDelay(500);
            continue;
        }

        if (batt >= 50 && !mq2_enabled)
        {
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_SET);    // روشن کردن مجدد هیتر
            mq2_enabled  = 1;
            detect_count = 0;
            clear_count  = 0;
            osDelay(30000);  // warmup مجدد
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_RESET);  // LED1 روشن — آماده
            continue;
        }

        if (!mq2_enabled) { osDelay(500); continue; }

        // ---- خواندن سنسور ----
        uint16_t gas = MQ2_Read();

        if (gas > MQ2_THRESHOLD)
        {
            clear_count = 0;
            if (detect_count < MQ2_CONFIRM_COUNT) detect_count++;

            if (detect_count >= MQ2_CONFIRM_COUNT && !GasMode)
            {
                GasMode  = 1;
                wsupdate = 1;
            }
        }
        else if (gas < MQ2_CLEAR_THRESHOLD)
        {
            detect_count = 0;
            if (clear_count < MQ2_CONFIRM_COUNT) clear_count++;

            if (clear_count >= MQ2_CONFIRM_COUNT && GasMode)
            {
                GasMode  = 0;
                wsupdate = 1;
            }
        }

        osDelay(500);
    }
}


void Task_KeyLearn(void *argument)
{
    uint16_t hold1     = 0;
    uint16_t timeout1  = 0;
    uint8_t  armed1    = 0;

    uint16_t hold2     = 0;
    uint16_t timeout2  = 0;
    uint8_t  armed2    = 0;

    uint16_t hold_both = 0;  // شمارنده نگه‌داری همزمان هر دو کلید

    while(1)
    {
        // ============================================================
        // اولویت اول: Key1 + Key2 همزمان — ریست کارخانه
        // ============================================================
        if (!Key1_read() && !Key2_read())
        {
            hold_both++;
            hold1 = 0; armed1 = 1;  // جلوگیری از trigger شدن لرن تکی
            hold2 = 0; armed2 = 1;

            if (hold_both == 30) BUZZER_blink3();  // ۳ ثانیه: هشدار

            if (hold_both >= 50)                   // ۵ ثانیه: ریست کارخانه
            {
                LearnMode  = 0;
                sLearnMode = 0;

                // فیدبک صوتی: ۵ بوق سریع
                for (uint8_t i = 0; i < 5; i++) BUZZER_blink1();

                // اطلاع‌رسانی به مستر پیش از پاکسازی — master_phone باید هنوز معتبر باشد
                if (Master_IsSet())
                {
                    SIM800_SendSMS_Persian(master_phone,
                        "هشدار: دستگاه درحال بازگشت به حالت کارخانه است....");


                    if (SMS_GetLang() == SMS_LANG_FA)
                        SIM800_SendSMS_Persian(master_phone,  "هشدار: دستگاه درحال بازگشت به حالت کارخانه است....");
                    else
                        SIM800_SendSMS_Text(master_phone,"Warning!: Device reset now !!");
                    Notify_SMS();
                
                }
                // پاکسازی کامل حافظه
                RemoteClearAll();
                SensorClearAll();
                PhoneClearAll();
                Master_Clear();
                zone_hr24_mask   = 0;
                zone_bypass_mask = 0;
                activemode_saved = 0;
                SlntMode = silent_saved = 0;
                Memory_Save();

                // ریستارت سخت‌افزاری
                NVIC_SystemReset();
            }
        }
        else
        {
            hold_both = 0;

            // ============================================================
            // Key1 — نگه‌داری 3 ثانیه → LearnMode = 1  (یادگیری ریموت)
            // ============================================================
            if (!Key1_read())
            {
                if (!armed1)
                {
                    hold1++;

                    if (hold1 == 10) BUZZER_blink1();  // بوق در ثانیه 1
                    if (hold1 == 20) BUZZER_blink1();  // بوق در ثانیه 2

                    if (hold1 >= 30)
                    {
                        armed1 = 1;
                        hold1  = 0;
                        if (!Activemode)
                        {
                            LearnMode = 1;
                            timeout1  = 0;
                            BUZZER_blink3();
                        }
                    }
                }
            }
            else
            {
                hold1  = 0;
                armed1 = 0;

                if (LearnMode == 1 || LearnMode == 2)
                {
                    timeout1++;
                    if (timeout1 >= 200)
                    {
                        LearnMode = 0;
                        timeout1  = 0;
                        BUZZER_blink3();
                    }
                }
                else
                {
                    timeout1 = 0;
                }
            }

            // ============================================================
            // Key2 — نگه‌داری 3 ثانیه → sLearnMode = 1  (سنسورهای بی‌سیم)
            // ============================================================
            if (!Key2_read())
            {
                if (!armed2)
                {
                    hold2++;

                    if (hold2 == 10) BUZZER_blink1();
                    if (hold2 == 20) BUZZER_blink1();

                    if (hold2 >= 30)
                    {
                        armed2 = 1;
                        hold2  = 0;
                        if (!Activemode)
                        {
                            sLearnMode = 1;
                            timeout2   = 0;
                            BUZZER_blink3();
                        }
                    }
                }
            }
            else
            {
                hold2  = 0;
                armed2 = 0;

                if (sLearnMode == 1)
                {
                    timeout2++;
                    if (timeout2 >= 200)
                    {
                        sLearnMode = 0;
                        timeout2   = 0;
                        BUZZER_blink3();
                    }
                }
                else
                {
                    timeout2 = 0;
                }
            }
        }

        osDelay(100);
    }
}

void Task_AskLearn(void *argument)
{
    // Memory_Load قبلاً در Task_ConfigInit صدا زده شده — اینجا تکرار نمی‌شود
    HAL_TIM_Base_Start_IT(&htim2);
    uint32_t code315, code433;
    while(1)
    {
        // خواندن atomic هر دو کانال
        code315 = ASK_DATA_GET;     if (code315) ASK_DATA_GET     = 0;
        code433 = ASK_DATA_GET_433; if (code433) ASK_DATA_GET_433 = 0;

        // اولین کدی که از هر کانالی رسیده (315 یا 433)
        uint32_t anyCode = code315 ? code315 : code433;

        static uint32_t learn_arm_code = 0;

        if (LearnMode == 1)
        {
            // مرحله ۱: اولین کد دریافتی = دکمه ARM
            
            LED2_blink();
            if (anyCode != 0)
            {
                learn_arm_code = anyCode;
                LearnMode = 2;
                BUZZER_blink1();
                osDelay(1000);
            }
            osDelay(100);
        }
        else if (LearnMode == 2)
        {
            // مرحله ۲: اولین کد دریافتی که با ARM فرق دارد = دکمه DISARM
            LED2_blink();
            if (anyCode != 0 && anyCode != learn_arm_code)
            {
                LearnMode = 0;
                LED2_off();
                uint8_t ra = RemoteAdd(learn_arm_code, anyCode);
                if (ra == 1) { 
                    if (Memory_Save()) 
                    {

                        BUZZER_blink3();
                    	if (SMS_GetLang() == SMS_LANG_FA)
                    	   SIM800_SendSMS_Persian(master_phone,  "ریموت با موفقیت به دستگاه اضافه شد");
                    	else
                    	   SIM800_SendSMS_Text(master_phone,"Warning!: New Remote Added!");
                    	Notify_SMS();

                        
                        
                    }
                 }
                else         { BUZZER_blink1(); }
                learn_arm_code = 0;
                
            }
            osDelay(100);
        }
        else if (sLearnMode)
        {
            LED2_blink();
            if (anyCode != 0)
            {
                sLearnMode = 0;
                LED2_off();
                if (SensorAdd(anyCode) == 1)
                {
                    if (Memory_Save()) {
                        
                        BUZZER_blink3();
                    	if (SMS_GetLang() == SMS_LANG_FA)
                    	   SIM800_SendSMS_Persian(master_phone,  "سنسور بی سیم با موفقیت به دستگاه اضافه شد");
                    	else
                    	   SIM800_SendSMS_Text(master_phone,"Warning!: New Wireless Sensor Added!");
                    	Notify_SMS();


                        
                    }
                }

               
            }
            osDelay(100);
        }
        else
        {
            // حالت عادی: LOGO خاموش
           
            static uint16_t remote_cooldown = 0;   // ضد bounce: جلوگیری از پکت‌های تکراری RF
            static uint8_t  sensor_clear_ticks = 0; // شمارش معکوس پاکسازی تریگر بی‌سیم در disarm

            if (remote_cooldown > 0) remote_cooldown--;

            uint32_t rcode = code315 ? code315 : code433;
            if (rcode != 0 && remote_cooldown == 0)
            {


                if (RemoteArmExists(rcode) && !Activemode)
                {
                        remote_cooldown = 40;
                        exit_delay_active = 1;
                        wsupdate = 1;
                        for (uint8_t s = 0; s < 5; s++)
                        {
                            if (!SlntMode) BUZZER_blink1();
                            osDelay(SlntMode ? 1000 : 800);
                        }
                        exit_delay_active = 0;
                        Activemode = activemode_saved = 1;
                        wsupdate = 1;
                        Memory_Save();
                        Alarm_Beep2();
                        // SMS را به Task_Notify واگذار کن — Task_AskLearn بلاک نمی‌شود
                        notify_sms_event = SMS_EVT_ARM;
                        osThreadFlagsSet(taskNotifyHandle, NOTIFY_FLAG_SMS);
                }
                else if (RemoteDisarmExists(rcode) && Activemode)
                {
                        remote_cooldown = 40;
                        Activemode = activemode_saved = 0;
                        wsupdate = 1;
                        Memory_Save();
                        Alarm_Beep1();
                        // SMS را به Task_Notify واگذار کن — Task_AskLearn بلاک نمی‌شود
                        notify_sms_event = SMS_EVT_DISARM;
                        osThreadFlagsSet(taskNotifyHandle, NOTIFY_FLAG_SMS);
                }
            }

            {
                uint32_t scode = 0;
                if      (code315 != 0 && SensorExists(code315)) scode = code315;
                else if (code433 != 0 && SensorExists(code433)) scode = code433;

                if (scode != 0)
                {
                    // پیدا کردن ایندکس سنسور و ثبت تریگر
                    uint8_t triggered_si = 0xFF;
                    for (uint8_t si = 0; si < sensor_count && si < 8; si++)
                    {
                        if (sensor_list[si] == scode)
                        {
                            taskENTER_CRITICAL();
                            sensor_trigger_mask |= (1u << si);
                            taskEXIT_CRITICAL();
                            triggered_si = si;
                            wsupdate = 1;
                            break;
                        }
                    }
                    if (Activemode)
                    {
                        taskENTER_CRITICAL();
                        if (triggered_si < 8)
                            wireless_trigger_mask |= (1u << triggered_si);
                        wireless_alarm = 1;
                        taskEXIT_CRITICAL();
                        LED1_on();
                        if (!SlntMode) BUZZER_blink3();
                    }
                    else { sensor_clear_ticks = 40; }  // disarm: ۲ ثانیه شمارش معکوس
                }
            }

            // پاکسازی خودکار نمایش تریگر بی‌سیم در حالت غیرفعال
            // اگه ۲ ثانیه سیگنال جدیدی نرسید (تریگر تموم شد) → mask پاک می‌شود
            if (sensor_clear_ticks > 0)
            {
                if (Activemode)
                    sensor_clear_ticks = 0;   // arm شد — شمارش لغو
                else if (--sensor_clear_ticks == 0)
                {
                    taskENTER_CRITICAL();
                    sensor_trigger_mask = 0;
                    taskEXIT_CRITICAL();
                    wsupdate = 1;
                }
            }

            osDelay(50);
        }
    }
}


// دمای آخرین اندازه‌گیری — واحد: 0.1°C (مثال: 235 = 23.5°C)
volatile int16_t g_temp_tenths = DS18B20_ERROR;

void Task_Temp(void *argument)
{
    osDelay(2000); // صبر برای پایداری سیستم بعد از راه‌اندازی

    uint8_t temp_alarm_sent = 0;  // یک‌بار تا ریستارت بعدی

    while (1)
    {
        int16_t t = DS18B20_ReadTemp();
        g_temp_tenths = t;

        if (t != DS18B20_ERROR && t >= 700 && !temp_alarm_sent)
        {
            temp_alarm_sent = 1;
            if (!SlntMode) BUZZER_blink3();
            SMS_SendAll(SMS_EVT_ALARM_TEMP);
        }

        osDelay((t == DS18B20_ERROR) ? 5000 : 10000);
    }
}

// کد ثابت شروع جفت‌سازی — کاربر این را ارسال می‌کند تا pairing شروع شود
#define PAIR_MAGIC_CODE  "1234567890"

// تولید کد رندم عددی N رقمی
// منبع آنتروپی: HAL_GetTick XOR UID دستگاه (96 بیت، منحصربه‌فرد هر STM32)
static void Generate_Random_Code(char *out, uint8_t digits)
{
    uint32_t uid0 = *(volatile uint32_t*)0x1FFFF7E8UL;
    uint32_t uid1 = *(volatile uint32_t*)0x1FFFF7ECUL;
    uint32_t s    = HAL_GetTick() ^ uid0 ^ (uid1 << 3) ^ 0xA5C3B2D1UL;
    for (uint8_t i = 0; i < digits; i++)
    {
        s = s * 1664525UL + 1013904223UL;   // LCG Knuth
        out[i] = '0' + (uint8_t)((s >> 16) % 10);
    }
    out[digits] = '\0';
}

// ---- بافر ثابت کپی دریافت SMS: در BSS قرار می‌گیرد، نه روی stack تسک ----
static char recv_sms_buf[SIM_RX_SIZE];

// ارسال پاسخ کوتاه بر اساس زبان فعال
static void SMS_Reply(const char *num, const char *fa, const char *en)
{
    if (SMS_GetLang() == SMS_LANG_FA)
        SIM800_SendSMS_Persian(num, fa);
    else
        SIM800_SendSMS_Text(num, en);
    Notify_SMS();  // ارسال پاسخ: LED3 دو چشمک + یک بوق
}

// پارس رشته ۸-بیتی باینری به bitmask زون‌های 24h
// فرمت param: "00011100" → زون‌های 3,4,5 (بیت MSB = زون 8، LSB = زون 1)
// بازگشت: 1=موفق  0=رشته نامعتبر (≠ 8 کاراکتر یا کاراکتر غیر از 0/1)
static uint8_t Parse_HR24Mask(const char *s, uint8_t *mask_out)
{
    for (uint8_t i = 0; i < 8; i++)
        if (s[i] != '0' && s[i] != '1') return 0;
    if (s[8] != '\0') return 0;

    uint8_t mask = 0;
    for (uint8_t i = 0; i < 8; i++)
        if (s[i] == '1')
            mask |= (uint8_t)(1u << (7u - i));
    *mask_out = mask;
    return 1;
}

// محاسبه روز هفته (1=یکشنبه ... 7=شنبه) برای فیلد day در DS1307 — الگوریتم Sakamoto
static uint8_t Calc_DayOfWeek(uint16_t year, uint8_t month, uint8_t day)
{
    static const uint8_t tbl[] = {0,3,2,5,0,3,5,1,4,6,2,4};
    uint16_t y = year;
    if (month < 3) y--;
    uint16_t w = (uint16_t)(y + y/4 - y/100 + y/400 + tbl[month-1] + day) % 7;
    return (uint8_t)(w + 1);
}

// پارس رشته ۱۰ رقمی YYMMDDHHMM به DS1307_Time برای دستور settime
// مثال: 2506211430 → 2025/06/21 14:30
static uint8_t Parse_DateTime(const char *s, DS1307_Time *t)
{
    if (strlen(s) != 10) return 0;
    for (uint8_t i = 0; i < 10; i++)
        if (s[i] < '0' || s[i] > '9') return 0;

    uint8_t yy = (uint8_t)((s[0]-'0')*10 + (s[1]-'0'));
    uint8_t mo = (uint8_t)((s[2]-'0')*10 + (s[3]-'0'));
    uint8_t dd = (uint8_t)((s[4]-'0')*10 + (s[5]-'0'));
    uint8_t hh = (uint8_t)((s[6]-'0')*10 + (s[7]-'0'));
    uint8_t mi = (uint8_t)((s[8]-'0')*10 + (s[9]-'0'));

    if (mo < 1 || mo > 12) return 0;
    if (dd < 1 || dd > 31) return 0;
    if (hh > 23)           return 0;
    if (mi > 59)           return 0;

    t->year  = yy;
    t->month = mo;
    t->date  = dd;
    t->hour  = hh;
    t->min   = mi;
    t->sec   = 0;
    t->day   = Calc_DayOfWeek((uint16_t)(2000 + yy), mo, dd);
    return 1;
}

// پارس فرمت دستور token-based مستر: <master_token>-<param>-<cmd>
// مثال: 1234567890-09181234567-addnum
// بازگشت: 1=موفق  0=توکن اشتباه یا فرمت نادرست
static uint8_t Parse_TokenCmd(const char *msg,
                               char *param, uint8_t param_size,
                               char **cmd_out)
{
    if (!master_set) return 0;

    // بررسی پیشوند توکن
    if (strncmp(msg, master_token, MASTER_TOKEN_LEN) != 0) return 0;
    if (msg[MASTER_TOKEN_LEN] != '-') return 0;

    const char *p = msg + MASTER_TOKEN_LEN + 1;  // بعد از token-

    // استخراج param تا خط تیره بعدی
    uint8_t i = 0;
    while (*p && *p != '-' && i < (uint8_t)(param_size - 1))
        param[i++] = *p++;
    param[i] = '\0';

    if (*p != '-') return 0;
    *cmd_out = (char*)(p + 1);
    return ((*cmd_out)[0] != '\0') ? 1 : 0;
}

// دریافت پیامک از SIM800 و پردازش دستورات مستر
//
// فرمت دستور: <master_token>-<param>-<cmd>
// دستورات:
//   arm        — سیستم فعال        (param: نادیده)
//   disarm     — سیستم غیرفعال     (param: نادیده)
//   status     — وضعیت+باتری+دما+سکوت (param: نادیده)
//   addnum     — افزودن شماره       (param: شماره تلفن)
//   delnum     — حذف شماره         (param: شماره تلفن)
//   langfa     — زبان فارسی        (param: نادیده)
//   langen     — زبان انگلیسی      (param: نادیده)
//   hr24       — تنظیم زون‌های 24h   (param: رشته ۸ بیتی، مثال: 00011100 = زون ۳,۴,۵)
//   bypass     — غیرفعالسازی زون‌ها  (param: رشته ۸ بیتی، مثال: 00000011 = زون ۱,۲ bypass)
//   silent     — فعال کردن حالت سکوت (بدون بوق/آژیر، فقط SMS + تماس)
//   unsilent   — غیرفعال کردن حالت سکوت
//   testnotify — آزمایش ارسال SMS آلارم از طریق Task_Notify (بدون تماس)
//   settime    — تنظیم ساعت/تاریخ RTC (param: YYMMDDHHMM)
//   gettime    — خواندن ساعت/تاریخ فعلی RTC (param: نادیده)
//   chargbattr — درصد شارژ باتری + نمایش ۵ ثانیه‌ای روی RGB (param: نادیده)
//   reset      — ریست کارخانه: پاک‌کردن همه تنظیمات (param: نادیده)
//   restart    — ریست نرم دستگاه بدون پاک‌کردن تنظیمات (param: نادیده)
void Task_ReceiveSMS(void *argument)
{
    // وضعیت ماشین جفت‌سازی — static: بین تکرارهای حلقه حفظ می‌شود
    static uint8_t pair_state                        = 0;  // 0=بیکار  1=منتظر تأیید
    static char    pair_number[16]                   = {0};
    static char    pair_challenge[MASTER_TOKEN_LEN + 1] = {0};

    char sender[16];
    char cmd_buf[80];
    

    while (1)
    {
        osDelay(500);

        // LOGO:
        //  - بدون سیم‌کارت (SimMode=0)  → روشن (نشان‌دهنده عدم اتصال)
        //  - منتظر تأیید مستر (pair_state=1) → روشن (نشان‌دهنده حالت جفت‌سازی)
        //  - حالت عادی با سیم‌کارت        → خاموش
       
        /*
        if (!SimMode || pair_state == 1)
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
        else
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
        */
       
        // بررسی سریع بدون mutex — فقط SimMode
        if (!SimMode) continue;

        // بررسی +CMT: و کپی بافر داخل mutex + critical section — جلوگیری از race با ISR
        if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
        taskENTER_CRITICAL();
        uint8_t has_cmt = (strstr(sim_rx, "+CMT:") != NULL);
        if (has_cmt) memcpy(recv_sms_buf, sim_rx, SIM_RX_SIZE);
        taskEXIT_CRITICAL();
        if (!has_cmt)
        {
            if (uart2_mutex) osMutexRelease(uart2_mutex);
            continue;
        }
        SIM800_StartRX();
        if (uart2_mutex) osMutexRelease(uart2_mutex);

        const char *cmt = strstr(recv_sms_buf, "+CMT:");
        if (!cmt) continue;

        if (!SIM800_ParseCMT(cmt, sender, sizeof(sender), cmd_buf, sizeof(cmd_buf)))
            continue;

        Notify_SMS();  // دریافت پیامک: LED3 دو چشمک + یک بوق

        // trim ابتدا و انتها — یک‌بار، قبل از همه مقایسه‌ها
        char *cmd = cmd_buf;
        while (*cmd == ' ' || *cmd == '\t') cmd++;
        uint8_t clen = (uint8_t)strlen(cmd);
        while (clen > 0 && (cmd[clen-1] == ' '  || cmd[clen-1] == '\t' ||
                             cmd[clen-1] == '\r' || cmd[clen-1] == '\n'))
            cmd[--clen] = '\0';

        if (clen == 0) continue;

        // ----------------------------------------------------------------
        // فاز جفت‌سازی (Pairing) — قبل از بررسی امنیتی اجرا می‌شود
        // ----------------------------------------------------------------

        // مرحله ۱: کاربر کد جادویی ارسال کرده → تولید و ارسال چالش R1
        //   مجاز: اگه هنوز مستر تنظیم نشده (راه‌اندازی اولیه)
        //         یا خود مستر فعلی می‌خواهد مجدداً جفت‌سازی کند
        if (strcmp(cmd, PAIR_MAGIC_CODE) == 0)
        {
            if (!Master_IsSet() || Master_PhoneIs(sender))
            {
                Generate_Random_Code(pair_challenge, MASTER_TOKEN_LEN);
                strncpy(pair_number, sender, sizeof(pair_number) - 1);
                pair_number[sizeof(pair_number) - 1] = '\0';
                pair_state = 1;
                SIM800_SendSMS_Text(sender, pair_challenge);
            }
            continue;
        }

        // مرحله ۲: منتظر تأیید R1 هستیم — همان شماره پاسخ داد
        if (pair_state == 1 && Phone_NumbersMatch(sender, pair_number))
        {
            if (strcmp(cmd, pair_challenge) == 0)
            {
                // پاسخ صحیح: توکن جدید R2 تولید، مستر ذخیره، به کاربر ارسال
                char new_token[MASTER_TOKEN_LEN + 1];
                Generate_Random_Code(new_token, MASTER_TOKEN_LEN);
                Master_Set(sender, new_token);
                PhoneAdd(sender);   // مستر هم به لیست هشدار اضافه می‌شود
                Memory_Save();
                LOGO_on();          // نشانگر: مستر تعریف شد
                SIM800_SendSMS_Text(sender, new_token);
            }
            // چه درست چه غلط: از حالت pairing خارج می‌شویم
            pair_state = 0;
            memset(pair_challenge, 0, sizeof(pair_challenge));
            memset(pair_number,    0, sizeof(pair_number));
            continue;
        }

        // ----------------------------------------------------------------
        // فرمان مستر — فقط موبایل مستر مجاز است
        // فرمت: <master_token>-<param>-<cmd>
        // ----------------------------------------------------------------
        if (!Master_PhoneIs(sender))
            continue;

        char  param[20];
        char *tcmd = NULL;

        if (!Parse_TokenCmd(cmd, param, sizeof(param), &tcmd))
            continue;

        // ==== arm ====
        if (strcmp(tcmd, "on") == 0)
        {
            // ---- تأخیر خروج: ۵ ثانیه ← یک بوق در هر ثانیه (در صورت غیر-سکوت) ----
            exit_delay_active = 1;
            for (uint8_t s = 0; s < 5; s++)
            {
                if (!SlntMode) BUZZER_blink1();
                osDelay(SlntMode ? 1000 : 800);
            }
            exit_delay_active = 0;
            Activemode = activemode_saved = 1;
            wsupdate   = 1;
            Memory_Save();
            Alarm_Beep2();
            notify_sms_event = SMS_EVT_ARM;
            if (taskNotifyHandle) osThreadFlagsSet(taskNotifyHandle, NOTIFY_FLAG_SMS);
        }
        // ==== disarm ====
        else if (strcmp(tcmd, "off") == 0)
        {
            Activemode = activemode_saved = 0;
            wsupdate   = 1;
            Memory_Save();
            Alarm_Beep1();
            notify_sms_event = SMS_EVT_DISARM;
            if (taskNotifyHandle) osThreadFlagsSet(taskNotifyHandle, NOTIFY_FLAG_SMS);
        }
        // ==== status ====
        else if (strcmp(tcmd, "info") == 0)
        {
            static char status_reply[140];
            uint8_t batt = Battery_ReadPercent();
            int16_t temp = g_temp_tenths;

            // DS18B20_ERROR (0x8000=-32768) باعث overflow در (-temp) با int16_t می‌شد
            // و خروجی فرمت را خراب/طولانی می‌کرد (مثلاً "-3276.-8") — حالا N/A نشان می‌دهیم
            char temp_str[12];
            if (temp == DS18B20_ERROR)
                snprintf(temp_str, sizeof(temp_str), "N/A");
            else
            {
                int16_t tpos = (temp < 0) ? (int16_t)(-temp) : temp;
                snprintf(temp_str, sizeof(temp_str), "%s%d.%d",
                    (temp < 0) ? "-" : "", (int)(tpos / 10), (int)(tpos % 10));
            }

            if (SMS_GetLang() == SMS_LANG_FA)
            {
                snprintf(status_reply, sizeof(status_reply),
                    "وضعیت: %s\nگاز: %s\nباتری: %u%%\nدما: %s\nسکوت: %s\nتلفن‌ها: %u",
                    Activemode ? "فعال"   : "غیرفعال",
                    GasMode    ? "خطر!"   : "سالم",
                    (unsigned)batt,
                    temp_str,
                    SlntMode   ? "فعال"   : "غیرفعال",
                    (unsigned)phone_count);
                SIM800_SendSMS_Persian(sender, status_reply);
            }
            else
            {
                snprintf(status_reply, sizeof(status_reply),
                    "Status:\nArm:%s Gas:%s\nBatt:%u%% Temp:%sC\nSilent:%s\nPhones:%u",
                    Activemode ? "ON"    : "OFF",
                    GasMode    ? "ALERT" : "OK",
                    (unsigned)batt,
                    temp_str,
                    SlntMode   ? "ON"   : "OFF",
                    (unsigned)phone_count);
                SIM800_SendSMS_Text(sender, status_reply);
            }
        }
        // ==== addnum ====
        else if (strcmp(tcmd, "addnum") == 0)
        {
            uint8_t ok = PhoneAdd(param);
            if (ok == 1) Memory_Save();
            SMS_Reply(sender,
                ok == 1 ? "شماره اضافه شد."      : (ok == 2 ? "خطا: شماره تکراری است." : "خطا: ظرفیت پر است."),
                ok == 1 ? "Phone added."          : (ok == 2 ? "Error: duplicate."       : "Error: list full."));
        }
        // ==== delnum ====
        else if (strcmp(tcmd, "delnum") == 0)
        {
            uint8_t ok = PhoneDelete(param);
            if (ok) Memory_Save();
            SMS_Reply(sender,
                ok ? "شماره حذف شد."   : "خطا: شماره یافت نشد.",
                ok ? "Phone removed."  : "Error: not found.");
        }
        // ==== langfa ====
        else if (strcmp(tcmd, "langfa") == 0)
        {
            SMS_SetLang(SMS_LANG_FA);
            SIM800_SendSMS_Persian(sender, "زبان: فارسی.");
        }
        // ==== langen ====
        else if (strcmp(tcmd, "langen") == 0)
        {
            SMS_SetLang(SMS_LANG_EN);
            SIM800_SendSMS_Text(sender, "Language: English.");
        }
        // ==== bypass — غیرفعالسازی کامل زون‌ها (ARM/DISARM/24h همه نادیده) ====
        // param: رشته ۸ بیتی — مثال: 00011100 → زون‌های ۳,۴,۵ bypass
        else if (strcmp(tcmd, "bypass") == 0)
        {
            uint8_t new_mask = 0;
            if (Parse_HR24Mask(param, &new_mask))
            {
                zone_bypass_mask = new_mask;
                Memory_Save();
                SMS_Reply(sender,
                    "زون‌های غیرفعال به‌روز شد.",
                    "Zone bypass updated.");
            }
        }
        // ==== hr24 — تنظیم یکجای تمام زون‌های 24ساعته با mask باینری ====
        // param: رشته ۸ کاراکتری از '0' و '1'
        // MSB (کاراکتر اول) = زون ۸ | LSB (کاراکتر آخر) = زون ۱
        // مثال: 00011100 → زون‌های ۳,۴,۵ فعال
        else if (strcmp(tcmd, "hr24") == 0)
        {
            uint8_t new_mask = 0;
            if (Parse_HR24Mask(param, &new_mask))
            {
                zone_hr24_mask = new_mask;
                Memory_Save();
                SMS_Reply(sender,
                    "زون‌های ۲۴ساعته به‌روز شد.",
                    "24h zones updated.");
            }
        }
        // ==== settime — تنظیم ساعت/تاریخ RTC از طریق پیامک ====
        // param: YYMMDDHHMM (۱۰ رقم) — مثال: 2506211430 → 2025/06/21 14:30
        else if (strcmp(tcmd, "settime") == 0)
        {
            DS1307_Time t;
            if (Parse_DateTime(param, &t) && DS1307_SetTime(&t))
            {
                char reply_fa[48], reply_en[48];
                snprintf(reply_fa, sizeof(reply_fa), "ساعت تنظیم شد: %02u/%02u/%02u %02u:%02u",
                    (unsigned)t.date, (unsigned)t.month, (unsigned)t.year, (unsigned)t.hour, (unsigned)t.min);
                snprintf(reply_en, sizeof(reply_en), "Time set: %02u/%02u/%02u %02u:%02u",
                    (unsigned)t.date, (unsigned)t.month, (unsigned)t.year, (unsigned)t.hour, (unsigned)t.min);
                SMS_Reply(sender, reply_fa, reply_en);
            }
            else
            {
                SMS_Reply(sender,
                    "خطا: فرمت باید YYMMDDHHMM باشد (۱۰ رقم).",
                    "Error: format must be YYMMDDHHMM (10 digits).");
            }
        }
        // ==== gettime — خواندن ساعت/تاریخ فعلی RTC ====
        else if (strcmp(tcmd, "gettime") == 0)
        {
            DS1307_Time t;
            if (DS1307_GetTime(&t))
            {
                char reply_fa[48], reply_en[48];
                snprintf(reply_fa, sizeof(reply_fa), "ساعت دستگاه: %02u/%02u/%02u %02u:%02u:%02u",
                    (unsigned)t.date, (unsigned)t.month, (unsigned)t.year,
                    (unsigned)t.hour, (unsigned)t.min, (unsigned)t.sec);
                snprintf(reply_en, sizeof(reply_en), "Device time: %02u/%02u/%02u %02u:%02u:%02u",
                    (unsigned)t.date, (unsigned)t.month, (unsigned)t.year,
                    (unsigned)t.hour, (unsigned)t.min, (unsigned)t.sec);
                SMS_Reply(sender, reply_fa, reply_en);
            }
            else
            {
                SMS_Reply(sender,
                    "خطا: خواندن RTC ناموفق بود.",
                    "Error: failed to read RTC.");
            }
        }
        // ==== panic — آلارم اضطراری ۲۰ ثانیه‌ای بدون نیاز به arm ====
        else if (strcmp(tcmd, "panic") == 0)
        {
            panic_active = 1;
        }
        // ==== delsensor — حذف همه سنسورهای بی‌سیم ذخیره‌شده ====
        else if (strcmp(tcmd, "delsensor") == 0)
        {
            SensorClearAll();
            Memory_Save();
            SMS_Reply(sender,
                "همه سنسورها حذف شدند.",
                "All sensors deleted.");
        }
        // ==== delremote — حذف همه ریموت‌های ذخیره‌شده ====
        else if (strcmp(tcmd, "delremote") == 0)
        {
            RemoteClearAll();
            Memory_Save();
            SMS_Reply(sender,
                "همه ریموت‌ها حذف شدند.",
                "All remotes deleted.");
        }
        // ==== addsensor — ورود به حالت یادگیری سنسور بی‌سیم از راه دور ====
        // timeout 20 ثانیه توسط Task_KeyLearn مدیریت می‌شود (timeout2 >= 200)
        else if (strcmp(tcmd, "addsensor") == 0)
        {
            if (!Activemode)
            {
                sLearnMode = 1;
                if (!SlntMode) BUZZER_blink3();
            }
        }
        // ==== addremote — ورود به حالت یادگیری ریموت از راه دور ====
        else if (strcmp(tcmd, "addremote") == 0)
        {
            if (!Activemode)
            {
                LearnMode = 1;
                if (!SlntMode) BUZZER_blink3();
            }
        }
        // ==== allnum — ارسال لیست همه شماره‌های ذخیره‌شده ====
        else if (strcmp(tcmd, "allnum") == 0)
        {
            if (phone_count == 0)
            {
                SIM800_SendSMS_Text(sender, "No numbers stored.");
            }
            else
            {
                char buf[180];
                uint8_t pos = 0;
                for (uint8_t i = 0; i < phone_count && pos < sizeof(buf) - 20; i++)
                    pos += (uint8_t)snprintf(buf + pos, sizeof(buf) - pos,
                                             "%u:%s\n", (unsigned)(i + 1), phone_list[i]);
                if (pos > 0 && buf[pos - 1] == '\n') buf[--pos] = '\0';
                SIM800_SendSMS_Text(sender, buf);
                Notify_SMS();
            }
        }
        // ==== silent — فعال کردن حالت سکوت (بدون بوق/آژیر، فقط SMS + تماس) ====
        else if (strcmp(tcmd, "silent") == 0)
        {
            SlntMode = silent_saved = 1;
            Memory_Save();
            SMS_Reply(sender,
                "حالت سکوت فعال شد.",
                "Silent mode enabled.");
        }
        // ==== unsilent — غیرفعال کردن حالت سکوت ====
        else if (strcmp(tcmd, "unsilent") == 0)
        {
            SlntMode = silent_saved = 0;
            Memory_Save();
            SMS_Reply(sender,
                "حالت سکوت غیرفعال شد.",
                "Silent mode disabled.");
        }
        // ==== chargbattr — ارسال درصد شارژ باطری + نمایش ۵ ثانیه‌ای روی RGB ====
        else if (strcmp(tcmd, "chrbttr") == 0)
        {
            uint8_t pct = Battery_ReadPercent();
            char reply_fa[32], reply_en[32];
            snprintf(reply_fa, sizeof(reply_fa), "شارژ باتری: %u%%", (unsigned)pct);
            snprintf(reply_en, sizeof(reply_en), "Battery: %u%%", (unsigned)pct);
            SMS_Reply(sender, reply_fa, reply_en);
            batt_show_pct   = pct;
            batt_show_ticks = 10;  // 10 × 500ms = 5 ثانیه
        }
        // ==== testnotify — آزمایش مسیر ارسال SMS آلارم (بدون تماس) ====
        // ارسال پیام "هشدار: زون فعال شد!" به همه شماره‌ها از طریق Task_Notify
        // اگر پیام دریافت شد: مسیر اعلان سالم است
        // اگر دریافت نشد: مشکل در Task_Notify یا SIM800
        else if (strcmp(tcmd, "testnotify") == 0)
        {
            notify_sms_event = SMS_EVT_ALARM_ZONE;
            if (taskNotifyHandle)
                osThreadFlagsSet(taskNotifyHandle, NOTIFY_FLAG_SMS);
            else
                SMS_SendAll(SMS_EVT_ALARM_ZONE);
            SMS_Reply(sender,
                "تست ارسال پیام آلارم.",
                "Alarm SMS test sent.");
        }
        // ==== reset — ریست کارخانه از طریق SMS ====
        else if (strcmp(tcmd, "reset") == 0)
        {
            SIM800_SendSMS_Persian(sender,
                "دستگاه در حال برگشتن به تنظیمات کارخانه است ...");

            osDelay(4000);  // صبر برای ارسال کامل SMS قبل از ریست
            RemoteClearAll();
            SensorClearAll();
            PhoneClearAll();
            Master_Clear();
            zone_hr24_mask   = 0;
            zone_bypass_mask = 0;
            activemode_saved = 0;
            SlntMode = silent_saved = 0;
            Memory_Save();
            NVIC_SystemReset();
        }
        // ==== restart — ریست نرم دستگاه بدون پاک‌کردن تنظیمات ====
        else if (strcmp(tcmd, "restart") == 0)
        {
            SIM800_SendSMS_Persian(sender, "دستگاه در حال ریست شدن است ...");
            osDelay(4000);  // صبر برای ارسال کامل SMS قبل از ریست
            NVIC_SystemReset();
        }
    }
}

// بررسی زون‌های فعال با در نظر گرفتن حالت 24h:
//   زون عادی   → فقط اگه Activemode=1 تریگر می‌شود
//   زون 24h    → همیشه تریگر می‌شود، صرف‌نظر از Activemode
static uint8_t Any_Zone_Active(void)
{
    Zones_Read();
    for (uint8_t i = 0; i < ZONE_COUNT; i++)
    {
        if (!zone_state[i]) continue;
        if (zone_bypass_mask & (1u << i)) continue;   // bypass: کاملاً نادیده
        if (Activemode || (zone_hr24_mask & (1u << i)))
            return 1;
    }
    return 0;
}

// Task_CSQ — بررسی دوره‌ای قدرت آنتن هر ۳۰ ثانیه
// اگر RSSI ≤ 9 باشد، signal_weak=1 می‌شود → Task_WS2812 چشمک زرد می‌زند
void Task_CSQ(void *argument)
{
    osDelay(15000);  // صبر برای اتمام init ماژول GSM

    while (1)
    {
        if (SimMode)
        {
            if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
            uint8_t rssi = SIM800_GetRSSI();
            if (uart2_mutex) osMutexRelease(uart2_mutex);

            // rssi 1-9: آنتن خیلی ضعیف | rssi 0: بدون سیگنال | rssi 99: نامشخص
            signal_weak = (rssi != 99 && rssi != 255 && rssi <= 9) ? 1 : 0;
        }
        else
        {
            signal_weak = 0;
        }

        osDelay(30000);  // بررسی هر ۳۰ ثانیه
    }
}

// Task_Notify — وظیفه پس‌زمینه برای ارسال SMS و تماس صوتی هنگام آلارم
// اجرا می‌شود پس از دریافت سیگنال از Task_Alarm (غیربلوکینگ)
// با اجرای موازی، Task_Alarm بلافاصله وارد حلقه نگهداری می‌شود و به disarm پاسخ می‌دهد
void Task_Notify(void *argument)
{
    while (1)
    {
        uint32_t flags = osThreadFlagsWait(NOTIFY_FLAG_ALARM | NOTIFY_FLAG_SMS,
                                           osFlagsWaitAny, osWaitForever);

        // NOTIFY_FLAG_SMS: فقط پیامک (arm/disarm از ریموت) — بدون تماس صوتی
        if (flags & NOTIFY_FLAG_SMS)
        {
            SMS_Event evt = notify_sms_event;
            if (evt < SMS_EVT_COUNT)
                SMS_SendAll(evt);
        }

        // NOTIFY_FLAG_ALARM: پیامک + تماس صوتی (آلارم)
        if (flags & NOTIFY_FLAG_ALARM)
        {
            SMS_Event evt = notify_event;
            if (evt < SMS_EVT_COUNT)
            {
                SMS_SendAll(evt);
                if (!notify_abort)
                    SMS_CallAll(20000);
            }
        }
    }
}

void Task_Alarm(void *argument)
{
    Alarm_Off();

    while (1)
    {
        // ---- بررسی تریگر ----
        // Any_Zone_Active منطق Activemode و hr24 را داخلی مدیریت می‌کند
        uint8_t gas_now      = GasMode;
        uint8_t zone_now     = Any_Zone_Active();
        uint8_t panic        = panic_active;
        uint8_t wireless     = wireless_alarm;

        
        // ثبت کدام زون‌های سیمی فعال هستند (zone_state توسط Any_Zone_Active به‌روز شد)
        uint8_t local_zone_bits = 0;
        for (uint8_t _zi = 0; _zi < ZONE_COUNT; _zi++)
            if (zone_state[_zi] && !(zone_bypass_mask & (1u << _zi)))
                local_zone_bits |= (1u << _zi);

        // ثبت کدام سنسورهای بی‌سیم تریگر کردند
        uint8_t local_wireless_bits = wireless ? wireless_trigger_mask : 0;

        if (!gas_now && !zone_now && !panic && !wireless)
        {
            osDelay(200);
            continue;
        }

        // ---- تأخیر ورود: فقط زون سیمی (بدون گاز، بدون panic، بدون سنسور بی‌سیم) ----
        // گاز، panic و سنسور بی‌سیم: فوری و بدون تأخیر
        if (zone_now && !gas_now && !panic && !wireless)
        {
            entry_delay_active = 1;
            wsupdate = 1;
            uint8_t aborted = 0;
            for (uint8_t s = 0; s < 10; s++)  // 10 × 500ms = 5 ثانیه
            {
                if (!Activemode) { aborted = 1; break; }  // disarm شد — لغو
                if (!SlntMode) BUZZER_blink1();
                osDelay(SlntMode ? 500 : 300);
            }
            entry_delay_active = 0;
            wsupdate = 1;
            if (aborted || !Activemode)
            {
                wireless_alarm = 0;  // اگر در این فاصله سنسور هم تریگر شده بود پاک شود
                osDelay(200);
                continue;  // disarm در طول شمارش — بدون آلارم
            }
            // بعد از تأخیر: gas و wireless به‌روز می‌شوند ولی zone_now حفظ می‌شود
            // اگر تأخیر ورود شروع شد (یعنی zone_now=1 بوده)، آلارم باید بزند
            // حتی اگه کاربر درب را بست — تأخیر فرصت غیرفعال‌کردن بود، نه لغو خودکار
            gas_now  = GasMode;
            wireless = wireless_alarm;
            // zone_now: از قبل از تأخیر حفظ می‌شود (همیشه 1 در اینجا)
            if (!gas_now && !zone_now && !wireless)
            {
                osDelay(200);
                continue;
            }
        }
        // ---- آلارم شروع شد ----
        Alarm_On();
        wsupdate = 1;

        // تعیین timeout بر اساس منبع تغذیه:
        //   برق شهری (ولتاژ > BAT_MAINS_MV=13V): timeout کامل 3 دقیقه
        //   باطری تنها (ولتاژ ≤ 13V):            timeout کوتاه 75 ثانیه
        uint32_t alarm_timeout = (Battery_GetVoltage_mV() < BAT_MAINS_MV)
                                 ? 75000U
                                 : ALARM_TIMEOUT_MS;

        // سیگنال به Task_Notify برای ارسال SMS و تماس (غیربلوکینگ)
        {
            uint8_t any_zone = zone_now || wireless;
            SMS_Event evt = panic                    ? SMS_EVT_PANIC          :
                            (gas_now && any_zone)    ? SMS_EVT_ALARM_BOTH     :
                             gas_now                 ? SMS_EVT_ALARM_GAS      :
                             zone_now                ? SMS_EVT_ALARM_ZONE     :
                                                       SMS_EVT_ALARM_WIRELESS;
            taskENTER_CRITICAL();
            notify_abort          = 0;
            notify_zone_bits      = local_zone_bits;
            notify_wireless_bits  = local_wireless_bits;
            notify_event          = evt;
            taskEXIT_CRITICAL();
            if (taskNotifyHandle)
                osThreadFlagsSet(taskNotifyHandle, NOTIFY_FLAG_ALARM);
            else
                SMS_SendAll(evt);  // fallback اگر Task_Notify ساخته نشد
        }

        // ---- حلقه نگهداری ----
        //
        // قوانین توقف آلارم:
        //   • زون سیمی: فقط با غیرفعال شدن سیستم (Activemode=0) یا timeout
        //   • سنسور بی‌سیم: فقط با غیرفعال شدن سیستم یا timeout
        //   • گاز: وقتی GasMode=0 شود (گاز پاک شد) یا timeout
        //   • panic: دقیقاً ۲۰ ثانیه، بدون نیاز به disarm

        uint32_t elapsed = 0;
        while (elapsed < alarm_timeout)
        {
            uint8_t keep_zone     = zone_now && Activemode;
            uint8_t keep_wireless = wireless && Activemode;
            uint8_t keep_gas      = gas_now  && GasMode;
            uint8_t keep_panic    = panic && (elapsed < 20000U);

            if (!keep_zone && !keep_wireless && !keep_gas && !keep_panic)
                break;

            osDelay(500);
            elapsed += 500;
        }

        // پاکسازی فلگ‌های یک‌بار-مصرف بعد از پایان آلارم
        if (panic)    panic_active         = 0;
        if (wireless) { wireless_alarm = 0; wireless_trigger_mask = 0; }

        // ---- خاموش کردن آلارم ----
        notify_abort = 1;
        Alarm_Off();
        wsupdate = 1;

        // cooldown: جلوگیری از تریگر فوری مجدد
        // رویداد جدید در این مدت صبر می‌کند و بلافاصله بعد از cooldown اجرا می‌شود
        osDelay(3000);
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM3_Init();
  MX_USART2_UART_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_ADC2_Init();
  /* USER CODE BEGIN 2 */
  //MX_IWDG_Init();  // LSI ~40kHz, prescaler /32 → 1.25kHz، timeout ~2.6s
  DS18B20_Init(); // DWT را راه‌اندازی می‌کند — باید قبل از scheduler فراخوانی شود
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();
  Battery_Init();   // mutex حفاظت از hadc2 — باید بعد از osKernelInitialize باشد
  uart2_mutex = osMutexNew(NULL);  // mutex حفاظت از huart2

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */

  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  taskConfigInitHandle   = osThreadNew(Task_ConfigInit,   NULL, &attrConfigInit );
  taskMQ2Handle          = osThreadNew(Task_MQ2,          NULL, &attrMQ2        );
  taskKeyLearnHandle     = osThreadNew(Task_KeyLearn,     NULL, &attrKeyLearn   );
  taskAskLearnHandle     = osThreadNew(Task_AskLearn,     NULL, &attrAskLearn   );
  taskWS2812Handle       = osThreadNew(Task_WS2812,       NULL, &attrWS2812     );
  taskTempHandle         = osThreadNew(Task_Temp,         NULL, &attrTemp       );
  taskAlarmHandle        = osThreadNew(Task_Alarm,        NULL, &attrAlarm      );
  taskReceiveSMSHandle   = osThreadNew(Task_ReceiveSMS,   NULL, &attrRecvSMS    );
  taskNotifyHandle       = osThreadNew(Task_Notify,       NULL, &attrNotify     );
  osThreadNew(Task_CSQ, NULL, &attrCSQ);

  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV4;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_RCC_EnableCSS();
}

/**
  * @brief ADC1 Initialization Function
  */
static void MX_ADC1_Init(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};

  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC2 Initialization Function
  */
static void MX_ADC2_Init(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};

  hadc2.Instance = ADC2;
  hadc2.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc2.Init.ContinuousConvMode = DISABLE;
  hadc2.Init.DiscontinuousConvMode = DISABLE;
  hadc2.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc2.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc2.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc2) != HAL_OK)
  {
    Error_Handler();
  }

  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
  if (HAL_ADC_ConfigChannel(&hadc2, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  */
static void MX_I2C1_Init(void)
{
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM2 Initialization Function
  */
static void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 72-1;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 20-1;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM3 Initialization Function
  */
static void MX_TIM3_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 89;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_TIM_MspPostInit(&htim3);
}

/**
  * @brief USART2 Initialization Function
  */
static void MX_USART2_UART_Init(void)
{
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 9600 ;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{
  __HAL_RCC_DMA1_CLK_ENABLE();

  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);
  HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);
}

/**
  * @brief GPIO Initialization Function
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOC, TEMP_Pin|GPIO_PIN_2|LED3_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOA, LOGO_Pin|BUZZER_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOC, ALARM_Pin|SPK_Pin, GPIO_PIN_RESET);  // بوت: هر دو خاموش
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, LED1_Pin|LED2_Pin, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = TEMP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(TEMP_GPIO_Port, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_2|LED3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = LOGO_Pin|BUZZER_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = ALARM_Pin|SPK_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15
                          |Key1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = Key2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(Key2_GPIO_Port, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = LED1_Pin|LED2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

/* USER CODE BEGIN 4 */

// اگر stack overflow رخ دهد، این hook فراخوانی می‌شود
// LED1 ثابت روشن → overflow در یکی از task‌ها رخ داد
// configASSERT: LED3 روشن، LED1+2+LOGO خاموش، BUZZER متوسط (4Hz ~125ms)
void vAssertFailed(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3 | GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
    // 5 بوق سریع برای نشان دادن خطا، سپس ریستارت خودکار
    for (uint8_t k = 0; k < 5; k++)
    {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
        for (volatile uint32_t i = 0; i < 800000; i++);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
        for (volatile uint32_t i = 0; i < 800000; i++);
    }
    NVIC_SystemReset();
}

// stack overflow: LED3 چشمک تعداد N بار می‌زند — N = شناسه task
// بعد یک بوق کوتاه (جداکننده) سپس تکرار — کاربر تعداد چشمک‌ها را بشمارد
// جدول: 1=ConfigInit  2=WS2812  3=MQ2  4=Temp  5=ReceiveSMS
//        6=KeyLearn    7=AskLearn  8=Alarm  9=defaultTask/سایر
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    // همه LED و LOGO خاموش
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3 | GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6,  GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7,  GPIO_PIN_RESET);

    // شناسه task از روی اول اسم
    uint8_t n = 9;
    if (pcTaskName)
    {
        if      (pcTaskName[0] == 'C') n = 1;  // ConfigInit
        else if (pcTaskName[0] == 'W') n = 2;  // WS2812
        else if (pcTaskName[0] == 'M') n = 3;  // MQ2
        else if (pcTaskName[0] == 'T') n = 4;  // Temp
        else if (pcTaskName[0] == 'R') n = 5;  // ReceiveSMS
        else if (pcTaskName[0] == 'K') n = 6;  // KeyLearn
        else if (pcTaskName[1] == 's') n = 7;  // AskLearn  ('A'+'s')
        else if (pcTaskName[0] == 'A') n = 8;  // Alarm
    }

    // N بار چشمک LED3 برای شناسایی task خطادار، سپس ریستارت خودکار
    for (uint8_t k = 0; k < n; k++)
    {
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_SET);
        for (volatile uint32_t i = 0; i < 1800000; i++);
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_12, GPIO_PIN_RESET);
        for (volatile uint32_t i = 0; i < 1800000; i++);
    }
    // یک بوق کوتاه = پایان نشانگر
    for (volatile uint32_t i = 0; i < 3600000; i++);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
    for (volatile uint32_t i = 0; i < 1800000; i++);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET);
    for (volatile uint32_t i = 0; i < 1800000; i++);
    NVIC_SystemReset();
}

/* USER CODE END 4 */

// IWDG بدون HAL — رجیسترهای CMSIS مستقیماً
// LSI ~40kHz ÷ /32 = 1250Hz → reload 3249 ≈ 2.6s timeout
static void MX_IWDG_Init(void)
{
  IWDG->KR  = 0x5555;  // باز کردن دسترسی نوشتن
  IWDG->PR  = 0x03;    // prescaler /32
  IWDG->RLR = 3249;    // مقدار reload
  while (IWDG->SR);    // صبر برای sync شدن رجیسترها
  IWDG->KR  = 0xAAAA;  // reload اولیه
  IWDG->KR  = 0xCCCC;  // شروع IWDG
}

void StartDefaultTask(void *argument)
{
  for(;;)
  {
    IWDG->KR = 0xAAAA;  // refresh هر 1 ثانیه (timeout=2.6s)
    osDelay(1000);
  }
}

void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
