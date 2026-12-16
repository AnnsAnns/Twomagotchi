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

/**
 * @brief   Format and show status text in the center of the display
 *
 * Safe to call from other threads; formats directly into the internal status
 * buffer so callers do not need a stack buffer.
 *
 * @param[in] fmt   printf-style format string
 */
void display_set_statusf(const char *fmt, ...);

#ifdef __cplusplus
}
#endif
