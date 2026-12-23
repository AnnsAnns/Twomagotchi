/**
 * @file
 * @brief       Unit tests for the snake rules
 */

#include <errno.h>
#include <string.h>

#include "bitfield.h"
#include "embUnit.h"
#include "random.h"

#include "snake.h"
#include "snake_session.h"

#define CELL(x, y)      ((y) * SNAKE_GRID_W + (x))

static snake_match_t _match;

static void _steps(unsigned steps)
{
    while (steps--) {
        snake_step(&_match);
    }
}

/* start a match and skip the countdown, keep fruits out of the way */
static void _run(unsigned players)
{
    snake_open(&_match);
    while (players--) {
        snake_join(&_match);
    }
    snake_start(&_match);
    _steps(SNAKE_COUNTDOWN_STEPS - 1);
    _match.phase = SNAKE_RUNNING;
    _match.timer = 0;
    for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
        _match.fruits[i].cell = SNAKE_CELL_NONE;
    }
}

static void test_join(void)
{
    snake_open(&_match);
    for (int i = 0; i < (int)SNAKE_PLAYERS_MAX; i++) {
        TEST_ASSERT_EQUAL_INT(i, snake_join(&_match));
    }
    TEST_ASSERT_EQUAL_INT(-ENOSPC, snake_join(&_match));

    snake_open(&_match);
    snake_join(&_match);
    snake_start(&_match);
    TEST_ASSERT_EQUAL_INT(-EBUSY, snake_join(&_match));
}

static void test_countdown(void)
{
    snake_open(&_match);
    snake_join(&_match);
    snake_start(&_match);
    uint8_t head = _match.players[0].head;

    _steps(SNAKE_COUNTDOWN_STEPS - 1);
    TEST_ASSERT_EQUAL_INT(SNAKE_COUNTDOWN, _match.phase);
    TEST_ASSERT_EQUAL_INT(head, _match.players[0].head);
    TEST_ASSERT(!snake_moved(&_match, 0));
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_RUNNING, _match.phase);
    TEST_ASSERT_EQUAL_INT(head + 1, _match.players[0].head);
    TEST_ASSERT(snake_moved(&_match, 0));
    TEST_ASSERT(!snake_moved(&_match, 1));      /* has not joined */
    TEST_ASSERT_EQUAL_INT(SNAKE_COUNTDOWN_STEPS, _match.steps);
    snake_start(&_match);                       /* only works in the lobby */
    TEST_ASSERT_EQUAL_INT(SNAKE_RUNNING, _match.phase);
}

static void test_start(void)
{
    for (unsigned players = 1; players <= SNAKE_PLAYERS_MAX; players++) {
        _run(players);
        _steps(10);                             /* there is enough time to react */
        for (unsigned i = 0; i < players; i++) {
            TEST_ASSERT(snake_moved(&_match, i));
        }
    }
}

static void test_neighbor(void)
{
    TEST_ASSERT_EQUAL_INT(SNAKE_CELL_NONE, snake_neighbor(CELL(3, 0), SNAKE_UP));
    TEST_ASSERT_EQUAL_INT(SNAKE_CELL_NONE, snake_neighbor(CELL(0, 3), SNAKE_LEFT));
    TEST_ASSERT_EQUAL_INT(SNAKE_CELL_NONE,
                          snake_neighbor(CELL(SNAKE_GRID_W - 1, 3), SNAKE_RIGHT));
    TEST_ASSERT_EQUAL_INT(SNAKE_CELL_NONE,
                          snake_neighbor(CELL(3, SNAKE_GRID_H - 1), SNAKE_DOWN));
    TEST_ASSERT_EQUAL_INT(CELL(3, 2), snake_neighbor(CELL(3, 3), SNAKE_UP));
    TEST_ASSERT_EQUAL_INT(CELL(4, 3), snake_neighbor(CELL(3, 3), SNAKE_RIGHT));
}

