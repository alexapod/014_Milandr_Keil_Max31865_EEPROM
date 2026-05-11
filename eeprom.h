// eeprom.h
#ifndef EEPROM_H
#define EEPROM_H

#include <stdint.h>
#include <string.h>

// Адрес в Information Bank
#define CALIBRATION_ADDR     0x03F0      // 0x08000FF0
#define CALIBRATION_MAGIC    0x5AA55AA5

// Диапазон калибровки
#define MIN_CALIBRATION       (-50.0f)
#define MAX_CALIBRATION       (50.0f)

// Структура калибровки
typedef struct {
    uint32_t magic;           // Магическое число
    float    temp_offset;     // Смещение температуры
} CalibrationData;

// Глобальная переменная
extern CalibrationData cal_data;

// Функции
void init_eeprom(void);
void load_calibration(void);
void save_calibration(float offset);

#endif // EEPROM_H