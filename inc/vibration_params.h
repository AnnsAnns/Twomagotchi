#pragma once

/**
 * @file
 * @brief       Vibration motor of the Teamagotchi board
 *
 * A transistor switches the motor. Its pin also controls the red LED of the
 * Feather, so LED0 has to stay off while the motor is not in use.
 */

#include "periph/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Feather pin D13, runs the motor while it is high */
#define VIBRATION_PIN   GPIO_PIN(1, 9)

#ifdef __cplusplus
}
#endif
