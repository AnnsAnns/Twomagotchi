#pragma once

/**
 * @file
 * @brief       Buttons of the Teamagotchi board
 *
 * | Button | Feather pin | nRF52840 pin |
 * |--------|-------------|--------------|
 * | OK     | A1          | P0.05        |
 * | Right  | A2          | P0.30        |
 * | Up     | A3          | P0.28        |
 * | Down   | A4          | P0.02        |
 * | Left   | A5          | P0.03        |
 *
 * The board has a pull-up resistor and a low-pass filter for each button. Do not
 * enable the internal pull-up resistors: together with the filter, they would
 * raise the voltage of a pressed button too much.
 */

#include "periph/gpio.h"

#include "snake_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief A button that connects its pin to GND while it is pressed */
typedef struct {
    gpio_t pin;         /**< pin of the button */
    gpio_mode_t mode;   /**< mode of the pin */
    uint8_t key;        /**< key of the game */
} buttons_params_t;

/** @brief Configured buttons */
static const buttons_params_t buttons_params[] = {
    { .pin = GPIO_PIN(0, 5), .mode = GPIO_IN, .key = SNAKE_KEY_OK },
    { .pin = GPIO_PIN(0, 30), .mode = GPIO_IN, .key = SNAKE_KEY_RIGHT },
    { .pin = GPIO_PIN(0, 28), .mode = GPIO_IN, .key = SNAKE_KEY_UP },
    { .pin = GPIO_PIN(0, 2), .mode = GPIO_IN, .key = SNAKE_KEY_DOWN },
    { .pin = GPIO_PIN(0, 3), .mode = GPIO_IN, .key = SNAKE_KEY_LEFT },
};

#ifdef __cplusplus
}
#endif