static void test_turn(void)
{
    snake_t *snake = &_match.players[0];

    _run(1);
    uint8_t head = snake->head;

    snake_turn(&_match, 0, SNAKE_LEFT);         /* back: ignored */
    TEST_ASSERT_EQUAL_INT(SNAKE_RIGHT, snake->dir);
    snake_turn(&_match, 0, SNAKE_RIGHT);        /* straight on: ignored */
    _steps(1);
    TEST_ASSERT_EQUAL_INT(head + 1, snake->head);

    snake_turn(&_match, 0, SNAKE_DOWN);         /* both turns in one step */
    snake_turn(&_match, 0, SNAKE_LEFT);
    _steps(1);
    TEST_ASSERT_EQUAL_INT(head + 1 + SNAKE_GRID_W, snake->head);
    _steps(1);
    TEST_ASSERT_EQUAL_INT(head + SNAKE_GRID_W, snake->head);
    TEST_ASSERT_EQUAL_INT(SNAKE_RIGHT, snake_trail(snake, 0));
    TEST_ASSERT_EQUAL_INT(SNAKE_UP, snake_trail(snake, 1));
    TEST_ASSERT_EQUAL_INT(SNAKE_LEFT, snake_trail(snake, 2));
    _steps(1);
    TEST_ASSERT_EQUAL_INT(head - 1 + SNAKE_GRID_W, snake->head);

    snake_turn(&_match, 0, SNAKE_UP);           /* no, the other way */
    snake_turn(&_match, 0, SNAKE_DOWN);
    _steps(1);
    TEST_ASSERT_EQUAL_INT(head - 1 + 2 * SNAKE_GRID_W, snake->head);
    snake_turn(&_match, 0, SNAKE_LEFT);         /* two turns, the third is ignored */
    snake_turn(&_match, 0, SNAKE_DOWN);
    snake_turn(&_match, 0, SNAKE_RIGHT);
    _steps(2);
    TEST_ASSERT_EQUAL_INT(head - 2 + 3 * SNAKE_GRID_W, snake->head);
}

static void test_wall(void)
{
    _run(1);
    _steps(SNAKE_GRID_W);
    TEST_ASSERT_EQUAL_INT(SNAKE_OVER, _match.phase);
    TEST_ASSERT(!(_match.players[0].flags & SNAKE_FLAG_ALIVE));
    TEST_ASSERT_EQUAL_INT(CELL(SNAKE_GRID_W - 1, 1), _match.players[0].head);
    TEST_ASSERT_EQUAL_INT(0, snake_winner(&_match));

    _match.players[0].len = SNAKE_LEN_MAX;
    _steps(1);                                  /* the snake disappears */
    TEST_ASSERT_EQUAL_INT(SNAKE_LEN_MAX * 7 / 8, _match.players[0].len);
    _steps(21);
    TEST_ASSERT_EQUAL_INT(0, _match.players[0].len);
}

static void test_follow_tail(void)
{
    static const snake_dir_t circle[] = {
        SNAKE_DOWN, SNAKE_LEFT, SNAKE_UP, SNAKE_RIGHT
    };

    _run(1);
    for (unsigned i = 0; i < 12; i++) {
        snake_turn(&_match, 0, circle[i % 4]);
        _steps(1);
        TEST_ASSERT_EQUAL_INT(SNAKE_RUNNING, _match.phase);
    }

    _match.players[0].len = 5;                  /* now the tail is in the way */
    snake_turn(&_match, 0, circle[0]);
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_OVER, _match.phase);
}

