#pragma once

/**
 * @defgroup    display Display thread
 * @brief       Runs the snake game with the display and the buttons of the board
 * @{
 *
 * @file
 * @brief       Display thread API
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Show the title of the snake game and start the display thread
 *
 * Does nothing if LVGL did not find a display during auto-initialization.
 */
void display_start(void);

/**
 * @brief   Show @p text in the speech bubble of the title and the lobby
 *
 * Can be called from any thread. The text is not visible during a match.
 *
 * @param[in] text  Null-terminated status text to display
 */
void display_set_status(const char *text);

/**
 * @brief   Format and show a text like @ref display_set_status
 *
 * Formats directly into the internal status buffer, so callers do not need a
 * stack buffer.
 *
 * @param[in] fmt   printf-style format string
 */
__attribute__((format(printf, 1, 2)))
void display_set_statusf(const char *fmt, ...);

#ifdef __cplusplus
}
#endif

/** @} */
