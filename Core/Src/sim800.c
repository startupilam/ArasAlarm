#include "sim800.h"
#include "cmsis_os.h"
#include <string.h>
#include <stdio.h>

// پرچم قطع تماس — توسط Task_Alarm هنگام پایان آلارم ست می‌شود
extern volatile uint8_t notify_abort;

char sim_rx[SIM_RX_SIZE];
volatile uint16_t sim_rx_index = 0;


void SIM800_PowerKey(void)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    osDelay(2000);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
}

// شروع دریافت وقفه‌ای — بایت اول در sim_rx[0] ذخیره می‌شود
// AbortReceive برای جلوگیری از HAL_BUSY وقتی receive قبلی هنوز در انتظار است
void SIM800_StartRX(void)
{
    HAL_UART_AbortReceive(&huart2);
    sim_rx_index = 0;
    memset(sim_rx, 0, SIM_RX_SIZE);
    HAL_UART_Receive_IT(&huart2, (uint8_t*)&sim_rx[0], 1);
}

// انتظار برای یک رشته خاص در sim_rx
// 50ms sleep: به Normal/AboveNormal tasks فرصت اجرا می‌دهد
uint8_t SIM800_WaitFor(const char *str, uint32_t timeout)
{
    uint32_t start = HAL_GetTick();
    while (HAL_GetTick() - start < timeout)
    {
        if (strstr(sim_rx, str))
            return 1;
        osDelay(50);
    }
    return 0;
}

// ارسال دستور AT و انتظار برای پاسخ
uint8_t SIM800_SendCmd(const char *cmd, const char *expect, uint32_t timeout)
{
    SIM800_StartRX();
    HAL_UART_Transmit(&huart2, (uint8_t*)cmd, strlen(cmd), 200);
    return SIM800_WaitFor(expect, timeout);
}

// init پایه ماژول
// mutex فقط دور هر AT command نگه داشته می‌شود — نه دور osDelay های طولانی
uint8_t SIM800_Init(void)
{
    uint8_t ready = 0;

    // پیش‌فاز: خروج از هر حالت ورود داده‌ای (PDU/text SMS)
    // اگر STM32 در حین ارسال SMS ریست شده باشد، SIM800 در حالت انتظار Ctrl+Z می‌ماند
    // و به دستور AT جواب نمی‌دهد — ESC+Ctrl+Z آن حالت را لغو می‌کند
    if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
    {
        static const uint8_t abort_seq[] = { 0x1B, 0x1A };  // ESC + Ctrl+Z
        SIM800_StartRX();
        HAL_UART_Transmit(&huart2, (uint8_t*)abort_seq, sizeof(abort_seq), 200);
    }
    if (uart2_mutex) osMutexRelease(uart2_mutex);
    osDelay(500);  // انتظار برای پردازش لغو توسط SIM800

    // فاز ۱: تا ۶ تلاش — آیا ماژول از قبل روشن است؟
    // ۶ تلاش × ۱.۵ ثانیه ≈ ۹ ثانیه — کافی برای boot اولیه SIM800 بعد از power-on
    for (uint8_t i = 0; i < 6 && !ready; i++)
    {
        if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
        SIM800_StartRX();
        HAL_UART_Transmit(&huart2, (uint8_t*)"AT\r\n", 4, 200);
        ready = SIM800_WaitFor("OK", 1000);
        if (uart2_mutex) osMutexRelease(uart2_mutex);
        if (!ready) osDelay(500);
    }

    if (!ready)
    {
        // فاز ۲: روشن کردن — فقط اگر SIM800 واقعاً خاموش باشد
        SIM800_PowerKey();
        osDelay(5000);  // انتظار boot بدون mutex

        // فاز ۳: تا ۵ تلاش بعد از boot
        for (uint8_t i = 0; i < 5 && !ready; i++)
        {
            if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
            SIM800_StartRX();
            HAL_UART_Transmit(&huart2, (uint8_t*)"AT\r\n", 4, 200);
            ready = SIM800_WaitFor("OK", 2000);
            if (uart2_mutex) osMutexRelease(uart2_mutex);
            if (!ready) osDelay(1000);
        }
    }

    if (!ready) return 0;

    // فاز ۴: پیکربندی
    if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
    SIM800_SendCmd("ATE0\r\n",              "OK", 2000);
    SIM800_SendCmd("AT+CMGF=1\r\n",         "OK", 2000);
    SIM800_SendCmd("AT+CNMI=1,2,0,0,0\r\n", "OK", 2000);
    if (uart2_mutex) osMutexRelease(uart2_mutex);
    return 1;
}

