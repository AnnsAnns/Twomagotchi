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
#define HAZE        (28)        /**< pixels below the horizon that look pale */
#define CURVE_SHIFT (11)        /**< the meadow drops by x^2 / 2^CURVE_SHIFT */
#define DRIFT_MS    (180U)      /**< time to move a cloud by one pixel */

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
    { art_clover, 66, 112 }, { art_clover, 243, 108 },
    { &art_flower[0], 92, 112 }, { &art_flower[3], 228, 112 },
    { &art_flower[1], 14, 152 }, { &art_flower[2], 306, 156 },
};

static ui_actor_t _actors[ARRAY_SIZE(_drifting)];

void ui_meadow_frame(const ui_t *ui)
{
    for (unsigned i = 0; i < ARRAY_SIZE(_drifting); i++) {
        /* the things come back after they have left the display */
        int x = (ui->now / DRIFT_MS + _drifting[i].x) % (UI_WIDTH + 60);

        ui_actor_frame(ui, &_actors[i], _drifting[i].sprite, x - 30, _drifting[i].y, 0, false);
    }
}

/* colors of the meadow with a smooth edge at the horizon */
static void _draw_ground(lv_draw_ctx_t *ctx, int y)
{
    const art_palette_t *palettes = art_grass->palettes;
    const uint8_t *map = &art_grass->map[(y % ART_CELL) * ART_CELL / 2];
    lv_color_t *pixels = ui_row(ctx, y);

    for (int x = ctx->clip_area->x1; x <= ctx->clip_area->x2; x++) {
        int dx = x - UI_WIDTH / 2;
        /* distance to the horizon in 1/256 pixel */
        int depth = ((y + 1 - HORIZON) << 8) - (dx * dx >> (CURVE_SHIFT - 8));

        if (depth <= 0) {
            continue;
        }
        unsigned tile = (x / ART_CELL + y / ART_CELL) & 1;
        unsigned index = (x & 1) ? map[x % ART_CELL / 2] & 0xf : map[x % ART_CELL / 2] >> 4;
        lv_color_t color = palettes[tile].color[index];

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
        lv_color_fill(&ui_row(ctx, y)[clip->x1],
                      lv_color_mix(_sky_bottom, _sky_top, LV_MIN(y * 255 / HORIZON, 255)),
                      lv_area_get_width(clip));
    }
    for (unsigned i = 0; i < ARRAY_SIZE(_actors); i++) {
        ui_actor_draw(ctx, &_actors[i]);
    }
    for (int x = 18; x < UI_WIDTH; x += 57) {
        int dx = x - UI_WIDTH / 2;
        ui_sprite(ctx, art_grove, x, HORIZON + 3 + (dx * dx >> CURVE_SHIFT), 0, x & 2);
    }
    for (int y = LV_MAX(clip->y1, HORIZON); y <= clip->y2; y++) {
        _draw_ground(ctx, y);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(_standing); i++) {
        const thing_t *thing = &_standing[i];
        ui_sprite(ctx, thing->sprite, thing->x, thing->y, 0, thing->x & 1);
    }
}
