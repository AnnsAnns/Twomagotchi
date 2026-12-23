#pragma once

/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Internal interface between the scenes and the drawing functions
 */

#include <stdbool.h>
#include <stdint.h>

#include "lvgl/lvgl.h"

#include "art.h"
#include "snake_session.h"
#include "snake_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UI_WIDTH        (320)
#define UI_HEIGHT       (240)
#define UI_FIELD_X      ((UI_WIDTH - (int)SNAKE_GRID_W * ART_CELL) / 2)
#define UI_FIELD_Y      (UI_HEIGHT - UI_FIELD_X - (int)SNAKE_GRID_H * ART_CELL)
#define UI_LINE         (17)        /**< distance between two lines of text */
#define UI_TAG_H        (22)        /**< height of a tag with its tip */
#define UI_BANNER_Y     (7)         /**< upper border of a banner in the sky */
#define UI_BANNER_H     (27)        /**< height of a banner with its shadow */
#define UI_TEXT_MAX     (128U)      /**< size of the text in the speech bubble */

/** @brief Characters that switch the color of a text */
#define UI_PLAYER_CHAR(player)  ((char)((player) + 1))
#define UI_PLAIN_CHAR           '\x05'

/** @brief Color from 0xRRGGBB, to be used in expressions */
#define UI_RGB(c)       ((lv_color_t)ART_RGB(c))

/** @name Colors of the user interface
 * @{
 */
#define UI_INK          UI_RGB(0x6b4a2b)
#define UI_CREAM        UI_RGB(0xfff6dc)
#define UI_SHADE        UI_RGB(0x3f7a3a)
#define UI_WHITE        UI_RGB(0xffffff)
#define UI_YELLOW       UI_RGB(0xffd873)    /**< the own player, or a selected entry */
/** @} */

typedef struct ui_scene ui_scene_t;

/** @brief State of the user interface */
typedef struct {
    const ui_scene_t *scene;    /**< visible scene */
    uint32_t now;               /**< time of this frame in milliseconds */
    uint32_t since;             /**< time when the scene became visible */
    snake_session_t session;    /**< current match */
    bool played;                /**< there has been a match in this session */
    uint8_t reveal;             /**< visible half width of a new scene */
    uint16_t typed;             /**< visible characters in the speech bubble */
    char text[UI_TEXT_MAX];     /**< text in the speech bubble */
    char address[48];           /**< network address */
    uint32_t vibrate_since;     /**< time when the motor was switched on */
    uint16_t vibrate_ms;        /**< time until it stops */
} ui_t;

/** @brief A scene that fills the display */
struct ui_scene {
    void (*enter)(ui_t *ui);                        /**< scene becomes visible */
    void (*frame)(ui_t *ui);                        /**< mark areas that change */
    void (*draw)(ui_t *ui, lv_draw_ctx_t *ctx);     /**< draw a part of the scene */
    void (*key)(ui_t *ui, snake_key_t key);         /**< react to a key */
};

extern const ui_scene_t ui_title;   /**< title with the choice to host or to join */
extern const ui_scene_t ui_lobby;   /**< players come together */
extern const ui_scene_t ui_match;   /**< the game itself */
extern const ui_scene_t ui_result;  /**< the winner */

/** @brief Names of the players */
extern const char *const ui_names[SNAKE_PLAYERS_MAX];

/** @brief Colors for the names of the players */
extern const lv_color_t ui_colors[SNAKE_PLAYERS_MAX];

/** @brief Left border of a cell of the field */
static inline int ui_cell_x(uint8_t cell)
{
    return UI_FIELD_X + (cell % SNAKE_GRID_W) * ART_CELL;
}

/** @brief Upper border of a cell of the field */
static inline int ui_cell_y(uint8_t cell)
{
    return UI_FIELD_Y + (cell / SNAKE_GRID_W) * ART_CELL;
}

