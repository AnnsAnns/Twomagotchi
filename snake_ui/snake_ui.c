/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Frame loop, keys and change of the scenes
 *
 * @}
 */

#include <string.h>

#include "macros/utils.h"
#include "string_utils.h"
#include "tsrb.h"

#include "ui.h"

#define REVEAL_WIDTH    (10)    /**< pixels per frame when a scene opens */

const char *const ui_names[SNAKE_PLAYERS_MAX] = { "Ember", "Brook", "Honey", "Plum" };

const lv_area_t ui_nowhere = { .x2 = -1, .y2 = -1 };

static ui_t _ui;
static uint8_t _key_buf[8];
static tsrb_t _keys = TSRB_INIT(_key_buf);

void ui_dirty(const ui_t *ui, int x, int y, int w, int h)
{
    /* the rest of a new scene is drawn when the curtain opens */
    lv_area_t area = {
        .x1 = MAX(x, UI_WIDTH / 2 - ui->reveal), .y1 = y,
        .x2 = MIN(x + w, UI_WIDTH / 2 + ui->reveal) - 1, .y2 = y + h - 1,
    };

    if (area.x1 <= area.x2) {
        /* lv_obj_invalidate_area() would add 5 pixels on each side */
        _lv_inv_area(NULL, &area);
    }
}

static void _dirty_area(const ui_t *ui, const lv_area_t *area)
{
    ui_dirty(ui, area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area));
}

void ui_dirty_move(const ui_t *ui, lv_area_t *last, const lv_area_t *area)
{
    lv_area_t both;

    _lv_area_join(&both, last, area);
    if (lv_area_get_size(&both) <= lv_area_get_size(last) + lv_area_get_size(area)) {
        _dirty_area(ui, &both);
    }
    else {
        /* too far away from each other, or one of them is empty */
        _dirty_area(ui, last);
        _dirty_area(ui, area);
    }
    *last = *area;
}

static lv_area_t _actor_area(const ui_actor_t *actor)
{
    const art_sprite_t *sprite = actor->sprite;
    lv_area_t area = ui_nowhere;

    if (sprite) {
        int left = actor->mirror ? sprite->width - 1 - sprite->x : sprite->x;
        lv_area_set(&area, actor->x - left, actor->y - sprite->y,
                    actor->x - left + sprite->width - 1,
                    actor->y - sprite->y + sprite->height - 1);
    }
    return area;
}

void ui_actor_frame(const ui_t *ui, ui_actor_t *actor, const art_sprite_t *sprite, int x, int y,
                    unsigned variant, bool mirror)
{
    lv_area_t last = _actor_area(actor);

    if ((actor->sprite == sprite) && (actor->x == x) && (actor->y == y)
        && (actor->variant == variant) && (actor->mirror == mirror)) {
        return;
    }
    actor->sprite = sprite;
    actor->x = x;
    actor->y = y;
    actor->variant = variant;
    actor->mirror = mirror;
    lv_area_t area = _actor_area(actor);
    ui_dirty_move(ui, &last, &area);
}

void ui_actor_draw(lv_draw_ctx_t *ctx, const ui_actor_t *actor)
{
    if (actor->sprite) {
        ui_sprite(ctx, actor->sprite, actor->x, actor->y, actor->variant, actor->mirror);
    }
}

void ui_show(ui_t *ui, const ui_scene_t *scene)
{
    /* what the last scene has marked would already show the new one */
    _lv_inv_area(NULL, NULL);
    ui->scene = scene;
    ui->since = ui->now;
    ui->reveal = 0;
    ui_effects_reset();
    scene->enter(ui);
}

/* A new scene opens from the center to both sides. Sending all pixels takes
 * time anyway, this way it looks like a transition. */
static void _open_curtain(ui_t *ui)
{
    if (ui->reveal >= UI_WIDTH / 2) {
        return;
    }
    ui->reveal += REVEAL_WIDTH;
    ui_dirty(ui, UI_WIDTH / 2 - ui->reveal, 0, REVEAL_WIDTH, UI_HEIGHT);
    ui_dirty(ui, UI_WIDTH / 2 + ui->reveal - REVEAL_WIDTH, 0, REVEAL_WIDTH, UI_HEIGHT);
}

