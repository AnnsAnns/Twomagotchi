#pragma once

/**
 * @defgroup    snake_ui Snake user interface
 * @brief       Shows a snake match on a 320x240 display with LVGL
 *
 * The display is connected with a slow bus: sending all pixels takes more than
 * 150 ms. Therefore nothing is ever redrawn as a whole. Each frame only updates
 * the small areas around the things that move, and there is no frame buffer.
 *
 * All functions except @ref snake_ui_key have to be called from the thread that
 * runs `lv_timer_handler()`, or before this thread starts.
 * @{
 *
 * @file
 * @brief       Snake user interface API
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Time between two frames in milliseconds */
#ifndef CONFIG_SNAKE_UI_FRAME_MS
#  define CONFIG_SNAKE_UI_FRAME_MS  (33U)
#endif

/** @brief Keys of the game */
typedef enum {
    SNAKE_KEY_UP,       /**< same order as @ref snake_dir_t */
    SNAKE_KEY_RIGHT,
    SNAKE_KEY_DOWN,
    SNAKE_KEY_LEFT,
    SNAKE_KEY_OK,       /**< confirm */
    SNAKE_KEY_BACK,     /**< leave the match and return to the title */
} snake_key_t;

/**
 * @brief   Take over the active LVGL screen and show the title
 *
 * The game is advanced and drawn by `lv_timer_handler()`, which has to be called
 * every @ref CONFIG_SNAKE_UI_FRAME_MS.
 */
void snake_ui_init(void);

/**
 * @brief   Press a key
 *
 * Can be called from any thread and from interrupts.
 *
 * @param[in] key       pressed key
 */
void snake_ui_key(snake_key_t key);

/**
 * @brief   Show a message in the speech bubble of the title and the lobby
 *
 * Does nothing during a match. Long messages are cut off after three lines.
 *
 * @param[in] text      message, will be copied
 */
void snake_ui_say(const char *text);

/**
 * @brief   Set the network address that is shown on the title
 *
 * @param[in] text      address, will be copied
 */
void snake_ui_set_address(const char *text);

/**
 * @brief   Check if the device should vibrate
 *
 * The player can feel the start of a match, each fruit, and a crash. Call this
 * function once per frame and switch the vibration motor accordingly.
 *
 * @return  true while the motor should run
 */
bool snake_ui_vibrates(void);

/**
 * @brief   Get the visible part of the current scene
 *
 * A new scene opens like a curtain. Until then, the last scene is visible on
 * both sides.
 *
 * @return  visible pixels to the left and to the right of the center
 */
unsigned snake_ui_visible(void);

#ifdef __cplusplus
}
#endif

/** @} */
