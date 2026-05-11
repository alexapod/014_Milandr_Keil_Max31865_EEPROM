/* Назначение:
 * - Инициализация UART2 (115200, 8N1)
 * - Обработка команд от пользователя
 * - Вывод: меню, статус, управление LED, температура
 * - Калибровка датчика температуры с сохранением в EEPROM
 */

#define _ISOC99_SOURCE

#include "uart.h"
#include <ctype.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

#include "gpio.h"
#include "max31865.h"
#include "system.h"
#include "MDR32FxQI_eeprom.h"
#include "eeprom.h"  // ← Добавлено для EEPROM

// Внешние переменные состояния светодиодов
extern volatile uint8_t auto_temp_enabled;
extern volatile uint8_t led1_enabled, led2_enabled, led3_enabled, led4_enabled;

// === Калибровка ===
static uint8_t cal_mode = 0;
static char cal_input[32];
static int cal_idx = 0;

/*=====================================================================================
   ИНИЦИАЛИЗАЦИЯ UART2
=====================================================================================*/

void init_UART(void) {
    // Включаем тактирование для PORTD и UART2
    RST_CLK_PCLKcmd(RST_CLK_PCLK_PORTD | RST_CLK_PCLK_UART2, ENABLE);

    // Настройка PD0 (RX) и PD1 (TX)
    PORT_InitTypeDef portInit;
    PORT_StructInit(&portInit);
    portInit.PORT_Pin = UART_RX | UART_TX;
    portInit.PORT_OE = PORT_OE_IN;
    portInit.PORT_FUNC = PORT_FUNC_ALTER;
    portInit.PORT_MODE = PORT_MODE_DIGITAL;
    portInit.PORT_SPEED = PORT_SPEED_MAXFAST;
    PORT_Init(MDR_PORTD, &portInit);

    // Делитель частоты
    UART_BRGInit(MDR_UART2, UART_HCLKdiv1);

    // Конфигурация UART
    UART_InitTypeDef uartInit;
    UART_StructInit(&uartInit);
    uartInit.UART_BaudRate = 115200;
    uartInit.UART_WordLength = UART_WordLength8b;
    uartInit.UART_StopBits = UART_StopBits1;
    uartInit.UART_Parity = UART_Parity_No;
    uartInit.UART_FIFOMode = UART_FIFO_OFF;
    UART_Init(MDR_UART2, &uartInit);
    UART_Cmd(MDR_UART2, ENABLE);
}

/*=====================================================================================
   МЕНЮ И СТАТУС
=====================================================================================*/

void show_menu(void) {
    send_string("\r\n");
    send_string("---------- LED & SENSOR CONTROL ---------\r\n");
    send_string("Commands:\r\n");
    send_string("  H/h - Help\r\n");
    send_string("  S/s - Show system status\r\n");
    send_string("  L/l - Verify LEDs: ON -> OFF\r\n");
    send_string("  T/t - Read temperature (once)\r\n");
    send_string("  A/a - Toggle auto-read (3s interval)\r\n");
    send_string("  1..4 - Toggle LED VD1..VD4\r\n");
    send_string("  C/c - Start calibration (t 25.0 or r 107.75)\r\n");
    send_string("----------------------------------------\r\n");
    send_string("\r\n");
}

void show_status(void) {
    char msg[128];
    sprintf(msg,
            "Status:\r\n"
            "  LED1 (VD1): %s\r\n"
            "  LED2 (VD2): %s\r\n"
            "  LED3 (VD3): %s\r\n"
            "  LED4 (VD4): %s\r\n",
            led1_enabled ? "ON" : "OFF",
            led2_enabled ? "ON" : "OFF",
            led3_enabled ? "ON" : "OFF",
            led4_enabled ? "ON" : "OFF");
    send_string(msg);
}

/*=====================================================================================
   ОБРАБОТКА КОМАНД
=====================================================================================*/

