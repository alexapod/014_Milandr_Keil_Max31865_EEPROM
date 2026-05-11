#include "system.h"
#include "uart.h"
#include "gpio.h"

// Глобальный счётчик миллисекунд
volatile uint32_t ms_ticks = 0;

//Обработчик прерывания от SysTick
void SysTick_Handler(void)
{
    ms_ticks++;
}

//Инициализация тактирования ядра от внешнего кварца 8 МГц
void init_CPU(void)
{
    RST_CLK_DeInit(); // Полный сброс системы тактирования

    // Включаем HSE (внешний кварц)
    RST_CLK_HSEconfig(RST_CLK_HSE_ON);
    while (RST_CLK_HSEstatus() != SUCCESS);

    // Настройка делителей: HSE -> CPU_C1 -> CPU_C3
    RST_CLK_CPUclkSelectionC1(RST_CLK_CPU_C1srcHSEdiv1);
    RST_CLK_CPUclkPrescaler(RST_CLK_CPUclkDIV1);
    RST_CLK_CPUclkSelection(RST_CLK_CPUclkCPU_C3);

    // Обновляем значение SystemCoreClock
    SystemCoreClockUpdate();

    SysTick_Config(SystemCoreClock / 1000);
}

//Блокирующая задержка в миллисекундах
//  — количество миллисекунд

void delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms)
    {
        // Пусто — ждём
    }
}

// Отправка одного символа по UART1
// c — символ для отправки
// Использует прямое чтение регистра FR, так как UART_FLAG_TXE не существует в SPL.

void send_char(char c)
{
    // Ждём, пока FIFO передатчика не будет полон
    while (MDR_UART2->FR & UART_FLAG_TXFF)
    {
        // Ждём освобождения буфера
    }
    MDR_UART2->DR = (uint32_t)c;
}

// Отправка строки по UART
// str — указатель на строку (C-style, null-terminated)

void send_string(const char* str)
{
    while (*str)
    {
        send_char(*str++);
    }
}

// Отправка беззнакового числа в десятичном виде
// value — число для отправки

void send_decimal(uint32_t value)
{
    char buf[12];
    int i = 0;

    if (value == 0)
    {
        send_char('0');
        return;
    }

    // Заполняем буфер с конца
    while (value > 0)
    {
        buf[i++] = (value % 10) + '0';
        value /= 10;
    }

    // Выводим в обратном порядке
    while (i > 0)
    {
        send_char(buf[--i]);
    }
}

void send_hex(uint8_t value) {
    char hex[] = "0123456789ABCDEF";
    send_char(hex[(value >> 4) & 0xF]);
    send_char(hex[value & 0xF]);
}

void send_hex32(uint32_t value) {
    char hex[] = "0123456789ABCDEF";
    send_char(hex[(value >> 28) & 0xF]);
    send_char(hex[(value >> 24) & 0xF]);
    send_char(hex[(value >> 20) & 0xF]);
    send_char(hex[(value >> 16) & 0xF]);
    send_char(hex[(value >> 12) & 0xF]);
    send_char(hex[(value >>  8) & 0xF]);
    send_char(hex[(value >>  4) & 0xF]);
    send_char(hex[ value        & 0xF]);
}