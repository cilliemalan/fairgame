#include "cycle.h"

#define ALL_MASK ((1u << CYCLE_NUM_COLOURS) - 1u)

static int count_enabled(uint8_t mask)
{
    int n = 0;
    for (int i = 0; i < CYCLE_NUM_COLOURS; i++) {
        n += (mask >> i) & 1;
    }
    return n;
}

/* First enabled colour strictly after `from` in cycle order (wrapping).
 * `from` may be CYCLE_NONE, giving the first enabled colour overall. */
static int next_enabled(uint8_t mask, int from)
{
    for (int step = 1; step <= CYCLE_NUM_COLOURS; step++) {
        int i = (from + step) % CYCLE_NUM_COLOURS;
        if ((mask >> i) & 1) {
            return i;
        }
    }
    return CYCLE_NONE;
}

void cycle_init(cycle_t *c, uint32_t turn_ms, uint32_t warn_ms,
                uint32_t flash_period_ms)
{
    if (turn_ms == 0) {
        turn_ms = 1;
    }
    if (warn_ms > turn_ms) {
        warn_ms = turn_ms;
    }
    if (flash_period_ms == 0) {
        flash_period_ms = 1;
    }
    c->turn_ms = turn_ms;
    c->warn_ms = warn_ms;
    c->flash_period_ms = flash_period_ms;
    c->current = CYCLE_NONE;
    c->elapsed_ms = 0;
    c->enabled = 0;
    c->flashes = 0;
}

cycle_output_t cycle_update(cycle_t *c, uint8_t enabled, uint32_t dt_ms)
{
    enabled &= ALL_MASK;
    int count = count_enabled(enabled);
    int prev_count = count_enabled(c->enabled);

    if (count == 0) {
        c->current = CYCLE_NONE;
        c->elapsed_ms = 0;
    } else if (c->current == CYCLE_NONE) {
        /* Off -> on: start at the first enabled colour in cycle order. */
        c->current = next_enabled(enabled, CYCLE_NONE);
        c->elapsed_ms = 0;
    } else if (!((enabled >> c->current) & 1)) {
        /* Current colour switched off: advance now, fresh turn. */
        c->current = next_enabled(enabled, c->current);
        c->elapsed_ms = 0;
    } else if (count < 2 || prev_count < 2) {
        /* Not cycling, or cycling only just started: fresh turn. */
        c->elapsed_ms = 0;
    } else {
        c->elapsed_ms += dt_ms;
        if (c->elapsed_ms >= c->turn_ms) {
            c->current = next_enabled(enabled, c->current);
            c->elapsed_ms = 0;
        }
    }
    c->enabled = enabled;
    if (c->elapsed_ms == 0) {
        c->flashes = 0; /* fresh turn */
    }

    cycle_output_t out = {
        .current = c->current,
        .next = CYCLE_NONE,
        .warning = false,
        .flash = false,
    };

    if (count >= 2) {
        out.next = next_enabled(enabled, c->current);
        uint32_t warn_start = c->turn_ms - c->warn_ms;
        if (c->warn_ms > 0 && c->elapsed_ms >= warn_start) {
            out.warning = true;
            /* One flash at the start of each period of the warning window. */
            uint32_t due = (c->elapsed_ms - warn_start) / c->flash_period_ms + 1;
            if (due > c->flashes) {
                c->flashes = due;
                out.flash = true;
            }
        }
    }
    return out;
}