void process_immediate_command(uint8_t cmd) {
    // Режим калибровки — ожидаем строку
    if (cal_mode) {
        if (cmd == '\r' || cmd == '\n') {
            cal_input[cal_idx] = '\0';
            cal_idx = 0;
            cal_mode = 0;

            float value;
            if (sscanf(cal_input, "t%f", &value) == 1) {
                float measured = MAX31865_ReadTemperature(1);
                if (measured < -990.0f) {
                    send_string("CAL: Error — sensor not responding!\r\n");
                    return;
                }
                float offset = value - measured;

                send_string("CAL: Temp-based offset = ");
                send_decimal((uint32_t)(offset * 100));
                send_string(" C (x0.01)\r\n");

                save_calibration(offset);  // Сохранение в EEPROM
            }
            else if (sscanf(cal_input, "r%f", &value) == 1) {
                uint16_t rtd_raw = MAX31865_ReadRTD(1);
                if (rtd_raw == 0 || rtd_raw == 0xFFFF) {
                    send_string("CAL: Invalid RTD reading!\r\n");
                    return;
                }
                float R = (rtd_raw * 430.0f) / 32768.0f;
                float ideal_temp = (value - 100.0f) / 0.385f;
                float measured_temp = (R - 100.0f) / 0.385f;
                float offset = ideal_temp - measured_temp;

                send_string("CAL: R-based offset = ");
                send_decimal((uint32_t)(offset * 100));
                send_string(" C (x0.01)\r\n");

                save_calibration(offset);  // Сохранение в EEPROM
            }
            else {
                send_string("CAL: Invalid format. Use 't 25.0' or 'r 107.75'\r\n");
            }
            return;
        }

        // Накопление ввода
        if (cal_idx < (int)(sizeof(cal_input) - 1) && (isprint(cmd) || cmd == ' ')) {
            cal_input[cal_idx++] = cmd;
        }
        return;
    }

    // Обычные команды
    char upper_cmd = toupper(cmd);

    switch (upper_cmd) {
    case 'H':
        show_menu();
        break;

    case 'S':
        show_status();
        break;

    case 'L':
        send_string("Verify LEDs: ALL ON... ");
        led1_enabled = led2_enabled = led3_enabled = led4_enabled = 1;
        LED_ON(LED_ALL);
        delay_ms(1000);
        send_string("OFF\r\n");
        led1_enabled = led2_enabled = led3_enabled = led4_enabled = 0;
        LED_OFF(LED_ALL);
        break;

case 'T':
    send_string("TEMP: Reading...\r\n");
    {
        uint16_t rtd_raw = MAX31865_ReadRTD(1);
        float R_measured = (rtd_raw * 430.0f) / 32768.0f;
        float T_measured = (R_measured - 100.0f) / 0.385f;
        float T_calibrated = T_measured + cal_data.temp_offset;
        float R_calibrated = 100.0f + T_calibrated * 0.385f;

        char msg[256];
        if (rtd_raw == 0 || rtd_raw == 0xFFFF) {
            sprintf(msg, "  T1 = ERROR (RTD=%u, check wiring)\r\n", rtd_raw);
        } else {
            sprintf(msg,
                    "\r\n"
                    "T1 REAL (with cal)\r\n"
                    "T1 = %.1f C    R = %.1f Ohm\r\n\r\n"
                    "T1 MEASURED (without cal)\r\n"
                    "T1 = %.1f C    R = %.1f Ohm\r\n",
                    T_calibrated,
                    R_calibrated,
                    T_measured,
                    R_measured);
        }
        send_string(msg);
    }
    break;

    case 'A':
        auto_temp_enabled = !auto_temp_enabled;
        if (auto_temp_enabled)
            send_string("AUTO-READ TEMPERATURE: ENABLED (every 3s)\r\n");
        else
            send_string("AUTO-READ TEMPERATURE: DISABLED\r\n");
        break;

    case '1':
        led1_enabled = !led1_enabled;
        set_led_state(1, led1_enabled);
        send_string(led1_enabled ? "LED1 (VD1): ON\r\n" : "LED1 (VD1): OFF\r\n");
        break;

    case '2':
        led2_enabled = !led2_enabled;
        set_led_state(2, led2_enabled);
        send_string(led2_enabled ? "LED2 (VD2): ON\r\n" : "LED2 (VD2): OFF\r\n");
        break;

    case '3':
        led3_enabled = !led3_enabled;
        set_led_state(3, led3_enabled);
        send_string(led3_enabled ? "LED3 (VD3): ON\r\n" : "LED3 (VD3): OFF\r\n");
        break;

    case '4':
        led4_enabled = !led4_enabled;
        set_led_state(4, led4_enabled);
        send_string(led4_enabled ? "LED4 (VD4): ON\r\n" : "LED4 (VD4): OFF\r\n");
        break;

    case 'C':
        send_string("CAL: Enter reference value:\r\n");
        send_string("  t 25.0 - if real temp is 25.0 C\r\n");
        send_string("  r 107.75 - if RTD = 107.75 Ohm\r\n");
        cal_idx = 0;
        cal_input[0] = '\0';
        cal_mode = 1;
        break;

    default:
        send_string("Unknown command. Type 'H' for help.\r\n");
        break;
    }
}