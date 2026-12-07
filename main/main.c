/*
 * Fair Game: four toggle switches pick which colours take turns on the light.
 */
#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "config.h"
#include "cycle.h"
#include "lights.h"

static const char *TAG = "fairgame";

/* Cycle order: red, green, blue, yellow. */
static const char *const s_names[CYCLE_NUM_COLOURS] = {"red", "green", "blue", "yellow"};
static const int s_switch_pins[CYCLE_NUM_COLOURS] = {
    PIN_SW_RED, PIN_SW_GREEN, PIN_SW_BLUE, PIN_SW_YELLOW,
};
static const lights_colour_t s_colours[CYCLE_NUM_COLOURS] = {
    {COLOUR_RED}, {COLOUR_GREEN}, {COLOUR_BLUE}, {COLOUR_YELLOW},
};
static const lights_colour_t s_off = {{0, 0, 0, 0}};

static const char *colour_name(int colour)
{
    return colour == CYCLE_NONE ? "off" : s_names[colour];
}

static void switches_init(void)
{
    for (int i = 0; i < CYCLE_NUM_COLOURS; i++) {
        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << s_switch_pins[i],
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&cfg));
    }
}

/* Raw switch mask: bit i set = switch i closed (pin low). */
static uint8_t switches_read_raw(void)
{
    uint8_t mask = 0;
    for (int i = 0; i < CYCLE_NUM_COLOURS; i++) {
        if (gpio_get_level(s_switch_pins[i]) == 0) {
            mask |= 1u << i;
        }
    }
    return mask;
}

/* Debounced switch mask: a switch changes only after reading the new level
 * for DEBOUNCE_MS without interruption. */
static uint8_t switches_read(uint32_t dt_ms)
{
    static bool primed;
    static uint8_t stable;
    static uint32_t differing_ms[CYCLE_NUM_COLOURS];

    uint8_t raw = switches_read_raw();
    if (!primed) {
        primed = true;
        stable = raw;
        return stable;
    }
    for (int i = 0; i < CYCLE_NUM_COLOURS; i++) {
        uint8_t bit = 1u << i;
        if ((raw & bit) == (stable & bit)) {
            differing_ms[i] = 0;
        } else {
            differing_ms[i] += dt_ms;
            if (differing_ms[i] >= DEBOUNCE_MS) {
                stable ^= bit;
                differing_ms[i] = 0;
            }
        }
    }
    return stable;
}

/* Power-up greeting: sweep the hue wheel from red round to violet. */
static void startup_rainbow(void)
{
    const uint32_t hue_span = 300; /* degrees: red, yellow, green, cyan, blue, violet */

    for (uint32_t t = 0; t < RAINBOW_MS; t += TICK_MS) {
        uint32_t hue = t * hue_span / RAINBOW_MS;
        uint32_t sector = hue / 60;
        uint8_t rise = (uint8_t)((hue % 60) * 255 / 60);
        uint8_t fall = 255 - rise;
        lights_colour_t c = {{0, 0, 0, 0}};

        switch (sector) {
        case 0: c.level[0] = 255;  c.level[1] = rise; break;
        case 1: c.level[0] = fall; c.level[1] = 255;  break;
        case 2: c.level[1] = 255;  c.level[2] = rise; break;
        case 3: c.level[1] = fall; c.level[2] = 255;  break;
        default: c.level[0] = rise; c.level[2] = 255; break;
        }
        lights_fade_to(&c, 0);
        lights_tick(0);
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));
    }
    /* Fade out from the last colour; the main loop takes over from here and
     * crossfades to the first turn instead if any switch is on. */
    lights_fade_to(&s_off, FADE_MS);
}

void app_main(void)
{
    /* The default log level is WARN to keep start-up quick (see
     * sdkconfig.defaults); our own messages are still wanted. */
    esp_log_level_set(TAG, ESP_LOG_INFO);

    lights_init();
    startup_rainbow();
    switches_init();
    vTaskDelay(pdMS_TO_TICKS(20)); /* let the pull-ups settle before the first read */

    cycle_t cycle;
    cycle_init(&cycle, TURN_MS, WARNING_MS, FLASH_PERIOD_MS);

    ESP_LOGI(TAG, "turn %us, warning %us",
             (unsigned)(TURN_MS / 1000), (unsigned)(WARNING_MS / 1000));

    cycle_output_t prev = {.current = CYCLE_NONE, .next = CYCLE_NONE};
    uint8_t prev_switches = 0;
    int64_t last_us = esp_timer_get_time();
    TickType_t wake = xTaskGetTickCount();

    while (true) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(TICK_MS));

        /* Measure real elapsed time so turn length doesn't drift with tick jitter. */
        int64_t now_us = esp_timer_get_time();
        uint32_t dt_ms = (uint32_t)((now_us - last_us) / 1000);
        last_us += (int64_t)dt_ms * 1000;

        uint8_t switches = switches_read(dt_ms);
        cycle_output_t out = cycle_update(&cycle, switches, dt_ms);

        if (switches != prev_switches) {
            ESP_LOGI(TAG, "switches: red=%d green=%d blue=%d yellow=%d",
                     switches & 1, (switches >> 1) & 1, (switches >> 2) & 1, (switches >> 3) & 1);
        }
        if (out.current != prev.current) {
            ESP_LOGI(TAG, "now %s", colour_name(out.current));
        }
        if (out.warning && !prev.warning) {
            ESP_LOGI(TAG, "warning: %s is next", colour_name(out.next));
        }

        const lights_colour_t *current =
            out.current == CYCLE_NONE ? &s_off : &s_colours[out.current];
        if (out.flash) {
            /* Warning flash: jump straight to the next colour and hold it for
             * this tick, then ramp back to the current colour until the next
             * flash (or the turn change) takes over. */
            lights_fade_to(&s_colours[out.next], 0);
            lights_tick(0);
            lights_fade_to(current, FLASH_PERIOD_MS);
        } else {
            if (out.current != prev.current) {
                lights_fade_to(current, FADE_MS);
            }
            lights_tick(dt_ms);
        }

        prev = out;
        prev_switches = switches;
    }
}
