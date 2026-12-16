#pragma once

/**
 * @file
 * @brief       ILI9341 wiring for the Teamagotchi board
 *
 * The display is connected to the Feather nRF52840 Sense as follows:
 *
 * | ILI9341 | Feather pin | nRF52840 pin |
 * |---------|-------------|--------------|
 * | CS      | D10         | P0.27        |
 * | DC/RS   | D11         | P0.06        |
 * | SCK     | SCK         | P0.14        |
 * | MOSI    | MOSI        | P0.13        |
 * | RST     | not wired   | -            |
 *
 * SPI_DEV(0) uses SCK = P0.14, MOSI = P0.13 and MISO = P0.15 on this board.
 * The panel is used in landscape orientation (320 x 240).
 */

#include "board.h"
#include "lcd.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Configured ILI9341 displays */
static const lcd_params_t ili9341_params[] = {
    {
        .spi = SPI_DEV(0),
        .spi_clk = SPI_CLK_10MHZ,
        .spi_mode = SPI_MODE_0,
        .cs_pin = GPIO_PIN(0, 27),      /* Feather D10 */
        .dcx_pin = GPIO_PIN(0, 6),      /* Feather D11 */
        .rst_pin = GPIO_UNDEF,
        .rgb = 0,
        .inverted = 0,
        .lines = 320U,
        .rgb_channels = 240U,
        .rotation = ILI9341_ROTATION_HORZ,
        .offset_x = 0,
        .offset_y = 0,
    },
};

/** @brief Screen identifiers */
static const uint8_t ili9341_screen_ids[] = { 0 };

/** @brief Number of configured displays */
#define ILI9341_NUMOF               ARRAY_SIZE(ili9341_params)

/** @brief Number of screens the display is attached to */
#define ILI9341_SCREEN_NUMOF        ARRAY_SIZE(ili9341_screen_ids)

#ifdef __cplusplus
}
#endif
