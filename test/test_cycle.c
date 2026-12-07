#include <stdio.h>
#include <stdlib.h>

#include "cycle.h"

enum { RED, GREEN, BLUE, YELLOW };
#define R (1u << RED)
#define G (1u << GREEN)
#define B (1u << BLUE)
#define Y (1u << YELLOW)

#define TURN   300000u
#define WARN   10000u
#define PERIOD 1000u
#define FLASH  150u
#define TICK   10u

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            printf("FAIL %s:%d (%s): %s\n", __FILE__, __LINE__, __func__, #cond); \
            exit(1);                                                       \
        }                                                                  \
    } while (0)

static cycle_t c;

static void setup(void)
{
    cycle_init(&c, TURN, WARN, PERIOD, FLASH);
}

/* Run for `ms` with the given switches, in TICK steps; return the last output. */
static cycle_output_t run(uint8_t sw, uint32_t ms)
{
    cycle_output_t out = cycle_update(&c, sw, 0);
    for (uint32_t t = 0; t < ms; t += TICK) {
        out = cycle_update(&c, sw, TICK);
    }
    return out;
}

static void test_none_is_off(void)
{
    setup();
    cycle_output_t o = run(0, 1000);
    CHECK(o.current == CYCLE_NONE);
    CHECK(o.show == CYCLE_NONE);
    CHECK(o.next == CYCLE_NONE);
    CHECK(!o.warning);
}

static void test_single_holds_forever(void)
{
    setup();
    cycle_output_t o = run(B, 3 * TURN);
    CHECK(o.current == BLUE);
    CHECK(o.show == BLUE);
    CHECK(o.next == CYCLE_NONE);
    CHECK(!o.warning);

    /* No warning flash at any point either. */
    setup();
    cycle_update(&c, B, 0);
    for (uint32_t t = 0; t < 2 * TURN; t += TICK) {
        o = cycle_update(&c, B, TICK);
        CHECK(o.show == BLUE && !o.warning && !o.flash);
    }
}

static void test_off_to_on_starts_at_first_in_order(void)
{
    setup();
    CHECK(run(G | Y, 0).current == GREEN);
    setup();
    CHECK(run(Y, 0).current == YELLOW);
    setup();
    CHECK(run(R | G | B | Y, 0).current == RED);
}

static void test_cycles_in_order_skipping_disabled(void)
{
    setup();
    CHECK(run(R | G | B | Y, 0).current == RED);
    CHECK(run(R | G | B | Y, TURN).current == GREEN);
    CHECK(run(R | G | B | Y, TURN).current == BLUE);
    CHECK(run(R | G | B | Y, TURN).current == YELLOW);
    CHECK(run(R | G | B | Y, TURN).current == RED);

    setup();
    CHECK(run(R | B | Y, 0).current == RED);
    CHECK(run(R | B | Y, TURN).current == BLUE);
    CHECK(run(R | B | Y, TURN).current == YELLOW);
    CHECK(run(R | B | Y, TURN).current == RED);

    setup();
    CHECK(run(G | Y, 0).current == GREEN);
    CHECK(run(G | Y, TURN).current == YELLOW);
    CHECK(run(G | Y, TURN).current == GREEN);
}

static void test_turn_is_exactly_turn_ms(void)
{
    setup();
    run(R | G, 0);
    CHECK(run(R | G, TURN - TICK).current == RED);
    CHECK(run(R | G, TICK).current == GREEN);
}

static void test_toggling_other_colour_keeps_timer(void)
{
    setup();
    run(R | G, 100000);
    run(R | G | B, 100000);          /* blue on: red keeps going */
    cycle_output_t o = run(R | G, 100000 - TICK); /* blue off again */
    CHECK(o.current == RED);
    CHECK(run(R | G, TICK).current == GREEN); /* 300 s total since red started */
}

static void test_current_switched_off_advances_with_fresh_turn(void)
{
    setup();
    run(R | G | B, 200000);
    cycle_output_t o = run(G | B, 0);
    CHECK(o.current == GREEN);
    CHECK(!o.warning);
    CHECK(run(G | B, TURN - TICK).current == GREEN);
    CHECK(run(G | B, TICK).current == BLUE);

    /* Advancing skips disabled colours and wraps. */
    setup();
    run(R | Y, TURN);                /* now yellow */
    CHECK(run(R | G, 0).current == RED);

    /* Down to a single colour: it just holds. */
    setup();
    run(R | G, 1000);
    o = run(G, 2 * TURN);
    CHECK(o.current == GREEN && o.next == CYCLE_NONE && !o.warning);

    /* Last switch off: lights off. */
    CHECK(run(0, 0).current == CYCLE_NONE);
}

