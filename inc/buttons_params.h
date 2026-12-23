#pragma once

/**
 * @file
 * @brief       Buttons of the Teamagotchi board
 *
 * The Feather only has the user button. It is enough to play: press it to turn
 * right, press it twice to turn left. In menus, press it to select an entry and
 * hold it to confirm.
 *
 * To steer directly, connect more buttons between free pins and GND and add them
 * to @ref buttons_params, for example:
 *
 *     { .pin = GPIO_PIN(0, 7), .mode = GPIO_IN_PU, .key = SNAKE_KEY_UP },
 */

#include "board.h"
#include "periph/gpio.h"

#include "snake_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief A button that connects its pin to GND while it is pressed */
typedef struct {
    gpio_t pin;         /**< pin of the button */
    gpio_mode_t mode;   /**< mode of the pin, usually with pull-up */
    uint8_t key;        /**< key of the game, SNAKE_KEY_TURN for a single button */
} buttons_params_t;

/** @brief Configured buttons */
static const buttons_params_t buttons_params[] = {
    { .pin = BTN0_PIN, .mode = BTN0_MODE, .key = SNAKE_KEY_TURN },
};

#ifdef __cplusplus
}
#endif