static void test_eat(void)
{
    snake_t *snake = &_match.players[0];
    BITFIELD(before, SNAKE_CELLS);
    BITFIELD(after, SNAKE_CELLS);

    _run(1);
    _match.fruits[1].cell = snake->head + 1;
    snake_mark(&_match, before);
    _steps(1);
    snake_mark(&_match, after);
    TEST_ASSERT_EQUAL_INT(1, snake->score);
    TEST_ASSERT_EQUAL_INT(SNAKE_LEN_START + 1, snake->len);
    TEST_ASSERT(snake->flags & SNAKE_FLAG_GREW);
    TEST_ASSERT(_match.fruits[1].cell != SNAKE_CELL_NONE);
    TEST_ASSERT(!bf_isset(after, _match.fruits[1].cell));
    bf_set(before, snake->head);
    TEST_ASSERT_EQUAL_INT(0, memcmp(before, after, sizeof(after)));

    _steps(1);
    TEST_ASSERT(!(snake->flags & SNAKE_FLAG_GREW));

    snake->len = SNAKE_LEN_MAX - 1;
    for (unsigned i = 2; i < 4; i++) {          /* points, but no growth at the end */
        _match.fruits[0].cell = snake->head + 1;
        _steps(1);
        TEST_ASSERT_EQUAL_INT(i, snake->score);
        TEST_ASSERT_EQUAL_INT(SNAKE_LEN_MAX, snake->len);
    }
    snake->score = UINT8_MAX;
    _match.fruits[0].cell = snake->head + 1;
    _steps(1);
    TEST_ASSERT_EQUAL_INT(UINT8_MAX, snake->score);
}

/* the cell of the last segment gets free, unless the snake grows */
static void test_cross_tail(void)
{
    for (unsigned grow = 0; grow < 2; grow++) {
        _run(2);
        _match.players[0].head = CELL(8, 5);
        _match.players[1].head = CELL(5, 6);
        memset(_match.players[1].trail, SNAKE_DOWN * 0x55, SNAKE_LEN_MAX / 4);
        _match.players[1].dir = SNAKE_UP;
        _match.players[1].next = SNAKE_UP;
        _match.fruits[0].cell = grow ? CELL(9, 5) : CELL(0, 0);
        _steps(1);
        TEST_ASSERT_EQUAL_INT(grow ? SNAKE_OVER : SNAKE_RUNNING, _match.phase);
        TEST_ASSERT_EQUAL_INT(grow, _match.players[0].score);
    }
}

/* wind through the field: all segments have to follow the path of the head */
static void test_long(void)
{
    snake_t *snake = &_match.players[0];
    uint8_t path[SNAKE_CELLS];
    unsigned steps = 0;

    _run(1);
    snake->head = 0;
    snake->len = SNAKE_LEN_MAX;
    for (unsigned y = 0; y < SNAKE_GRID_H - 1; y++) {
        for (unsigned x = 1; x < SNAKE_GRID_W; x++) {
            snake_turn(&_match, 0, (x == SNAKE_GRID_W - 1) ? SNAKE_DOWN
                                                           : (y & 1) ? SNAKE_LEFT : SNAKE_RIGHT);
            _steps(1);
            path[steps++] = snake->head;
        }
    }
    for (unsigned i = 0, cell = snake->head; i <= SNAKE_LEN_MAX; i++) {
        TEST_ASSERT_EQUAL_INT(path[--steps], cell);
        cell = snake_neighbor(cell, snake_trail(snake, i % SNAKE_LEN_MAX));
    }
}

static void test_head_on(void)
{
    /* one free cell in between: both snakes want to have the fruit there */
    _run(2);
    _match.players[0].head = CELL(8, 5);
    _match.players[1].head = CELL(10, 5);
    _match.players[1].score = 3;
    _match.fruits[0].cell = CELL(9, 5);
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_OVER, _match.phase);
    TEST_ASSERT_EQUAL_INT(CELL(9, 5), _match.fruits[0].cell);
    TEST_ASSERT_EQUAL_INT(SNAKE_LEN_START, _match.players[0].len);
    TEST_ASSERT_EQUAL_INT(1, snake_winner(&_match));
    _match.players[0].score = 3;
    TEST_ASSERT(snake_winner(&_match) < 0);

    /* only the last snakes can win, not one that has crashed before */
    _run(3);
    _match.players[2].head = CELL(0, 0);
    _match.players[2].score = 9;
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_RUNNING, _match.phase);
    _match.players[0].head = CELL(8, 5);
    _match.players[1].head = CELL(10, 5);
    _match.players[1].score = 3;
    _steps(1);
    TEST_ASSERT_EQUAL_INT(1, snake_winner(&_match));

    /* no free cell in between: the snakes cannot swap places */
    _run(2);
    _match.players[0].head = CELL(8, 5);
    _match.players[1].head = CELL(9, 5);
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_OVER, _match.phase);
    TEST_ASSERT(snake_winner(&_match) < 0);
}

