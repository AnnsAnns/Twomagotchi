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

#ifndef ILI9341_PARAM_SPI
#define ILI9341_PARAM_SPI           SPI_DEV(0)
#endif
#ifndef ILI9341_PARAM_SPI_CLK
#define ILI9341_PARAM_SPI_CLK       SPI_CLK_10MHZ
#endif
#ifndef ILI9341_PARAM_CS
#define ILI9341_PARAM_CS            GPIO_PIN(0, 27)    /* Feather D10 */
#endif
#ifndef ILI9341_PARAM_DCX
#define ILI9341_PARAM_DCX           GPIO_PIN(0, 6)     /* Feather D11 */
#endif
#ifndef ILI9341_PARAM_RST
#define ILI9341_PARAM_RST           GPIO_UNDEF
#endif
#ifndef ILI9341_PARAM_SPI_MODE
#define ILI9341_PARAM_SPI_MODE      SPI_MODE_0
#endif
#ifndef ILI9341_PARAM_RGB
#define ILI9341_PARAM_RGB           0
#endif
#ifndef ILI9341_PARAM_INVERTED
#define ILI9341_PARAM_INVERTED      0
#endif
#ifndef ILI9341_PARAM_NUM_LINES
#define ILI9341_PARAM_NUM_LINES     320U
#endif
#ifndef ILI9341_PARAM_RGB_CHANNELS
#define ILI9341_PARAM_RGB_CHANNELS  240U
#endif
#ifndef ILI9341_PARAM_ROTATION
#define ILI9341_PARAM_ROTATION      ILI9341_ROTATION_HORZ
#endif
#ifndef ILI9341_PARAM_OFFSET_X
#define ILI9341_PARAM_OFFSET_X      0
#endif
#ifndef ILI9341_PARAM_OFFSET_Y
#define ILI9341_PARAM_OFFSET_Y      0
#endif

/** @brief Default ILI9341 parameters */
#ifndef ILI9341_PARAMS
#define ILI9341_PARAMS                                              \
    {                                                               \
        .spi = ILI9341_PARAM_SPI,                                   \
        .spi_clk = ILI9341_PARAM_SPI_CLK,                           \
        .spi_mode = ILI9341_PARAM_SPI_MODE,                         \
        .cs_pin = ILI9341_PARAM_CS,                                 \
        .dcx_pin = ILI9341_PARAM_DCX,                               \
        .rst_pin = ILI9341_PARAM_RST,                               \
        .rgb = ILI9341_PARAM_RGB,                                   \
        .inverted = ILI9341_PARAM_INVERTED,                         \
        .lines = ILI9341_PARAM_NUM_LINES,                           \
        .rgb_channels = ILI9341_PARAM_RGB_CHANNELS,                 \
        .rotation = ILI9341_PARAM_ROTATION,                         \
        .offset_x = ILI9341_PARAM_OFFSET_X,                         \
        .offset_y = ILI9341_PARAM_OFFSET_Y,                         \
    }
#endif

/** @brief Configured ILI9341 displays */
static const lcd_params_t ili9341_params[] = {
    ILI9341_PARAMS,
};

#ifndef ILI9341_PARAM_SCREEN_IDS
#define ILI9341_PARAM_SCREEN_IDS    0
#endif

/** @brief Screen identifiers */
static const uint8_t ili9341_screen_ids[] = {
    ILI9341_PARAM_SCREEN_IDS,
};

/** @brief Number of configured displays */
#define ILI9341_NUMOF               ARRAY_SIZE(ili9341_params)

/** @brief Number of screens the display is attached to */
#define ILI9341_SCREEN_NUMOF        ARRAY_SIZE(ili9341_screen_ids)

#ifdef __cplusplus
}
#endif
