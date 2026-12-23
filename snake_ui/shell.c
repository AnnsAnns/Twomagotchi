/**
 * @ingroup     snake_ui
 * @{
 *
 * @file
 * @brief       Shell command to play without buttons
 *
 * @}
 */

#include <stdio.h>
#include <string.h>

#include "container.h"
#include "shell.h"

#include "snake_ui.h"

static int _snake_handler(int argc, char **argv)
{
    static const char *const keys[] = {
        [SNAKE_KEY_UP] = "up", [SNAKE_KEY_RIGHT] = "right", [SNAKE_KEY_DOWN] = "down",
        [SNAKE_KEY_LEFT] = "left", [SNAKE_KEY_OK] = "ok", [SNAKE_KEY_BACK] = "back",
    };

    for (unsigned i = 0; (argc == 2) && (i < ARRAY_SIZE(keys)); i++) {
        if (strcmp(argv[1], keys[i]) == 0) {
            snake_ui_key(i);
            return 0;
        }
    }
    printf("usage: %s up|right|down|left|ok|back\n", argv[0]);
    return 1;
}

SHELL_COMMAND(snake, "Press a key of the snake game", _snake_handler);