// چک سیم‌کارت — تا ۵ تلاش با فاصله ۱ ثانیه
// mutex فقط دور هر AT+CPIN? نگه داشته می‌شود — نه دور osDelay بین تلاش‌ها
uint8_t SIM800_CheckSIM(void)
{
    uint8_t result = 0;
    for (uint8_t i = 0; i < 5; i++)
    {
        if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
        uint8_t ok = SIM800_SendCmd("AT+CPIN?\r\n", "READY", 3000);
        if (uart2_mutex) osMutexRelease(uart2_mutex);

        if (ok) { result = 1; break; }
        osDelay(1000);  // انتظار بدون mutex
    }
    return result;
}

// انتظار برای ثبت در شبکه — تا timeout_ms میلی‌ثانیه
// بازگشت: 1=ثبت در شبکه خانه یا رومینگ، 0=ثبت نشده در مهلت
uint8_t SIM800_WaitForNetwork(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    while (HAL_GetTick() - start < timeout_ms)
    {
        if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
        SIM800_StartRX();
        HAL_UART_Transmit(&huart2, (uint8_t*)"AT+CREG?\r\n", 10, 200);
        SIM800_WaitFor("+CREG:", 2000);
        // stat=1: شبکه خانه | stat=5: رومینگ
        uint8_t ok = (strstr(sim_rx, ",1") != NULL) ||
                     (strstr(sim_rx, ",5") != NULL);
        if (uart2_mutex) osMutexRelease(uart2_mutex);
        if (ok) return 1;
        osDelay(2000);
    }
    return 0;
}

// خواندن RSSI از ماژول — باید داخل uart2_mutex فراخوانی شود
// بازگشت: 0-31=مقدار RSSI، 99=نامشخص، 255=خطا
uint8_t SIM800_GetRSSI(void)
{
    SIM800_StartRX();
    HAL_UART_Transmit(&huart2, (uint8_t*)"AT+CSQ\r\n", 8, 200);
    if (!SIM800_WaitFor("+CSQ:", 2000)) return 255;
    const char *p = strstr(sim_rx, "+CSQ:");
    if (!p) return 255;
    p += 5;
    while (*p == ' ') p++;
    uint8_t rssi = 0;
    while (*p >= '0' && *p <= '9')
        rssi = (uint8_t)(rssi * 10 + (*p++ - '0'));
    return rssi;
}

// ارسال SMS متنی ساده
uint8_t SIM800_SendSMS_Text(const char *number, const char *text)
{
    if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);

    char cmd[64];
    uint8_t result = 0;
    uint8_t ctrlZ = 26;

    if (!SIM800_SendCmd("AT+CMGF=1\r\n",          "OK", 2000)) goto done_text;
    SIM800_SendCmd("AT+CSMP=17,167,0,0\r\n", "OK", 2000);   // GSM 7-bit (undo Persian UCS2)

    snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"\r\n", number);
    SIM800_StartRX();
    HAL_UART_Transmit(&huart2, (uint8_t*)cmd, strlen(cmd), 200);

    if (!SIM800_WaitFor(">", 5000)) goto done_text;

    HAL_UART_Transmit(&huart2, (uint8_t*)text, strlen(text), (uint32_t)strlen(text) * 2 + 100);
    HAL_UART_Transmit(&huart2, &ctrlZ, 1, 200);

    result = SIM800_WaitFor("+CMGS", 7000);

done_text:
    if (uart2_mutex) osMutexRelease(uart2_mutex);
    return result;
}

