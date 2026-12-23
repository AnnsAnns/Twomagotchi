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

#define UI_WIDTH        (320)       /**< width of the display */
#define UI_HEIGHT       (240)       /**< height of the display */
/** @brief Left border of the field, the hedge has the same width on three sides */
#define UI_FIELD_X      ((UI_WIDTH - (int)SNAKE_GRID_W * ART_CELL) / 2)
/** @brief Upper border of the field */
#define UI_FIELD_Y      (UI_HEIGHT - UI_FIELD_X - (int)SNAKE_GRID_H * ART_CELL)
#define UI_LINE         (17)        /**< distance between two lines of text */
#define UI_TAG_H        (22)        /**< height of a tag with its tip */
#define UI_BANNER_Y     (7)         /**< upper border of a banner in the sky */
#define UI_BANNER_H     (27)        /**< height of a banner with its shadow */
#define UI_TEXT_MAX     (128U)      /**< size of the text in the speech bubble */

/** @brief Character that switches to the color of a player within a text */
#define UI_PLAYER_CHAR(player)  ((char)((player) + 1))
/** @brief Character that switches back to the normal color of a text */
#define UI_PLAIN_CHAR           '\x05'

/** @name Colors of the user interface
 * @{
 */
#define UI_INK          lv_color_hex(0x6b4a2b)      /**< text */
#define UI_CREAM        lv_color_hex(0xfff6dc)      /**< background of text */
#define UI_SHADE        lv_color_hex(0x3f7a3a)      /**< shadow on the meadow */
#define UI_WHITE        lv_color_hex(0xffffff)      /**< text on dark colors */
#define UI_YELLOW       lv_color_hex(0xffd873)      /**< own player, or what is selected */
/** @} */

/** @brief Forward declaration of a scene, see @ref ui_scene */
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
 *
 * It opens from the center of the display. The caller must not mark anything of the
 * old scene afterwards.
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
 *
 * @param[in] ui        user interface
 * @param[in] x         left border
 * @param[in] y         upper border
 * @param[in] w         width
 * @param[in] h         height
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

/** @brief A sprite that moves or changes, see @ref ui_sprite for its members */
typedef struct {
    const art_sprite_t *sprite;     /**< picture in this frame, NULL if it is invisible */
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
 * @param[in,out] actor     actor as in the last frame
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
 *
 * @param[in] ctx       drawing context
 * @param[in] y         first row
 * @param[in] h         number of rows
 *
 * @return  true if at least one of the rows belongs to the current area
 */
static inline bool ui_rows_visible(const lv_draw_ctx_t *ctx, int y, int h)
{
    return (y <= ctx->clip_area->y2) && (y + h > ctx->clip_area->y1);
}

/**
 * @brief   Get a row of the draw buffer
 *
 * @param[in] ctx       drawing context
 * @param[in] y         row of the display, inside of the current area
 *
 * @return  pointer to be indexed with the x coordinate, inside of the current area
 */
lv_color_t *ui_row(const lv_draw_ctx_t *ctx, int y);

/**
 * @brief   Draw a sprite
 *
 * @param[in] ctx       drawing context
 * @param[in] sprite    the sprite
 * @param[in] x         position of the pixel @ref art_sprite_t::x
 * @param[in] y         position of the pixel @ref art_sprite_t::y
 * @param[in] variant   number of the palette, for example the player
 * @param[in] mirror    true to exchange left and right
 */
void ui_sprite(lv_draw_ctx_t *ctx, const art_sprite_t *sprite, int x, int y,
               unsigned variant, bool mirror);

/**
 * @brief   Draw one cell of the body of a snake
 *
 * @param[in] ctx       drawing context
 * @param[in] x         left border of the cell
 * @param[in] y         upper border of the cell
 * @param[in] tube      how the body goes through the cell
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
 * @brief   Draw a text that can have several lines and colors
 *
 * @param[in] ctx       drawing context
 * @param[in] x         left border
 * @param[in] y         upper border
 * @param[in] color     color, see also @ref UI_PLAYER_CHAR
 * @param[in] text      text in Latin-1
 * @param[in] count     draw at most this number of characters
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
 * @brief   Get the width of the first line of a text in pixels
 */
int ui_text_width(const char *text);

/**
 * @brief   Move the clouds and the butterfly of the meadow
 */
void ui_meadow_frame(const ui_t *ui);

/**
 * @brief   Draw the sky and the meadow, the background of all scenes but the match
 */
void ui_meadow_draw(lv_draw_ctx_t *ctx);

/**
 * @brief   Draw the butterfly, it flies in front of everything but the speech bubble
 */
void ui_butterfly_draw(lv_draw_ctx_t *ctx);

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

/**
 * @brief   Get the center of a head on the field
 *
 * @param[in]  ui       user interface
 * @param[in]  player   number of the player
 * @param[out] x        horizontal position in this frame
 * @param[out] y        vertical position in this frame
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
 * @brief   Begin to type a text into the speech bubble
 *
 * Long lines are wrapped. What does not fit into the bubble is replaced by "...".
 *
 * @param[in] ui        user interface
 * @param[in] format    printf-style format string, the text has to be in Latin-1
 */
__attribute__((format(printf, 2, 3)))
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