void ui_key_proceed(ui_t *ui, snake_key_t key)
{
    if (key == SNAKE_KEY_OK) {
        snake_session_proceed(&ui->session, ui->now);
    }
}

static void _on_key(ui_t *ui, snake_key_t key)
{
    if ((key == SNAKE_KEY_BACK) && (ui->scene != &ui_title)) {
        snake_session_leave(&ui->session);
        ui_show(ui, &ui_title);
    }
    else {
        ui->scene->key(ui, key);
    }
}

static void _on_frame(lv_timer_t *timer)
{
    ui_t *ui = timer->user_data;
    int key;

    ui->now = lv_tick_get();
    /* keys first, so that a turn still counts for a step in the same frame */
    while ((key = tsrb_get_one(&_keys)) >= 0) {
        /* keys that come too early were meant for the last scene */
        if (ui->reveal >= UI_WIDTH / 2) {
            _on_key(ui, key);
        }
    }
    if ((ui->scene != &ui_title) && (snake_session_update(&ui->session, ui->now) < 0)) {
        ui_show(ui, &ui_title);
        ui_say(ui, "We have lost our friends... Shall we open our own meadow?");
    }
    _open_curtain(ui);
    ui->scene->frame(ui);
}

static void _on_draw(lv_event_t *event)
{
    ui_t *ui = lv_event_get_user_data(event);

    ui->scene->draw(ui, lv_event_get_draw_ctx(event));
    lv_event_stop_processing(event);
}

static void _on_cover_check(lv_event_t *event)
{
    /* the scenes have no gaps: tell LVGL to draw nothing below */
    lv_event_stop_processing(event);
}

void snake_ui_init(void)
{
    lv_obj_t *screen = lv_scr_act();

    lv_obj_add_event_cb(screen, _on_draw, LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS, &_ui);
    lv_obj_add_event_cb(screen, _on_cover_check,
                        LV_EVENT_COVER_CHECK | LV_EVENT_PREPROCESS, NULL);
    /* nothing is on the other layers: do not walk through them for each area */
    lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(lv_layer_sys(), LV_OBJ_FLAG_HIDDEN);
    _ui.now = lv_tick_get();
    ui_show(&_ui, &ui_title);
    /* the first scene does not need a curtain */
    _ui.reveal = UI_WIDTH / 2;
    ui_dirty(&_ui, 0, 0, UI_WIDTH, UI_HEIGHT);
    /* run in every call of lv_timer_handler(), and then let LVGL draw */
    lv_timer_create(_on_frame, 0, &_ui);
    lv_timer_set_period(_lv_disp_get_refr_timer(NULL), 0);
}

void snake_ui_key(snake_key_t key)
{
    tsrb_add_one(&_keys, key);
}

void snake_ui_say(const char *text)
{
    static const char umlauts[] = "\xc4\xd6\xdc\xdf\xe4\xf6\xfc";
    char latin[UI_TEXT_MAX];
    size_t len = 0;

    if ((_ui.scene != &ui_title) && (_ui.scene != &ui_lobby)) {
        return;
    }
    /* the text can come from the network: convert UTF-8 to the characters of the font */
    for (; *text && (len < sizeof(latin) - 1); text++) {
        uint8_t c = *text;

        if ((c & 0xc0) == 0x80) {
            continue;       /* belongs to the character before */
        }
        if ((c & 0xfc) == 0xc0) {
            c = (c << 6) | (text[1] & 0x3f);
        }
        latin[len++] = (((c >= ' ') && (c < 0x7f)) || (c && strchr(umlauts, c))) ? c : '?';
    }
    latin[len] = '\0';
    ui_say(&_ui, "%s", latin);
}

void snake_ui_set_address(const char *text)
{
    if (strncmp(_ui.address, text, sizeof(_ui.address) - 1) != 0) {
        strscpy(_ui.address, text, sizeof(_ui.address));
        ui_dirty(&_ui, 0, 0, UI_WIDTH, UI_BANNER_Y + UI_BANNER_H + 16);
    }
}

void ui_vibrate(ui_t *ui, unsigned ms)
{
    ui->vibrate_since = ui->now;
    ui->vibrate_ms = ms;
}

bool snake_ui_vibrates(void)
{
    return lv_tick_elaps(_ui.vibrate_since) < _ui.vibrate_ms;
}

unsigned snake_ui_visible(void)
{
    return _ui.reveal;
}
