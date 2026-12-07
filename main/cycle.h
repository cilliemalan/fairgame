/*
 * Fair Game cycle logic.
 *
 * Pure C, no ESP-IDF dependencies, so it can be unit tested on the host
 * (see test/). Feed it the debounced switch states and elapsed time; it says
 * which colour to show.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define CYCLE_NUM_COLOURS 4
#define CYCLE_NONE (-1)

typedef struct {
    uint32_t turn_ms;        /* full length of a turn, including the warning */
    uint32_t warn_ms;        /* warning window at the end of a turn */
    uint32_t flash_period_ms; /* one warning flash per this period */

    int current;             /* colour whose turn it is, or CYCLE_NONE */
    uint32_t elapsed_ms;     /* time into the current turn */
    uint8_t enabled;         /* switch mask seen on the previous update */
    uint32_t flashes;        /* warning flashes fired so far this turn */
} cycle_t;

typedef struct {
    int current;   /* colour whose turn it is, or CYCLE_NONE if all off */
    int next;      /* colour that follows, or CYCLE_NONE if not cycling */
    bool warning;  /* in the warning window at the end of the turn */
    bool flash;    /* a warning flash starts now: true for one update per
                    * flash period. Jump to `next`, then ramp back to
                    * `current`. */
} cycle_output_t;

void cycle_init(cycle_t *c, uint32_t turn_ms, uint32_t warn_ms,
                uint32_t flash_period_ms);

/*
 * Advance by dt_ms with the given switch mask (bit i set = colour i enabled).
 * Colours cycle in index order, skipping disabled ones.
 */
cycle_output_t cycle_update(cycle_t *c, uint8_t enabled, uint32_t dt_ms);
