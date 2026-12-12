#include "lcd1602.h"

#include <stddef.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/*
 * LCD 1602A - HD44780
 * Interfaz paralela de cuatro bits.
 *
 * RS: GPIO5
 * E : GPIO6
 * D4: GPIO7
 * D5: GPIO10
 * D6: GPIO11
 * D7: GPIO12
 */

#define LCD_RS GPIO_NUM_5
#define LCD_EN GPIO_NUM_6
#define LCD_D4 GPIO_NUM_7
#define LCD_D5 GPIO_NUM_10
#define LCD_D6 GPIO_NUM_11
#define LCD_D7 GPIO_NUM_12

static void lcd_write_nibble(uint8_t nibble)
{
    ESP_ERROR_CHECK(gpio_set_level(LCD_D4, (nibble >> 0) & 1));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D5, (nibble >> 1) & 1));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D6, (nibble >> 2) & 1));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D7, (nibble >> 3) & 1));

    ESP_ERROR_CHECK(gpio_set_level(LCD_EN, 1));
    esp_rom_delay_us(2);
    ESP_ERROR_CHECK(gpio_set_level(LCD_EN, 0));

    esp_rom_delay_us(50);
}

static void lcd_write_byte(bool rs, uint8_t value)
{
    ESP_ERROR_CHECK(gpio_set_level(LCD_RS, rs ? 1 : 0));

    lcd_write_nibble(value >> 4);
    lcd_write_nibble(value & 0x0F);
}

static void lcd_command(uint8_t command)
{
    lcd_write_byte(false, command);

    if (command == 0x01 || command == 0x02) {
        esp_rom_delay_us(2000);
    }
}

static void lcd_data(uint8_t data)
{
    lcd_write_byte(true, data);
}

esp_err_t lcd1602_init(void)
{
    const uint64_t pin_mask =
        (1ULL << LCD_RS) |
        (1ULL << LCD_EN) |
        (1ULL << LCD_D4) |
        (1ULL << LCD_D5) |
        (1ULL << LCD_D6) |
        (1ULL << LCD_D7);

    gpio_config_t config = {
        .pin_bit_mask = pin_mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    esp_err_t err = gpio_config(&config);

    if (err != ESP_OK) {
        return err;
    }

    ESP_ERROR_CHECK(gpio_set_level(LCD_RS, 0));
    ESP_ERROR_CHECK(gpio_set_level(LCD_EN, 0));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D4, 0));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D5, 0));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D6, 0));
    ESP_ERROR_CHECK(gpio_set_level(LCD_D7, 0));

    vTaskDelay(pdMS_TO_TICKS(50));

    // Inicialización HD44780 en modo de cuatro bits.
    lcd_write_nibble(0x03);
    vTaskDelay(pdMS_TO_TICKS(5));

    lcd_write_nibble(0x03);
    esp_rom_delay_us(150);

    lcd_write_nibble(0x03);
    esp_rom_delay_us(150);

    lcd_write_nibble(0x02);
    esp_rom_delay_us(150);

    lcd_command(0x28);
    lcd_command(0x08);
    lcd_command(0x01);
    lcd_command(0x06);
    lcd_command(0x0C);

    return ESP_OK;
}

void lcd1602_clear(void)
{
    lcd_command(0x01);
}

void lcd1602_set_cursor(uint8_t row, uint8_t column)
{
    if (row >= LCD1602_ROWS || column >= LCD1602_COLUMNS) {
        return;
    }

    uint8_t address = row == 0 ? 0x00 : 0x40;

    lcd_command(0x80 | (address + column));
}

void lcd1602_write(const char *text)
{
    if (text == NULL) {
        return;
    }

    while (*text != '\0') {
        lcd_data((uint8_t)*text++);
    }
}

void lcd1602_write_line(uint8_t row, const char *text)
{
    if (row >= LCD1602_ROWS) {
        return;
    }

    if (text == NULL) {
        text = "";
    }

    lcd1602_set_cursor(row, 0);

    size_t i = 0;

    for (; i < LCD1602_COLUMNS && text[i] != '\0'; i++) {
        lcd_data((uint8_t)text[i]);
    }

    for (; i < LCD1602_COLUMNS; i++) {
        lcd_data(' ');
    }
}
