/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Short effects and resting snakes
 *
 * @}
 */

#include <string.h>

#include "container.h"

#include "ui.h"

#define EFFECT_MS   (90U)       /**< time per picture */
#define BREATH_MS   (600U)      /**< time between two movements of a resting head */
#define FACE_Y      (25)        /**< height of a resting head above the ground */
#define CROWN_Y     (42)        /**< height of a crown above the ground */

static struct {
    const art_sprite_t *pictures;
    uint32_t since;
    int16_t x;
    int16_t y;
    uint8_t picture;
} _effects[8];

static void _dirty(const ui_t *ui, unsigned i)
{
    const art_sprite_t *sprite = _effects[i].pictures;

    ui_dirty(ui, _effects[i].x - sprite->x, _effects[i].y - sprite->y, sprite->width,
             sprite->height);
}

void ui_effect(const ui_t *ui, const art_sprite_t *pictures, int x, int y)
{
    unsigned oldest = 0;

    for (unsigned i = 0; i < ARRAY_SIZE(_effects); i++) {
        if (!_effects[i].pictures) {
            oldest = i;
            break;
        }
        if (_effects[i].since < _effects[oldest].since) {
            oldest = i;
        }
    }
    if (_effects[oldest].pictures) {
        _dirty(ui, oldest);
    }
    _effects[oldest].pictures = pictures;
    _effects[oldest].since = ui->now;
    _effects[oldest].x = x;
    _effects[oldest].y = y;
    _effects[oldest].picture = 0;
    _dirty(ui, oldest);
}

void ui_effects_reset(void)
{
    memset(_effects, 0, sizeof(_effects));
}

void ui_effects_frame(const ui_t *ui)
{
    for (unsigned i = 0; i < ARRAY_SIZE(_effects); i++) {
        if (!_effects[i].pictures) {
            continue;
        }
        unsigned picture = (ui->now - _effects[i].since) / EFFECT_MS;
        if (picture != _effects[i].picture) {
            _effects[i].picture = picture;
            _dirty(ui, i);
        }
        if (picture >= ART_EFFECT_LEN) {
            _effects[i].pictures = NULL;
        }
    }
}

void ui_effects_draw(lv_draw_ctx_t *ctx, const art_sprite_t *pictures)
{
    for (unsigned i = 0; i < ARRAY_SIZE(_effects); i++) {
        if (_effects[i].pictures == pictures) {
            ui_sprite(ctx, &pictures[_effects[i].picture], _effects[i].x, _effects[i].y, 0, false);
        }
    }
}

/* breathing: the heads slowly move up and down by one pixel, one after the other */
static int _head_y(const ui_t *ui, unsigned player, int y)
{
    unsigned time = ui->now + player * BREATH_MS / SNAKE_PLAYERS_MAX;

    return y - FACE_Y + ((time / BREATH_MS) & 1);
}

static unsigned _mood(const ui_t *ui, unsigned player, bool talks)
{
    if (((ui->now / 130 + player * 7) % 25) == 0) {
        return ART_MOOD_BLINK;
    }
    /* open and close the mouth as long as there are characters to come */
    return (talks && ui->text[ui->typed] && ((ui->typed / 3) & 1)) ? ART_MOOD_EAT
                                                                   : ART_MOOD_AWAKE;
}

void ui_coil_frame(const ui_t *ui, unsigned player, int x, int y)
{
    static uint32_t before[SNAKE_PLAYERS_MAX];
    /* everything that the look of the head depends on */
    uint32_t state = _head_y(ui, player, 0) * 256 + _mood(ui, player, true);

    if (state != before[player]) {
        before[player] = state;
        /* from the top of the crown to the chin */
        int top = y - CROWN_Y - art_crown->y;
        int bottom = y - FACE_Y - art_face->y + art_face->height + 1;
        ui_dirty(ui, x - art_face->x, top, art_face->width, bottom - top);
    }
}

void ui_coil_draw(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player, int x, int y,
                  bool talks, bool crown)
{
    ui_sprite(ctx, &art_coil[player], x, y, 0, false);
    ui_sprite(ctx, &art_face[_mood(ui, player, talks)], x, _head_y(ui, player, y), player, false);
    if (crown) {
        ui_sprite(ctx, art_crown, x, _head_y(ui, player, y) + FACE_Y - CROWN_Y, 0, false);
    }
}
