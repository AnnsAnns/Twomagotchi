/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Short effects
 *
 * @}
 */

#include <string.h>

#include "container.h"

#include "ui.h"

#define EFFECT_MS   (90U)       /**< time per picture */

static struct {
    const art_sprite_t *pictures;   /**< NULL if there is no effect */
    uint32_t since;
    int16_t x;
    int16_t y;
    ui_actor_t actor;
} _effects[8];

void ui_effect(const ui_t *ui, const art_sprite_t *pictures, int x, int y)
{
    static uint8_t next;
    /* all effects take the same time: this entry is free, or it is the oldest one */
    unsigned i = next++ % ARRAY_SIZE(_effects);

    _effects[i].pictures = pictures;
    _effects[i].since = ui->now;
    _effects[i].x = x;
    _effects[i].y = y;
}

void ui_effects_reset(void)
{
    memset(_effects, 0, sizeof(_effects));
}

void ui_effects_frame(const ui_t *ui)
{
    for (unsigned i = 0; i < ARRAY_SIZE(_effects); i++) {
        unsigned picture = (ui->now - _effects[i].since) / EFFECT_MS;

        if (picture >= ART_EFFECT_LEN) {
            _effects[i].pictures = NULL;
        }
        ui_actor_frame(ui, &_effects[i].actor,
                       _effects[i].pictures ? &_effects[i].pictures[picture] : NULL,
                       _effects[i].x, _effects[i].y, 0, false);
    }
}

void ui_effects_draw(lv_draw_ctx_t *ctx, const art_sprite_t *pictures)
{
    for (unsigned i = 0; i < ARRAY_SIZE(_effects); i++) {
        if (_effects[i].pictures == pictures) {
            ui_actor_draw(ctx, &_effects[i].actor);
        }
    }
}