static void test_one_to_two_gives_fresh_turn(void)
{
    setup();
    run(G, 1000000);                 /* green alone for ages */
    cycle_output_t o = run(G | R, 0);
    CHECK(o.current == GREEN);       /* stays on current, even though red is earlier */
    CHECK(o.next == RED);
    CHECK(!o.warning);
    CHECK(run(G | R, TURN - TICK).current == GREEN);
    CHECK(run(G | R, TICK).current == RED);
}

static void test_warning_window_and_flashes(void)
{
    setup();
    cycle_output_t o = run(R | G, TURN - WARN - TICK);
    CHECK(!o.warning && o.show == RED);

    /* Exactly ten flashes of the next colour, one per second, 150 ms each. */
    int flashes = 0;
    int flash_ticks = 0;
    bool was_flash = false;
    for (uint32_t t = 0; t < WARN; t += TICK) {
        o = cycle_update(&c, R | G, TICK);
        CHECK(o.current == RED);
        CHECK(o.warning);
        CHECK(o.next == GREEN);
        CHECK(o.show == (o.flash ? GREEN : RED));
        if (o.flash) {
            flash_ticks++;
            if (!was_flash) {
                flashes++;
            }
        }
        was_flash = o.flash;
    }
    CHECK(flashes == 10);
    CHECK(flash_ticks == 10 * (int)(FLASH / TICK));
    CHECK(!was_flash);               /* last flash is over before the change */

    o = cycle_update(&c, R | G, TICK);
    CHECK(o.current == GREEN && !o.warning && o.show == GREEN);
}

static void test_warning_follows_changed_next(void)
{
    setup();
    run(R | G | B, TURN - WARN / 2); /* mid-warning, next is green */
    CHECK(c.current == RED);
    cycle_output_t o = run(R | B, 0); /* green off: next becomes blue */
    CHECK(o.current == RED && o.warning && o.next == BLUE);

    bool saw_blue = false;
    for (uint32_t t = 0; t < 2000; t += TICK) {
        o = cycle_update(&c, R | B, TICK);
        CHECK(o.show == RED || o.show == BLUE);
        saw_blue |= o.show == BLUE;
    }
    CHECK(saw_blue);
    CHECK(run(R | B, WARN).current == BLUE);
}

static void test_warning_cancels_with_one_left(void)
{
    setup();
    run(R | G, TURN - WARN / 2);
    cycle_output_t o = run(R, 0);
    CHECK(o.current == RED && !o.warning && !o.flash && o.show == RED);
    o = run(R, TURN);
    CHECK(o.current == RED && !o.warning);
}

static void test_current_off_during_warning(void)
{
    setup();
    run(R | G | B, TURN - WARN / 2);
    cycle_output_t o = run(G | B, 0);
    CHECK(o.current == GREEN && !o.warning && !o.flash && o.show == GREEN);
    CHECK(run(G | B, TURN - WARN - TICK).warning == false);
    CHECK(run(G | B, TICK).warning == true);
}

static void test_warning_disabled(void)
{
    cycle_init(&c, TURN, 0, PERIOD, FLASH);
    cycle_update(&c, R | G, 0);
    for (uint32_t t = 0; t < TURN - TICK; t += TICK) {
        cycle_output_t o = cycle_update(&c, R | G, TICK);
        CHECK(!o.warning && !o.flash && o.show == RED);
    }
    CHECK(run(R | G, TICK).current == GREEN);
}

int main(void)
{
    test_none_is_off();
    test_single_holds_forever();
    test_off_to_on_starts_at_first_in_order();
    test_cycles_in_order_skipping_disabled();
    test_turn_is_exactly_turn_ms();
    test_toggling_other_colour_keeps_timer();
    test_current_switched_off_advances_with_fresh_turn();
    test_one_to_two_gives_fresh_turn();
    test_warning_window_and_flashes();
    test_warning_follows_changed_next();
    test_warning_cancels_with_one_left();
    test_current_off_during_warning();
    test_warning_disabled();
    printf("all cycle tests passed\n");
    return 0;
}
