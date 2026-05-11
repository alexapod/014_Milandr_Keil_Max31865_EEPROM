// eeprom.c — Используем официальные EEPROM-функции из SPL

#include "eeprom.h"
#include "MDR32FxQI_eeprom.h"
#include "MDR32FxQI_rst_clk.h"
#include "system.h"

CalibrationData cal_data;

// === Чтение слова из Information Bank ===
static uint32_t eeprom_read(uint32_t addr) {
    return EEPROM_ReadWord(addr, EEPROM_Info_Bank_Select);
}

// === Запись слова в Information Bank ===
static void eeprom_write(uint32_t addr, uint32_t data) {
    EEPROM_ProgramWord(addr, EEPROM_Info_Bank_Select, data);
}

// === Сохранение калибровки ===
void save_calibration(float offset) {
    if (offset < MIN_CALIBRATION || offset > MAX_CALIBRATION) {
        send_string("CAL: Offset out of range!\r\n");
        return;
    }

    send_string("CAL: Saving offset = ");
    send_decimal((uint32_t)(offset * 100));
    send_string(" C (x0.01)\r\n");

    __disable_irq();

    RST_CLK_PCLKcmd(RST_CLK_PCLK_EEPROM, ENABLE);
    EEPROM_SetLatency(EEPROM_Latency_1);
    EEPROM_ErasePage(CALIBRATION_ADDR, EEPROM_Info_Bank_Select);

    uint32_t offset_u32;
    memcpy(&offset_u32, &offset, sizeof(float));

    eeprom_write(CALIBRATION_ADDR,     CALIBRATION_MAGIC);
    eeprom_write(CALIBRATION_ADDR + 4, offset_u32);

    EEPROM_UpdateDCache();
    __enable_irq();

    uint32_t magic_check = eeprom_read(CALIBRATION_ADDR);
    uint32_t offset_check = eeprom_read(CALIBRATION_ADDR + 4);

    send_string("CHECK: Magic = 0x");
    send_hex32(magic_check);
    send_string("\r\n");
    send_string("CHECK: Offset = 0x");
    send_hex32(offset_check);
    send_string("\r\n");

    if (magic_check == CALIBRATION_MAGIC && offset_check == offset_u32) {
        cal_data.temp_offset = offset;
        send_string("CAL: Save OK!\r\n");
    } else {
        send_string("CAL: Save FAILED!\r\n");
    }
}

// === Загрузка калибровки ===
void load_calibration(void) {
    uint32_t magic = eeprom_read(CALIBRATION_ADDR);
    uint32_t offset_u32 = eeprom_read(CALIBRATION_ADDR + 4);

    if (magic == CALIBRATION_MAGIC && offset_u32 != 0xFFFFFFFF) {
        cal_data.magic = magic;
        memcpy(&cal_data.temp_offset, &offset_u32, sizeof(float));
        send_string("CAL: Loaded offset = ");
        send_decimal((uint32_t)(cal_data.temp_offset * 100));
        send_string(" C (x0.01)\r\n");
    } else {
        cal_data.magic = CALIBRATION_MAGIC;
        cal_data.temp_offset = 0.0f;
        send_string("CAL: No valid data, using default (0.00 C)\r\n");
    }
}

// === Инициализация ===
void init_eeprom(void) {
    RST_CLK_PCLKcmd(RST_CLK_PCLK_EEPROM, ENABLE);
    load_calibration();
}