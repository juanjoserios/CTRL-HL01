#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LCD_RS GPIO_NUM_5
#define LCD_EN GPIO_NUM_6
#define LCD_D4 GPIO_NUM_7
#define LCD_D5 GPIO_NUM_10
#define LCD_D6 GPIO_NUM_11
#define LCD_D7 GPIO_NUM_12

#define BUTTON_SET  GPIO_NUM_15
#define BUTTON_UP   GPIO_NUM_16
#define BUTTON_DOWN GPIO_NUM_17

#define RELAY_GPIO GPIO_NUM_4
#define LED_DOWN_GPIO GPIO_NUM_18

#define DEBOUNCE_MS 35
#define LCD_COLUMNS 16

// El Keyes SRly se prueba suponiendo activación HIGH.
#define RELAY_ON_LEVEL  1
#define RELAY_OFF_LEVEL 0

static const char *TAG = "CTRL_RELAY_TEST";

typedef struct {
    gpio_num_t pin;
    const char *name;
    int stable_level;
    int last_raw_level;
    TickType_t last_change;
} button_t;

static bool relay_on = false;

static void relay_set(bool enabled)
{
    int level = enabled ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL;

    ESP_ERROR_CHECK(gpio_set_level(RELAY_GPIO, level));

    if (relay_on != enabled) {
        relay_on = enabled;

        ESP_LOGI(
            TAG,
            "RELAY: %s",
            relay_on ? "ON" : "OFF"
        );
    }
}

static void led_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << LED_DOWN_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));
    ESP_ERROR_CHECK(gpio_set_level(LED_DOWN_GPIO, 0));
}

static void relay_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << RELAY_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));

    // Estado seguro inicial.
    relay_set(false);
}

static void lcd_write_nibble(uint8_t nibble)
{
    gpio_set_level(LCD_D4, (nibble >> 0) & 1);
    gpio_set_level(LCD_D5, (nibble >> 1) & 1);
    gpio_set_level(LCD_D6, (nibble >> 2) & 1);
    gpio_set_level(LCD_D7, (nibble >> 3) & 1);

    gpio_set_level(LCD_EN, 1);
    esp_rom_delay_us(2);
    gpio_set_level(LCD_EN, 0);

    esp_rom_delay_us(50);
}

static void lcd_write_byte(bool rs, uint8_t value)
{
    gpio_set_level(LCD_RS, rs ? 1 : 0);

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

static void lcd_set_cursor(uint8_t row, uint8_t column)
{
    uint8_t address = row == 0 ? 0x00 : 0x40;
    lcd_command(0x80 | (address + column));
}

static void lcd_print_line(uint8_t row, const char *text)
{
    lcd_set_cursor(row, 0);

    size_t i = 0;

    for (; i < LCD_COLUMNS && text[i] != '\0'; i++) {
        lcd_data((uint8_t)text[i]);
    }

    for (; i < LCD_COLUMNS; i++) {
        lcd_data(' ');
    }
}

static void lcd_init(void)
{
    gpio_set_level(LCD_RS, 0);
    gpio_set_level(LCD_EN, 0);

    vTaskDelay(pdMS_TO_TICKS(50));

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
}

static void init_lcd_gpio(void)
{
    const uint64_t mask =
        (1ULL << LCD_RS) |
        (1ULL << LCD_EN) |
        (1ULL << LCD_D4) |
        (1ULL << LCD_D5) |
        (1ULL << LCD_D6) |
        (1ULL << LCD_D7);

    gpio_config_t config = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));
}

static void init_buttons(button_t *buttons, size_t count)
{
    uint64_t mask = 0;

    for (size_t i = 0; i < count; i++) {
        mask |= (1ULL << buttons[i].pin);
    }

    gpio_config_t config = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&config));

    for (size_t i = 0; i < count; i++) {
        int level = gpio_get_level(buttons[i].pin);

        buttons[i].stable_level = level;
        buttons[i].last_raw_level = level;
        buttons[i].last_change = xTaskGetTickCount();
    }
}

static void show_idle_screen(void)
{
    lcd_print_line(0, "CTRL THERMOSTAT");
    lcd_print_line(1, "SYSTEM READY");
}

static void show_button(const char *name)
{
    if (name[0] == 'S') {
        lcd_print_line(0, "SET: RELAY ON");
        lcd_print_line(1, "HOLD TO RUN");
    } else {
        char line[LCD_COLUMNS + 1];

        snprintf(line, sizeof(line), "PULSADOR: %s", name);
        lcd_print_line(0, line);
        lcd_print_line(1, "PRESIONADO");
    }
}

void app_main(void)
{
    button_t buttons[] = {
        { .pin = BUTTON_SET,  .name = "SET" },
        { .pin = BUTTON_UP,   .name = "UP" },
        { .pin = BUTTON_DOWN, .name = "DOWN" }
    };

    const size_t button_count =
        sizeof(buttons) / sizeof(buttons[0]);

    ESP_LOGI(TAG, "Starting CTRL Thermostat hardware test");

    // El relé se inicializa apagado.
    relay_init();
    led_init();

    init_lcd_gpio();
    lcd_init();

    init_buttons(buttons, button_count);

    show_idle_screen();

    // Se requiere que SET esté liberado al arrancar.
    // Si se inicia presionado, no activará el relé hasta
    // que se libere y se vuelva a presionar.
    bool relay_armed = (buttons[0].stable_level == 1);

    ESP_LOGI(TAG, "LCD and buttons initialized");
    ESP_LOGI(TAG, "Hold SET to activate the relay");

    bool message_active = false;

    while (true) {
        TickType_t now = xTaskGetTickCount();
        bool any_pressed = false;

        for (size_t i = 0; i < button_count; i++) {
            int raw = gpio_get_level(buttons[i].pin);

            if (raw != buttons[i].last_raw_level) {
                buttons[i].last_raw_level = raw;
                buttons[i].last_change = now;
            }

            TickType_t elapsed = now - buttons[i].last_change;

            if (raw != buttons[i].stable_level &&
                elapsed >= pdMS_TO_TICKS(DEBOUNCE_MS)) {

                buttons[i].stable_level = raw;

                if (raw == 0) {
                    ESP_LOGI(TAG, "%s PRESIONADO", buttons[i].name);
                    show_button(buttons[i].name);
                    message_active = true;
                } else {
                    ESP_LOGI(TAG, "%s LIBERADO", buttons[i].name);
                }
            }

            if (buttons[i].stable_level == 0) {
                any_pressed = true;
            }
        }

        // LED GPIO18: acompaña el estado del pulsador DOWN.
        bool down_pressed = (buttons[2].stable_level == 0);
        ESP_ERROR_CHECK(
            gpio_set_level(LED_DOWN_GPIO, down_pressed ? 1 : 0)
        );

        // SET controla directamente el relé mientras permanece presionado.
        bool set_pressed = (buttons[0].stable_level == 0);

        if (!set_pressed) {
            relay_set(false);
            relay_armed = true;
        } else if (relay_armed) {
            relay_set(true);
        }

        if (!any_pressed && message_active) {
            show_idle_screen();
            message_active = false;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
