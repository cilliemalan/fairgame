/*
 * Four-channel (R, G, B, W) PWM light output with software fades.
 */
#pragma once

#include <stdint.h>

#define LIGHTS_NUM_CHANNELS 4

typedef struct {
    uint8_t level[LIGHTS_NUM_CHANNELS]; /* red, green, blue, white; 0-255 perceptual */
} lights_colour_t;

void lights_init(void);

/* Start fading from whatever is showing now to `target` over fade_ms. */
void lights_fade_to(const lights_colour_t *target, uint32_t fade_ms);

/* Advance the running fade by dt_ms and update the PWM outputs. */
void lights_tick(uint32_t dt_ms);
