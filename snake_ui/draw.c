/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Drawing functions
 *
 * LVGL asks for small parts of the display. All functions only touch pixels
 * inside of the clip area of the current part.
 *
 * @}
 */

#include <limits.h>
#include <stdlib.h>

#include "macros/utils.h"

#include "ui.h"

#define TUBE_HALF       (52)    /**< half width of a body in 1/8 pixel */
#define SHADOW_OPA      (100)   /**< opacity of the shadow below a body */

/** Half width of a body in 1/8 pixel at the tip of the tail */
static const uint8_t _taper[] = { 14, 23, 28, 32, 35, 38, 41, 43, 45, 47, 49, 51 };

const lv_color_t ui_colors[SNAKE_PLAYERS_MAX] = {
    ART_RGB(0xd9483a), ART_RGB(0x2f7fd0), ART_RGB(0xc07408), ART_RGB(0x8a55c4),
};

/* row of the draw buffer, shifted so that it can be indexed by the column */
static lv_color_t *_row(const lv_draw_ctx_t *ctx, int y)
{
    return (lv_color_t *)ctx->buf - ctx->buf_area->x1
         + (y - ctx->buf_area->y1) * lv_area_get_width(ctx->buf_area);
}

static inline void _blend(lv_color_t *pixel, lv_color_t color, lv_opa_t opa)
{
    if (opa == LV_OPA_COVER) {
        *pixel = color;
    }
    else if (opa != LV_OPA_TRANSP) {
        *pixel = lv_color_mix(color, *pixel, opa);
    }
}

static bool _clip(const lv_draw_ctx_t *ctx, lv_area_t *area, int x, int y, int w, int h)
{
    /* called too often to use _lv_area_intersect() */
    area->x1 = MAX(x, ctx->clip_area->x1);
    area->y1 = MAX(y, ctx->clip_area->y1);
    area->x2 = MIN(x + w - 1, ctx->clip_area->x2);
    area->y2 = MIN(y + h - 1, ctx->clip_area->y2);
    return (area->x1 <= area->x2) && (area->y1 <= area->y2);
}

void ui_sprite(lv_draw_ctx_t *ctx, const art_sprite_t *sprite, int x, int y,
               unsigned variant, bool mirror)
{
    const art_palette_t *palette = &sprite->palettes[variant];
    unsigned pitch = (sprite->width + 1) / 2;
    int step = mirror ? -1 : 1;
    lv_area_t area;

    x -= mirror ? sprite->width - 1 - sprite->x : sprite->x;
    y -= sprite->y;
    if (!_clip(ctx, &area, x, y, sprite->width, sprite->height)) {
        return;
    }
    const uint8_t *map = &sprite->map[(area.y1 - y) * pitch];
    unsigned first = mirror ? x + sprite->width - 1 - area.x1 : area.x1 - x;

    for (int row = area.y1; row <= area.y2; row++, map += pitch) {
        lv_color_t *pixels = _row(ctx, row);
        unsigned i = first;

        for (int col = area.x1; col <= area.x2; col++, i += step) {
            unsigned index = (i & 1) ? map[i / 2] & 0xf : map[i / 2] >> 4;
            _blend(&pixels[col], palette->color[index], palette->opa[index]);
        }
    }
}

void ui_tube(lv_draw_ctx_t *ctx, int x, int y, const ui_tube_t *tube)
{
    const lv_color_t shadow = ART_RGB(0x2c6a2f);
    bool vertical = !(tube->from & 1);
    bool bend = (tube->from ^ tube->to) & 1;
    /* The curve in art_bend goes from the top to the left, others are mirrored.
     * Straight parts begin at the top or at the left. */
    bool flip_x = (tube->from == SNAKE_RIGHT) || (bend && (tube->to == SNAKE_RIGHT));
    bool flip_y = (tube->from == SNAKE_DOWN) || (bend && (tube->to == SNAKE_DOWN));
    uint8_t half[ART_CELL];     /* half width at each position along the body */
    lv_area_t area;

    if (!_clip(ctx, &area, x, y, ART_CELL, ART_CELL)) {
        return;
    }
    for (int i = 0; i < ART_CELL; i++) {
        int tip = i - tube->start;

        half[i] = ((tip < 0) || (i >= tube->end)) ? 0
                : (tip < (int)ARRAY_SIZE(_taper)) ? _taper[tip] : TUBE_HALF;
    }
    for (int row = area.y1; row <= area.y2; row++) {
        lv_color_t *pixels = _row(ctx, row);
        int cy = flip_y ? y + ART_CELL - 1 - row : row - y;

        for (int col = area.x1; col <= area.x2; col++) {
            int cx = flip_x ? x + ART_CELL - 1 - col : col - x;
            int along = vertical ? cy : cx;
            int across = (vertical ? cx : cy) * 8 + 4;

            if (bend) {
                across = art_bend[cy][cx][0];
                along = art_bend[cy][cx][1];
                along = vertical ? along : ART_CELL - 1 - along;
            }
            int offset = across - ART_CELL * 8 / 2;
            int edge = half[along] - abs(offset);
            if (edge <= 0) {
                continue;
            }
            lv_opa_t opa = MIN(edge * 32, LV_OPA_COVER);
            if (tube->skin) {
                /* keep the outline, the thin part lacks the middle of the pattern */
                offset += (offset < 0) ? half[along] - TUBE_HALF : TUBE_HALF - half[along];
                _blend(&pixels[col], tube->skin[along][(offset + ART_CELL * 4) / 8], opa);
            }
            else {
                _blend(&pixels[col], shadow, opa * SHADOW_OPA / LV_OPA_COVER);
            }
        }
    }
}

