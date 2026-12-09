#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Initialize the LVGL screen and start the display thread
 *
 * Does nothing if LVGL did not find a display during auto-initialization.
 */
void display_start(void);

/**
 * @brief   Show "Pinged." in the center of the display
 */
void display_show_pinged(void);

#ifdef __cplusplus
}
#endif