// پارسینگ URC دریافت SMS:
// فرمت: +CMT: "+98912XXXXXXX","","YY/MM/DD,HH:MM:SS+ZZ"\r\n<text>\r\n
// بازگشت: 1 موفق، 0 فرمت نامعتبر
uint8_t SIM800_ParseCMT(const char *buf,
                         char *number, uint8_t num_len,
                         char *text,   uint8_t text_len)
{
    // رد شدن از "+CMT:" و فضاهای خالی
    const char *p = buf;
    while (*p && *p != '"') p++;
    if (!*p) return 0;
    p++; // skip opening "

    // کپی شماره فرستنده
    uint8_t i = 0;
    while (*p && *p != '"' && i < (uint8_t)(num_len - 1))
        number[i++] = *p++;
    number[i] = '\0';

    // رفتن به ابتدای خط بعدی (متن پیامک)
    while (*p && *p != '\n') p++;
    if (!*p) return 0;
    p++; // skip \n

    // کپی متن تا \r یا \n
    i = 0;
    while (*p && *p != '\r' && *p != '\n' && i < (uint8_t)(text_len - 1))
        text[i++] = *p++;
    text[i] = '\0';

    return (i > 0) ? 1 : 0;
}

// ساخت PDU برای SMS یونیکد (UCS2) — حالت PDU (AT+CMGF=0)
// فرمت: [SMSC=00][PDU-type=11][MR=00][DA-len][DA-type][BCD][PID=00][DCS=08][VP=A7][UDL][body UCS2 BE]
// بازگشت: تعداد کل بایت‌های PDU (شامل بایت SMSC)؛ AT+CMGS باید با (ret-1) فراخوانی شود
static uint16_t Build_UCS2_PDU(const char *number, const char *utf8_text,
                                uint8_t *out, uint16_t max_out)
{
    uint16_t p = 0;

    out[p++] = 0x00;  // SMSC = 0: از SIM استفاده شود
    out[p++] = 0x11;  // SMS-SUBMIT + VP=Relative
    out[p++] = 0x00;  // Message Reference

    const char *num  = number;
    uint8_t     intl = (*num == '+');
    if (intl) num++;

    uint8_t nlen = 0;
    while (num[nlen] >= '0' && num[nlen] <= '9' && nlen < 20) nlen++;

    uint8_t bcd_bytes = (uint8_t)((nlen + 1) / 2);
    if (p + 2u + bcd_bytes + 5u > max_out) return 0;

    out[p++] = nlen;
    out[p++] = intl ? 0x91u : 0x81u;

    for (uint8_t i = 0; i < bcd_bytes; i++)
    {
        uint8_t lo = (uint8_t)(num[i * 2] - '0');
        uint8_t hi = (i * 2 + 1 < nlen) ? (uint8_t)(num[i * 2 + 1] - '0') : 0xFu;
        out[p++] = (uint8_t)((hi << 4) | lo);
    }

    out[p++] = 0x00;  // PID
    out[p++] = 0x08;  // DCS: UCS2
    out[p++] = 0xA7;  // VP: 24h (relative)

    uint16_t udl_pos = p++;  // UDL — بعداً پر می‌شود
    uint16_t udl     = 0;

    const char *u = utf8_text;
    while (*u && p + 2u <= max_out)
    {
        uint32_t cp = 0;
        uint8_t  b  = (uint8_t)*u;

        if      (b < 0x80u)
            { cp = b; u += 1; }
        else if ((b & 0xE0u) == 0xC0u && u[1])
            { cp = (uint32_t)((b & 0x1Fu) << 6)  | ((uint8_t)u[1] & 0x3Fu); u += 2; }
        else if ((b & 0xF0u) == 0xE0u && u[1] && u[2])
            { cp = (uint32_t)((b & 0x0Fu) << 12) | (uint32_t)(((uint8_t)u[1] & 0x3Fu) << 6)
                 | ((uint8_t)u[2] & 0x3Fu); u += 3; }
        else { u += 4; continue; }  // 4-byte UTF-8: emoji/rare — skip full sequence

        out[p++] = (uint8_t)(cp >> 8);
        out[p++] = (uint8_t)(cp & 0xFFu);
        udl += 2u;
    }

    out[udl_pos] = (uint8_t)udl;
    return p;
}

