#ifndef LCD1602_H
#define LCD1602_H

#include <stdint.h>
#include "esp_err.h"

#define LCD1602_COLUMNS 16
#define LCD1602_ROWS 2

esp_err_t lcd1602_init(void);
void lcd1602_clear(void);
void lcd1602_set_cursor(uint8_t row, uint8_t column);
void lcd1602_write(const char *text);
void lcd1602_write_line(uint8_t row, const char *text);

#endif