static void test_survivor(void)
{
    _run(3);
    _match.players[0].head = CELL(5, 3);        /* player 1 crosses the way */
    _match.players[1].head = CELL(6, 4);
    memset(_match.players[1].trail, SNAKE_UP * 0x55, SNAKE_LEN_MAX / 4);
    _match.players[1].dir = SNAKE_DOWN;
    _match.players[1].next = SNAKE_DOWN;
    _match.players[1].score = 9;
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_RUNNING, _match.phase);
    TEST_ASSERT(!(_match.players[0].flags & SNAKE_FLAG_ALIVE));

    _match.players[1].head = CELL(6, SNAKE_GRID_H - 1);
    _match.players[2].head = _match.players[0].head + 1;    /* is not in the way any more */
    _steps(1);
    TEST_ASSERT_EQUAL_INT(SNAKE_OVER, _match.phase);
    TEST_ASSERT_EQUAL_INT(2, snake_winner(&_match));

    snake_reopen(&_match);
    TEST_ASSERT_EQUAL_INT(SNAKE_LOBBY, _match.phase);
    TEST_ASSERT_EQUAL_INT(SNAKE_FLAG_JOINED, _match.players[2].flags);
    TEST_ASSERT_EQUAL_INT(0, _match.players[1].score);
    TEST_ASSERT_EQUAL_INT(3, snake_join(&_match));
}

/* let the time pass, return the number of new states */
static unsigned _wait(snake_session_t *session, uint32_t *now, unsigned ms)
{
    unsigned count = 0;

    while (ms--) {
        ++*now;
        count += snake_session_update(session, *now);
    }
    return count;
}

static void test_host(void)
{
    static snake_session_t session;
    const snake_match_t *match = &session.match;
    uint32_t now = -20600;                      /* the clock wraps around in the match */

    random_init(1);
    snake_session_host(&session, now);
    TEST_ASSERT(session.host);
    TEST_ASSERT_EQUAL_INT(0, session.me);
    TEST_ASSERT_EQUAL_INT(10, _wait(&session, &now, 20100));
    TEST_ASSERT_EQUAL_INT(SNAKE_LOBBY, match->phase);       /* waits for the host */
    TEST_ASSERT_EQUAL_INT(-ENOSPC, snake_join(&session.match));

    snake_session_proceed(&session, now);
    TEST_ASSERT_EQUAL_INT(0, _wait(&session, &now, CONFIG_SNAKE_STEP_MS - 1));
    TEST_ASSERT_EQUAL_INT(1, _wait(&session, &now, 1));
    now += CONFIG_SNAKE_STEP_MS + 50;           /* late, but the next step is in time again */
    TEST_ASSERT(snake_session_update(&session, now));
    TEST_ASSERT_EQUAL_INT(0, _wait(&session, &now, CONFIG_SNAKE_STEP_MS - 51));
    TEST_ASSERT_EQUAL_INT(1, _wait(&session, &now, 1));
    TEST_ASSERT_EQUAL_INT(SNAKE_COUNTDOWN_STEPS - 3, match->timer);

    snake_session_turn(&session, SNAKE_DOWN);
    _wait(&session, &now, 30 * CONFIG_SNAKE_STEP_MS);
    TEST_ASSERT_EQUAL_INT(CELL(4, SNAKE_GRID_H - 1), match->players[0].head);   /* no bot */
    TEST_ASSERT(match->phase == SNAKE_RUNNING); /* bots do not run into the fence */
    _wait(&session, &now, 1000 * CONFIG_SNAKE_STEP_MS);
    TEST_ASSERT_EQUAL_INT(SNAKE_OVER, match->phase);        /* waits for the host again */
    TEST_ASSERT_EQUAL_INT(UINT8_MAX, match->timer);
    snake_session_proceed(&session, now);
    TEST_ASSERT_EQUAL_INT(SNAKE_LOBBY, match->phase);
    TEST_ASSERT_EQUAL_INT(SNAKE_PLAYERS_MAX, snake_count(match, SNAKE_FLAG_JOINED));

    /* only bots are left: the host does not have to wait for the end */
    snake_session_proceed(&session, now);
    _wait(&session, &now, (SNAKE_COUNTDOWN_STEPS + SNAKE_GRID_W) * CONFIG_SNAKE_STEP_MS);
    TEST_ASSERT(!(match->players[0].flags & SNAKE_FLAG_ALIVE));
    snake_session_proceed(&session, now);
    TEST_ASSERT_EQUAL_INT(SNAKE_LOBBY, match->phase);
}

