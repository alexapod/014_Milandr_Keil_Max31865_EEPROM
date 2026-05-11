// <h> JTAG pins protection for MCU MDR32F9Q2I, K1986VE9xI and MDR32FG16S1QI
// <i> Prevents RXTX and OE bits setting for JTAG when doing GPIO read-modify-write
// <i> Uncomment the definition(s) below to define used JTAG port(s).
// <i> Leave all commented/unchecked if there is no GPIO pins combined with JTAG.

// <c> JTAG_A pins protection
//#define USE_JTAG_A
// </c>

// <c> JTAG_B pins protection
//#define USE_JTAG_B
// </c>
// </h>

#define _ISOC99_SOURCE
#include <stdio.h>
#include <math.h>

#include "MDR32FxQI_eeprom.h"
#include "gpio.h"
#include "max31865.h"
#include "system.h"
#include "uart.h"
#include "eeprom.h"

volatile uint8_t uart_ready = 0;
volatile uint8_t auto_temp_enabled = 0;
uint32_t last_auto_read = 0;

extern void show_menu(void);
extern void process_immediate_command(uint8_t cmd);

int main(void) {
    init_CPU();
    delay_ms(10);
    init_UART();
    init_GPIO();

    MAX31865_Init();
    SysTick_Config(SystemCoreClock / 1000);
    startup_animation();

    send_string("System started.\r\n");
    init_eeprom();
    send_string("Waiting for 'H'...\r\n");

    uint32_t start_time = ms_ticks;
    uint32_t timeout_duration = 120000;  // 120 секунд
    uint32_t last_update = ms_ticks;

    while ((ms_ticks - start_time) < timeout_duration) {
        if ((ms_ticks - last_update) >= 5000) {
            int32_t time_left = (timeout_duration - (ms_ticks - start_time)) / 1000;
            send_string("Time remaining: ");
            send_decimal(time_left);
            send_string(" seconds. Press 'H' to connect.\r\n");
            last_update = ms_ticks;
        }

        if (!(MDR_UART2->FR & UART_FLAG_RXFE)) {
            uint8_t data = (uint8_t)(MDR_UART2->DR & 0xFF);
            if (data == 'H' || data == 'h') {
                uart_ready = 1;
                send_string("\r\nTerminal connected!\r\n");
                connect_animation();

                send_string("INITIAL TEMP READ:\r\n");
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
                show_menu();
                break;
            }
        }
        delay_ms(10);
    }

    if (!uart_ready) {
        send_string("\r\n[TIMEOUT] No 'H' received. Session closed.\r\n");
        while (1) {
            LED_TOGGLE(LED_1);
            delay_ms(500);
        }
    }

    while (1) {
        if (!(MDR_UART2->FR & UART_FLAG_RXFE)) {
            uint8_t data = (uint8_t)(MDR_UART2->DR & 0xFF);
            process_immediate_command(data);
        }

        if (auto_temp_enabled && (ms_ticks - last_auto_read) >= 3000) {
            uint16_t rtd_raw = MAX31865_ReadRTD(1);
            float R_measured = (rtd_raw * 430.0f) / 32768.0f;
            float T_measured = (R_measured - 100.0f) / 0.385f;
            float T_calibrated = T_measured + cal_data.temp_offset;
            float R_calibrated = 100.0f + T_calibrated * 0.385f;

            char msg[256];
            sprintf(msg,
                    "\r\n"
                    "AUTO: T1 REAL (calibrated)\r\n"
                    "T1 = %.1f C    R = %.1f Ohm\r\n\r\n"
                    "T1 MEASURED (raw)\r\n"
                    "T1 = %.1f C    R = %.1f Ohm\r\n",
                    T_calibrated,
                    R_calibrated,
                    T_measured,
                    R_measured);
            send_string(msg);
            last_auto_read = ms_ticks;
        }
        delay_ms(10);
    }
}