/** @brief One cell of the body of a snake */
typedef struct {
    const lv_color_t (*skin)[ART_CELL];     /**< pattern, NULL to draw the shadow */
    snake_dir_t from;                       /**< side towards the tail */
    snake_dir_t to;                         /**< side towards the head */
    int start;                              /**< tip of the tail, relative to the cell */
    int end;                                /**< end of the body, relative to the cell */
} ui_tube_t;

/**
 * @brief   Show another scene
 */
void ui_show(ui_t *ui, const ui_scene_t *scene);

/**
 * @brief   Let the device vibrate for some time
 */
void ui_vibrate(ui_t *ui, unsigned ms);

/**
 * @brief   Key function for scenes where OK goes on, only the host can do this
 */
void ui_key_proceed(ui_t *ui, snake_key_t key);

/**
 * @brief   Request to draw an area again
 */
void ui_dirty(const ui_t *ui, int x, int y, int w, int h);

/** @brief An empty area */
extern const lv_area_t ui_nowhere;

/**
 * @brief   Request to draw an area and the one of the last frame again
 *
 * @param[in]     ui        user interface
 * @param[in,out] last      area of the last frame, gets updated
 * @param[in]     area      area of this frame
 */
void ui_dirty_move(const ui_t *ui, lv_area_t *last, const lv_area_t *area);

/** @brief A sprite that moves or changes, as it looks in this frame */
typedef struct {
    const art_sprite_t *sprite;     /**< current picture, NULL if it is invisible */
    int16_t x;                      /**< position */
    int16_t y;                      /**< position */
    uint8_t variant;                /**< colors */
    bool mirror;                    /**< exchange left and right */
} ui_actor_t;

/**
 * @brief   Update an actor and request to draw it again if something has changed
 *
 * The draw function of a scene must not calculate anything that depends on the
 * time. It only uses what the frame function has stored in the actors.
 *
 * @param[in]     ui        user interface
 * @param[in,out] actor     actor of the last frame
 * @param[in]     sprite    new picture, NULL if it is invisible
 * @param[in]     x         new position
 * @param[in]     y         new position
 * @param[in]     variant   new colors
 * @param[in]     mirror    true to exchange left and right
 */
void ui_actor_frame(const ui_t *ui, ui_actor_t *actor, const art_sprite_t *sprite, int x, int y,
                    unsigned variant, bool mirror);

/**
 * @brief   Draw an actor
 */
void ui_actor_draw(lv_draw_ctx_t *ctx, const ui_actor_t *actor);

/**
 * @brief   Check if some rows of the display are drawn at the moment
 *
 * Most areas are small. This check saves the time to prepare what is far away.
 */
static inline bool ui_rows_visible(const lv_draw_ctx_t *ctx, int y, int h)
{
    return (y <= ctx->clip_area->y2) && (y + h > ctx->clip_area->y1);
}

/**
 * @brief   Get a row of the draw buffer, to be indexed with the x coordinate
 */
lv_color_t *ui_row(const lv_draw_ctx_t *ctx, int y);

/**
 * @brief   Draw a sprite
 */
void ui_sprite(lv_draw_ctx_t *ctx, const art_sprite_t *sprite, int x, int y,
               unsigned variant, bool mirror);

/**
 * @brief   Draw one cell of the body of a snake
 */
void ui_tube(lv_draw_ctx_t *ctx, int x, int y, const ui_tube_t *tube);

/**
 * @brief   Draw a box with round corners
 */
void ui_box(lv_draw_ctx_t *ctx, int x, int y, int w, int h, int radius,
            lv_color_t color, lv_opa_t opa);

/**
 * @brief   Draw a tag with a tip that points to a snake
 *
 * @param[in] ctx       drawing context
 * @param[in] x         center
 * @param[in] y         upper border
 * @param[in] w         width
 * @param[in] color     color of the background
 * @param[in] below     the tag is below the snake, so the tip points up
 */
void ui_tag(lv_draw_ctx_t *ctx, int x, int y, int w, lv_color_t color, bool below);