/* play whole matches and check that the state is valid after each step */
static void test_bots(void)
{
    snake_session_t session;
    BITFIELD(cells, SNAKE_CELLS);

    for (unsigned seed = 0; seed < 200; seed++) {
        uint32_t now = 0;
        unsigned steps = 0;

        random_init(seed);
        snake_session_join(&session, now);
        TEST_ASSERT_EQUAL_INT(1, session.me);
        snake_session_proceed(&session, now);   /* only the host can do this */
        TEST_ASSERT_EQUAL_INT(SNAKE_LOBBY, session.match.phase);
        while (session.match.phase != SNAKE_OVER) {
            now += 10;
            if (random_uint32_range(0, 50) == 0) {
                snake_session_turn(&session, random_uint32_range(0, 4));
            }
            if (!snake_session_update(&session, now)) {
                continue;
            }
            const snake_match_t *match = &session.match;
            unsigned len = 0;
            for (unsigned i = 0; i < SNAKE_PLAYERS_MAX; i++) {
                len += (match->players[i].flags & SNAKE_FLAG_ALIVE)
                     ? match->players[i].len : 0;
            }
            snake_mark(match, cells);
            TEST_ASSERT_EQUAL_INT(len, bf_popcnt(cells, SNAKE_CELLS));
            for (unsigned i = 0; i < SNAKE_FRUITS; i++) {
                if (match->phase != SNAKE_LOBBY) {
                    TEST_ASSERT(match->fruits[i].cell < SNAKE_CELLS);
                    TEST_ASSERT(match->fruits[i].kind < SNAKE_FRUIT_KINDS);
                    TEST_ASSERT(!bf_isset(cells, match->fruits[i].cell));
                }
            }
            TEST_ASSERT(++steps < 5000);
        }
        while (session.match.phase != SNAKE_LOBBY) {
            now += CONFIG_SNAKE_STEP_MS;
            snake_session_update(&session, now);
        }
    }
}

static Test *tests_snake(void)
{
    EMB_UNIT_TESTFIXTURES(fixtures) {
        new_TestFixture(test_join),
        new_TestFixture(test_countdown),
        new_TestFixture(test_start),
        new_TestFixture(test_neighbor),
        new_TestFixture(test_turn),
        new_TestFixture(test_wall),
        new_TestFixture(test_follow_tail),
        new_TestFixture(test_eat),
        new_TestFixture(test_cross_tail),
        new_TestFixture(test_long),
        new_TestFixture(test_head_on),
        new_TestFixture(test_survivor),
        new_TestFixture(test_host),
        new_TestFixture(test_bots),
    };

    EMB_UNIT_TESTCALLER(snake_tests, NULL, NULL, fixtures);
    return (Test *)&snake_tests;
}

int main(void)
{
    TESTS_START();
    TESTS_RUN(tests_snake());
    TESTS_END();
    return 0;
}