// ارسال SMS فارسی — ورودی UTF-8، ارسال با PDU mode (AT+CMGF=0)
// در text mode (AT+CSCS=GSM پیش‌فرض) SIM800 بدنه را GSM-7bit تفسیر می‌کند؛
// PDU mode تنها روش قابل‌اطمینان برای ارسال UCS2 فارسی است
uint8_t SIM800_SendSMS_Persian(const char *number, const char *utf8_text)
{
    if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);

    static uint8_t pdu[300];      // max ~255 bytes PDU با پیام ۱۲۰ کاراکتری
    static char    pdu_hex[601];  // 300 بایت × 2 hex + null
    static const char HEX[] = "0123456789ABCDEF";

    char    cmd[32];
    uint8_t result = 0;
    uint8_t ctrlZ  = 26;

    uint16_t pdu_len = Build_UCS2_PDU(number, utf8_text, pdu, sizeof(pdu));
    if (pdu_len == 0) goto done_persian;

    for (uint16_t i = 0; i < pdu_len; i++)
    {
        pdu_hex[i * 2]     = HEX[(pdu[i] >> 4) & 0xFu];
        pdu_hex[i * 2 + 1] = HEX[pdu[i]        & 0xFu];
    }
    pdu_hex[pdu_len * 2] = '\0';

    if (!SIM800_SendCmd("AT+CMGF=0\r\n", "OK", 2000)) goto done_persian;

    // AT+CMGS=N — N = تعداد بایت‌های PDU بدون بایت طول SMSC (pdu_len - 1)
    sprintf(cmd, "AT+CMGS=%u\r\n", (unsigned)(pdu_len - 1u));
    SIM800_StartRX();
    HAL_UART_Transmit(&huart2, (uint8_t*)cmd, strlen(cmd), 200);

    if (!SIM800_WaitFor(">", 5000)) goto done_persian;

    HAL_UART_Transmit(&huart2, (uint8_t*)pdu_hex, pdu_len * 2u, pdu_len * 4u + 200u);
    HAL_UART_Transmit(&huart2, &ctrlZ, 1, 200);

    result = SIM800_WaitFor("+CMGS", 10000);

done_persian:
    // بازگشت به حالت متنی — +CMT: دریافت پیامک ورودی باید به فرمت text باشد
    SIM800_SendCmd("AT+CMGF=1\r\n", "OK", 2000);
    if (uart2_mutex) osMutexRelease(uart2_mutex);
    return result;
}

// شماره‌گیری صوتی — باید داخل uart2_mutex فراخوانی شود
// ATD<number>; → زنگ ring_ms میلی‌ثانیه (یا تا notify_abort) → ATH
// mutex حین زنگ آزاد می‌شود تا Task_ReceiveSMS بتواند SMS غیرفعال‌سازی را پردازش کند
void SIM800_Call(const char *number, uint32_t ring_ms)
{
    char cmd[32];
    sprintf(cmd, "ATD%s;\r\n", number);

    SIM800_StartRX();
    HAL_UART_Transmit(&huart2, (uint8_t*)cmd, strlen(cmd), 200);

    if (SIM800_WaitFor("OK", 5000))
    {
        // mutex را حین زنگ آزاد می‌کنیم — Task_ReceiveSMS می‌تواند در این فاصله اجرا شود
        if (uart2_mutex) osMutexRelease(uart2_mutex);

        uint32_t elapsed = 0;
        while (elapsed < ring_ms && !notify_abort)
        {
            osDelay(500);
            elapsed += 500;
        }

        // گرفتن مجدد mutex برای دستور ATH
        if (uart2_mutex) osMutexAcquire(uart2_mutex, osWaitForever);
    }

    // قطع تماس
    SIM800_StartRX();
    HAL_UART_Transmit(&huart2, (uint8_t*)"ATH\r\n", 5, 200);
    SIM800_WaitFor("OK", 3000);
}
