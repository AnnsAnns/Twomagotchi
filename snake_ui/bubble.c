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
#define TEXT_Y          (BUBBLE_Y + 6)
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

/* replace spaces by line breaks where a line gets too long */
static void _wrap(char *text)
{
    char *space = NULL;
    int width = 0;

    for (char *c = text; *c; c++) {
        width += _width(*c);
        if (*c == ' ') {
            space = c;
        }
        if ((width > TEXT_W) && space) {
            *space = '\n';
            c = space;
        }
        if (*c == '\n') {
            space = NULL;
            width = 0;
        }
    }
}

void ui_say(ui_t *ui, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(ui->text, sizeof(ui->text), format, args);
    va_end(args);
    _wrap(ui->text);
    ui->typed = 0;
    ui_dirty(ui, BUBBLE_X, TAG_Y, BUBBLE_W, BUBBLE_Y + BUBBLE_H + 3 - TAG_Y);
}

void ui_bubble_frame(ui_t *ui)
{
    int x = TEXT_X;
    int y = _text_y(ui);

    if (ui->text[ui->typed] == '\0') {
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

void ui_bubble_draw(const ui_t *ui, lv_draw_ctx_t *ctx, const char *name)
{
    int width = ui_text_width(name) + 22;

    ui_box(ctx, BUBBLE_X, BUBBLE_Y + 3, BUBBLE_W, BUBBLE_H, 28, UI_SHADE, LV_OPA_40);
    ui_box(ctx, BUBBLE_X, BUBBLE_Y, BUBBLE_W, BUBBLE_H, 28, UI_CREAM, LV_OPA_COVER);
    ui_box(ctx, BUBBLE_X + 16, TAG_Y, width, 20, LV_RADIUS_CIRCLE, UI_ORANGE, LV_OPA_COVER);
    ui_text(ctx, BUBBLE_X + 27, TAG_Y + 3, UI_WHITE, name, UINT_MAX);
    ui_text(ctx, TEXT_X, _text_y(ui), UI_INK, ui->text, ui->typed);
}
