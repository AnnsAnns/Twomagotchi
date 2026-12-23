/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Sky, hills and meadow behind the title and the lobby
 *
 * The world is slightly round, as if it was painted on a big rolling log.
 *
 * @}
 */

#include "container.h"

#include "ui.h"

#define HORIZON     (94)        /**< highest point of the meadow */
#define HAZE        (16)        /**< pixels below the horizon that look pale */
#define CURVE_SHIFT (11)        /**< the meadow drops by x^2 / 2^CURVE_SHIFT */
#define DRIFT_MS    (180U)      /**< time to move a cloud by one pixel */
#define FLY_MS      (60U)       /**< time for one degree of the way of the butterfly */
#define FLAP_MS     (100U)      /**< time between two movements of its wings */

static const lv_color_t _sky_top = ART_RGB(0x74c4f5);
static const lv_color_t _sky_bottom = ART_RGB(0xe6f8fd);
static const lv_color_t _haze = ART_RGB(0xb9e58f);

typedef struct {
    const art_sprite_t *sprite;
    int16_t x;
    int16_t y;
} thing_t;

/** Things that drift through the sky */
static const thing_t _drifting[] = {
    { art_cloud, 90, 24 }, { art_cloud, 287, 46 }, { art_balloon, 345, 62 },
};

/** Things that stand on the meadow, from back to front */
static const thing_t _standing[] = {
    { art_tree, 14, 114 }, { art_tree, 307, 114 },
    { art_clover, 146, 163 }, { art_clover, 243, 108 },
    { &art_flower[0], 94, 112 }, { &art_flower[3], 228, 112 },
    { &art_flower[1], 14, 152 }, { &art_flower[2], 306, 156 },
};

/** Trees at the horizon */
static const int16_t _groves[] = { 38, 62, 119, 186, 208, 252, 281 };

static ui_actor_t _actors[ARRAY_SIZE(_drifting)];
static ui_actor_t _butterfly;

/* the butterfly flutters along the horizon, above the text of the menu */
static void _frame_butterfly(const ui_t *ui)
{
    int time = ui->now / FLY_MS;
    int turn = time % 360;
    int x = 120 * lv_trigo_sin(turn) + 24 * lv_trigo_sin(5 * time % 360);
    int y = 10 * lv_trigo_sin(2 * turn) + 4 * lv_trigo_sin(11 * time % 360);

    ui_actor_frame(ui, &_butterfly, &art_butterfly[(ui->now / FLAP_MS) & 1],
                   UI_WIDTH / 2 + x / LV_TRIGO_SIN_MAX, HORIZON - 2 + y / LV_TRIGO_SIN_MAX, 0,
                   (turn > 90) && (turn < 270));
}

void ui_meadow_frame(const ui_t *ui)
{
    for (unsigned i = 0; i < ARRAY_SIZE(_drifting); i++) {
        /* the things come back after they have left the display */
        int x = (ui->now / DRIFT_MS + _drifting[i].x) % (UI_WIDTH + 60);

        ui_actor_frame(ui, &_actors[i], _drifting[i].sprite, x - 30, _drifting[i].y, 0, false);
    }
    _frame_butterfly(ui);
}

/* two colors per row hide the steps between the few blue tones of the display */
static void _draw_sky(lv_draw_ctx_t *ctx, int y)
{
    int mix = y * 255 / HORIZON;
    lv_color_t colors[] = {
        lv_color_mix(_sky_bottom, _sky_top, LV_MIN(mix, 255)),
        lv_color_mix(_sky_bottom, _sky_top, LV_MIN(mix + 9, 255)),
    };
    lv_color_t *pixels = ui_row(ctx, y);

    for (int x = ctx->clip_area->x1; x <= ctx->clip_area->x2; x++) {
        pixels[x] = colors[(x + y) & 1];
    }
}

/* colors of the meadow with a smooth edge at the horizon */
static void _draw_ground(lv_draw_ctx_t *ctx, int y)
{
    /* the pattern gets flat towards the horizon, as if the world were a drum */
    int row = y - HORIZON;
    row += 96 * row / (row + 32);
    const art_palette_t *palettes = art_grass->palettes;
    const uint8_t *map = &art_grass->map[(row % ART_CELL) * ART_CELL / 2];
    lv_color_t *pixels = ui_row(ctx, y);

    for (int x = ctx->clip_area->x1; x <= ctx->clip_area->x2; x++) {
        int dx = x - UI_WIDTH / 2;
        /* distance to the horizon in 1/256 pixel */
        int depth = ((y + 1 - HORIZON) << 8) - (dx * dx >> (CURVE_SHIFT - 8));

        if (depth <= 0) {
            continue;
        }
        unsigned tile = (x / ART_CELL + row / ART_CELL) & 1;
        lv_color_t color = palettes[tile].color[art_index(map, x % ART_CELL)];

        if (depth < (HAZE << 8)) {
            color = lv_color_mix(color, _haze, depth / HAZE);
        }
        pixels[x] = (depth < 256) ? lv_color_mix(color, pixels[x], depth) : color;
    }
}

void ui_meadow_draw(lv_draw_ctx_t *ctx)
{
    const lv_area_t *clip = ctx->clip_area;

    for (int y = clip->y1; y <= LV_MIN(clip->y2, HORIZON + 16); y++) {
        _draw_sky(ctx, y);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(_actors); i++) {
        ui_actor_draw(ctx, &_actors[i]);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(_groves); i++) {
        int dx = _groves[i] - UI_WIDTH / 2;
        int y = HORIZON + 1 + (dx * dx >> CURVE_SHIFT) + i * 5 % 7;
        ui_sprite(ctx, art_grove, _groves[i], y, 0, i & 1);
    }
    for (int y = LV_MAX(clip->y1, HORIZON); y <= clip->y2; y++) {
        _draw_ground(ctx, y);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(_standing); i++) {
        const thing_t *thing = &_standing[i];
        ui_sprite(ctx, thing->sprite, thing->x, thing->y, 0, false);
    }
}

void ui_butterfly_draw(lv_draw_ctx_t *ctx)
{
    ui_actor_draw(ctx, &_butterfly);
}