void ui_box(lv_draw_ctx_t *ctx, int x, int y, int w, int h, int radius,
            lv_color_t color, lv_opa_t opa)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t area;

    if (!_clip(ctx, &area, x, y, w, h)) {
        return;
    }
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = radius;
    dsc.bg_color = color;
    dsc.bg_opa = opa;
    lv_area_set(&area, x, y, x + w - 1, y + h - 1);
    lv_draw_rect(ctx, &dsc, &area);
}

void ui_tag(lv_draw_ctx_t *ctx, int x, int y, int w, lv_color_t color, bool below)
{
    ui_box(ctx, x - w / 2, y + (below ? 4 : 0), w, UI_TAG_H - 4, LV_RADIUS_CIRCLE, color,
           LV_OPA_COVER);
    for (int i = 0; i < 4; i++) {
        ui_box(ctx, x - 4 + i, y + (below ? 3 - i : UI_TAG_H - 4 + i), 8 - 2 * i, 1, 0, color,
               LV_OPA_COVER);
    }
}

void ui_banner(lv_draw_ctx_t *ctx, const char *text, lv_color_t color)
{
    int w = ui_text_width(text) + 32;
    int x = (UI_WIDTH - w) / 2;

    if (!ui_rows_visible(ctx, UI_BANNER_Y, UI_BANNER_H)) {
        return;
    }
    ui_box(ctx, x, UI_BANNER_Y + 3, w, 24, LV_RADIUS_CIRCLE, UI_SHADE, LV_OPA_30);
    ui_box(ctx, x, UI_BANNER_Y, w, 24, LV_RADIUS_CIRCLE, color, LV_OPA_COVER);
    ui_box(ctx, x + 2, UI_BANNER_Y + 2, w - 4, 20, LV_RADIUS_CIRCLE, UI_CREAM, LV_OPA_COVER);
    ui_text_center(ctx, UI_WIDTH / 2, UI_BANNER_Y + 5, UI_INK, text);
}

/* the texts use Latin-1, so each character is one byte */
static int _text_width(const lv_font_t *font, const char *text)
{
    int width = 0;

    for (; *text && (*text != '\n'); text++) {
        uint8_t c = *text;
        width += (c >= ' ') ? lv_font_get_glyph_width(font, c, 0) : 0;
    }
    return width;
}

static void _text(lv_draw_ctx_t *ctx, const lv_font_t *font, int x, int y, lv_color_t color,
                  const char *text, unsigned count)
{
    lv_draw_label_dsc_t dsc;
    lv_point_t pos = { .x = x, .y = y };

    lv_draw_label_dsc_init(&dsc);
    dsc.font = font;
    dsc.color = color;
    for (; *text && count; text++, count--) {
        uint8_t c = *text;

        if (c == '\n') {
            pos.x = x;
            pos.y += UI_LINE;
        }
        else if (c == UI_PLAIN_CHAR) {
            dsc.color = color;
        }
        else if (c <= SNAKE_PLAYERS_MAX) {
            dsc.color = ui_colors[c - 1];
        }
        else if ((c >= ' ') && ui_rows_visible(ctx, pos.y, font->line_height)) {
            lv_draw_letter(ctx, &dsc, &pos, c);
            pos.x += lv_font_get_glyph_width(font, c, 0);
        }
    }
}

int ui_text_width(const char *text)
{
    return _text_width(&art_font, text);
}

void ui_text(lv_draw_ctx_t *ctx, int x, int y, lv_color_t color, const char *text,
             unsigned count)
{
    _text(ctx, &art_font, x, y, color, text, count);
}

void ui_text_center(lv_draw_ctx_t *ctx, int x, int y, lv_color_t color, const char *text)
{
    _text(ctx, &art_font, x - _text_width(&art_font, text) / 2, y, color, text, UINT_MAX);
}

void ui_address(const ui_t *ui, lv_draw_ctx_t *ctx, int y)
{
    int width = _text_width(&art_font_small, ui->address);

    _text(ctx, &art_font_small, (UI_WIDTH - width) / 2, y, UI_RGB(0x2a6a9c), ui->address,
          UINT_MAX);
}
