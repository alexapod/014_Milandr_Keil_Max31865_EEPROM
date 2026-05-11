// system.h
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdint.h>
#include "MDR32F9Q2I.h"
#include "MDR32FxQI_rst_clk.h"
#include "MDR32FxQI_port.h"
#include "MDR32FxQI_uart.h"   // Добавлено: UART
#include "MDR32FxQI_ssp.h"    // Для MAX31865 (SPI)

// Счётчик миллисекунд
extern volatile uint32_t ms_ticks;

// Инициализация CPU
void init_CPU(void);

// Задержки
void delay_ms(uint32_t ms);
void delay_us(uint32_t us);

// Функции вывода UART
void send_char(char c);
void send_string(const char* str);
void send_decimal(uint32_t value);
void send_hex(uint8_t value);
void send_hex32(uint32_t value);

#endif // SYSTEM_H