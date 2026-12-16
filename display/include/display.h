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
 * @brief   Show @p text in the center of the display
 *
 * Safe to call from other threads; the label is updated on the display thread.
 *
 * @param[in] text  Null-terminated status text to display
 */
void display_set_status(const char *text);

#ifdef __cplusplus
}
#endif