/**
 * @brief   Draw a banner in the sky, @p color is its border
 */
void ui_banner(lv_draw_ctx_t *ctx, const char *text, lv_color_t color);

/**
 * @brief   Draw at most @p count characters of a text
 */
void ui_text(lv_draw_ctx_t *ctx, int x, int y, lv_color_t color, const char *text,
             unsigned count);

/**
 * @brief   Draw a single line, @p x is its center
 */
void ui_text_center(lv_draw_ctx_t *ctx, int x, int y, lv_color_t color, const char *text);

/**
 * @brief   Draw the network address of this device in the sky
 */
void ui_address(const ui_t *ui, lv_draw_ctx_t *ctx, int y);

/**
 * @brief   Get the width of the first line of a text
 */
int ui_text_width(const char *text);

/**
 * @brief   Move the clouds behind the title and the lobby
 */
void ui_meadow_frame(const ui_t *ui);

/**
 * @brief   Draw sky, hills and meadow behind the title and the lobby
 */
void ui_meadow_draw(lv_draw_ctx_t *ctx);

/**
 * @brief   Animate a resting snake
 *
 * @param[in] ui        user interface
 * @param[in] player    number of the player
 * @param[in] x         center of the snake
 * @param[in] y         ground below the snake
 * @param[in] talks     move the mouth while the speech bubble types
 *
 * @return  height of the center of the head
 */
int ui_coil_frame(const ui_t *ui, unsigned player, int x, int y, bool talks);

/**
 * @brief   Draw a resting snake
 *
 * @param[in] ctx       drawing context
 * @param[in] player    number of the player
 * @param[in] x         center of the snake
 * @param[in] y         ground below the snake
 */
void ui_coil_draw(lv_draw_ctx_t *ctx, unsigned player, int x, int y);

/**
 * @brief   Mark the moving parts of a snake on the field
 */
void ui_snake_frame(const ui_t *ui, unsigned player);

/**
 * @brief   Forget the moving parts of all snakes
 */
void ui_snake_reset(void);

/**
 * @brief   Draw the body of a snake on the field, or only its shadow
 */
void ui_snake_body(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player, bool shadow);

/**
 * @brief   Draw the head of a snake on the field
 */
void ui_snake_head(lv_draw_ctx_t *ctx, unsigned player);

/** @brief Steps to the neighbor in each direction, see @ref snake_dir_t */
extern const int8_t ui_dir_x[4];
extern const int8_t ui_dir_y[4];    /**< @copydoc ui_dir_x */

/**
 * @brief   Get the center of a head on the field
 */
void ui_snake_position(const ui_t *ui, unsigned player, int *x, int *y);

/**
 * @brief   Play a short effect
 *
 * @param[in] ui        user interface
 * @param[in] pictures  ART_EFFECT_LEN pictures
 * @param[in] x         center
 * @param[in] y         center
 */
void ui_effect(const ui_t *ui, const art_sprite_t *pictures, int x, int y);

/**
 * @brief   Stop all effects
 */
void ui_effects_reset(void);

/**
 * @brief   Animate all effects
 */
void ui_effects_frame(const ui_t *ui);

/**
 * @brief   Draw all running effects of one kind
 *
 * @param[in] ctx       drawing context
 * @param[in] pictures  pictures of the effect
 */
void ui_effects_draw(lv_draw_ctx_t *ctx, const art_sprite_t *pictures);

/**
 * @brief   Begin to type a text into the speech bubble, use a printf format
 */
void ui_say(ui_t *ui, const char *format, ...);

/**
 * @brief   Animate the speech bubble
 */
void ui_bubble_frame(ui_t *ui);

/**
 * @brief   Draw the speech bubble of a player
 *
 * @param[in] ui        user interface
 * @param[in] ctx       drawing context
 * @param[in] player    player who talks
 * @param[in] hint      tells what the OK button does
 */
void ui_bubble_draw(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player, const char *hint);

#ifdef __cplusplus
}
#endif

/** @} */
