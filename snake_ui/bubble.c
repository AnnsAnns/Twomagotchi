/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Speech bubble that types its text
 *
 * @}
 */

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ui.h"

#define BUBBLE_X        (8)
#define BUBBLE_Y        (174)
#define BUBBLE_W        (UI_WIDTH - 2 * BUBBLE_X)
#define BUBBLE_H        (62)
#define TEXT_X          (BUBBLE_X + 22)
#define TEXT_LINES      (3)
#define TEXT_Y          (BUBBLE_Y + 9)
#define TEXT_W          (BUBBLE_W - 44)
#define TAG_Y           (BUBBLE_Y - 13)

/* the lines are in the center of the bubble */
static int _text_y(const ui_t *ui)
{
    int lines = 1;

    for (const char *c = ui->text; *c; c++) {
        lines += (*c == '\n');
    }
    return TEXT_Y + LV_MAX(TEXT_LINES - lines, 0) * UI_LINE / 2;
}

static int _width(char c)
{
    char text[] = { c, '\0' };

    return ui_text_width(text);
}

/* break the lines that are too long, if possible at a space, and drop the ones that
 * do not fit into the bubble */
static void _wrap(char *text)
{
    char *space = NULL;
    int width = 0;
    int lines = 1;

    for (char *c = text; *c; c++) {
        width += _width(*c);
        if (*c == ' ') {
            space = c;
        }
        if (width > TEXT_W) {
            if (!space) {
                /* a very long word: make room for the line break */
                memmove(c + 1, c, &text[UI_TEXT_MAX - 2] - c);
                text[UI_TEXT_MAX - 1] = '\0';
                space = c;
            }
            c = space;
            *c = '\n';
        }
        if (*c == '\n') {
            if (++lines > TEXT_LINES) {
                strcpy(c - 3, "...");
                return;
            }
            space = NULL;
            width = 0;
        }
    }
}

/* mark the visible part of the text */
static void _clear(ui_t *ui)
{
    int y = _text_y(ui);
    char *line = ui->text;

    ui->text[ui->typed] = '\0';
    while (line) {
        ui_dirty(ui, TEXT_X - 1, y - 2, ui_text_width(line) + 2, UI_LINE + 2);
        y += UI_LINE;
        line = strchr(line, '\n');
        line += (line != NULL);
    }
}

void ui_say(ui_t *ui, const char *format, ...)
{
    va_list args;

    _clear(ui);
    va_start(args, format);
    vsnprintf(ui->text, sizeof(ui->text), format, args);
    va_end(args);
    _wrap(ui->text);
    ui->typed = 0;
}

void ui_bubble_frame(ui_t *ui)
{
    int x = TEXT_X;
    int y = _text_y(ui);

    /* wait until the curtain is open, or the old and the new text would mix */
    if ((ui->text[ui->typed] == '\0') || (ui->reveal < UI_WIDTH / 2)) {
        return;
    }
    for (unsigned i = 0; i < ui->typed; i++) {
        x += _width(ui->text[i]);
        if (ui->text[i] == '\n') {
            x = TEXT_X;
            y += UI_LINE;
        }
    }
    ui_dirty(ui, x - 1, y - 2, _width(ui->text[ui->typed]) + 2, UI_LINE + 2);
    ui->typed++;
}

static void _draw_tag(lv_draw_ctx_t *ctx, int x, const char *text, lv_color_t back,
                      lv_color_t color)
{
    ui_box(ctx, x, TAG_Y, ui_text_width(text) + 22, 20, LV_RADIUS_CIRCLE, back, LV_OPA_COVER);
    ui_text(ctx, x + 11, TAG_Y + 3, color, text, UINT_MAX);
}

void ui_bubble_draw(const ui_t *ui, lv_draw_ctx_t *ctx, unsigned player, const char *hint)
{
    if (!ui_rows_visible(ctx, TAG_Y, UI_HEIGHT - TAG_Y)) {
        return;
    }
    ui_box(ctx, BUBBLE_X, BUBBLE_Y + 3, BUBBLE_W, BUBBLE_H, 28, UI_SHADE, LV_OPA_40);
    ui_box(ctx, BUBBLE_X, BUBBLE_Y, BUBBLE_W, BUBBLE_H, 28, UI_CREAM, LV_OPA_COVER);
    _draw_tag(ctx, BUBBLE_X + 16, ui_names[player], ui_colors[player], UI_WHITE);
    _draw_tag(ctx, BUBBLE_X + BUBBLE_W - 38 - ui_text_width(hint), hint, UI_YELLOW, UI_INK);
    ui_text(ctx, TEXT_X, _text_y(ui), UI_INK, ui->text, ui->typed);
}
