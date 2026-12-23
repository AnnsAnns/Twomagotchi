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
 * | Function                  | Host                       | Guest                       |
 * |---------------------------|----------------------------|-----------------------------|
 * | @ref snake_session_host   | offer a resource to join   | -                           |
 * | @ref snake_session_join   | `POST`: snake_join()       | offer the match, `POST`     |
 * | @ref snake_session_turn   | `PUT`: snake_turn()        | snake_turn(), `PUT` it      |
 * | @ref snake_session_update | step, `PUT` it to guests   | take over the latest match  |
 * | @ref snake_session_leave  | `DELETE`: forget the guest | `DELETE`                    |
 *
 * unicoap cannot observe resources yet. Therefore, each guest offers a resource
 * for the match, and the host sends the new state to all of them.
 *
 * The handlers of these resources run in the thread of unicoap. They only store
 * what they receive, @ref snake_session_update takes it over. A guest has to check
 * a match first, because the user interface relies on valid cells, lengths, kinds of
 * fruits and timers.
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
 * @brief   Check if @ref snake_session_proceed has an effect
 *
 * Only the host can go on, in the lobby and after a match. If only bots are left,
 * the host does not have to wait for the end of the match.
 *
 * @param[in] session   current session
 *
 * @return  true if this device can go on
 */
bool snake_session_can_proceed(const snake_session_t *session);

/**
 * @brief   Go on: start the match in the lobby, or return there after a match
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
 * This function never blocks.
 *
 * @param[in,out] session   current session
 * @param[in]     now       current time in milliseconds
 *
 * @retval  1               there is a new state of the match
 * @retval  0               nothing has changed
 * @return  negative errno if the session has ended, e.g. because the host is gone.
 *          This cannot happen with bots.
 */
int snake_session_update(snake_session_t *session, uint32_t now);

/**
 * @brief   Leave the match and tell the other devices
 *
 * @param[in,out] session   current session, needs a new start after this
 */
void snake_session_leave(snake_session_t *session);

#ifdef __cplusplus
}
#endif

/** @} */
