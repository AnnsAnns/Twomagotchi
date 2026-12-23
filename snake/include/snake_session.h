#pragma once

/**
 * @defgroup    snake_session Snake session
 * @ingroup     snake
 * @brief       Takes part in a match, either as host or as guest
 *
 * This is the only part of the game that has to know about the network. The
 * user interface just calls this API and draws @ref snake_session_t::match.
 *
 * There is no network yet: the host runs on this device in both roles, and bots
 * take the places of all other players. The functions map to CoAP as follows:
 *
 * | Function                  | Host                    | Guest               |
 * |---------------------------|-------------------------|---------------------|
 * | @ref snake_session_host   | offer the resources     | -                   |
 * | @ref snake_session_join   | `POST`: snake_join()    | find host, `POST`   |
 * | @ref snake_session_turn   | `PUT`: snake_turn()     | `PUT` the direction |
 * | @ref snake_session_update | step, notify the guests | take over the match |
 * @{
 *
 * @file
 * @brief       Snake session API
 */

#include <stdbool.h>
#include <stdint.h>

#include "snake.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief A match as seen by this device */
typedef struct {
    snake_match_t match;    /**< latest state of the match */
    uint32_t updated;       /**< time of the latest state in milliseconds */
    uint8_t me;             /**< number of the player on this device */
    bool host;              /**< this device decides when the match starts */
} snake_session_t;

/**
 * @brief   Open a lobby that others can join
 *
 * @param[out] session  session to initialize
 * @param[in]  now      current time in milliseconds
 */
void snake_session_host(snake_session_t *session, uint32_t now);

/**
 * @brief   Join the lobby of another device
 *
 * @param[out] session  session to initialize
 * @param[in]  now      current time in milliseconds
 */
void snake_session_join(snake_session_t *session, uint32_t now);

/**
 * @brief   Go on: start the match in the lobby, or return there after a match
 *
 * Only the host can do this. The call has no effect for guests.
 *
 * @param[in,out] session   current session
 * @param[in]     now       current time in milliseconds
 */
void snake_session_proceed(snake_session_t *session, uint32_t now);

/**
 * @brief   Steer the snake of this device
 *
 * @param[in,out] session   current session
 * @param[in]     dir       new direction
 */
void snake_session_turn(snake_session_t *session, snake_dir_t dir);

/**
 * @brief   Bring the match up to date
 *
 * @param[in,out] session   current session
 * @param[in]     now       current time in milliseconds
 *
 * @return  true if there is a new state of the match
 */
bool snake_session_update(snake_session_t *session, uint32_t now);

#ifdef __cplusplus
}
#endif

/** @} */
