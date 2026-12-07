#include "lights.h"

#include <math.h>

#include "driver/ledc.h"
#include "esp_err.h"

#include "config.h"

#define PWM_MODE        LEDC_LOW_SPEED_MODE
#define PWM_TIMER       LEDC_TIMER_0
#define PWM_RESOLUTION  LEDC_TIMER_13_BIT
#define PWM_MAX_DUTY    ((1u << 13) - 1u)

static const int s_pins[LIGHTS_NUM_CHANNELS] = {
    PIN_LED_RED, PIN_LED_GREEN, PIN_LED_BLUE, PIN_LED_WHITE,
};

/* Levels are interpolated in perceptual space (0-255) and gamma corrected
 * on the way out, so fades look even. */
static float s_from[LIGHTS_NUM_CHANNELS];
static float s_now[LIGHTS_NUM_CHANNELS];
static float s_to[LIGHTS_NUM_CHANNELS];
static uint32_t s_fade_ms;
static uint32_t s_fade_elapsed_ms;
static uint32_t s_duty[LIGHTS_NUM_CHANNELS];

static uint32_t level_to_duty(float level)
{
    if (level <= 0.0f) {
        return 0;
    }
    if (level >= 255.0f) {
        return PWM_MAX_DUTY;
    }
    uint32_t duty = (uint32_t)(powf(level / 255.0f, PWM_GAMMA) * PWM_MAX_DUTY + 0.5f);
    /* Keep very dim but non-zero levels from rounding down to off. */
    return duty == 0 ? 1 : duty;
}

void lights_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = PWM_MODE,
        .timer_num = PWM_TIMER,
        .duty_resolution = PWM_RESOLUTION,
        .freq_hz = PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    for (int i = 0; i < LIGHTS_NUM_CHANNELS; i++) {
        ledc_channel_config_t channel = {
            .speed_mode = PWM_MODE,
            .channel = (ledc_channel_t)i,
            .timer_sel = PWM_TIMER,
            .gpio_num = s_pins[i],
            .duty = 0,
            .hpoint = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&channel));
    }
}

void lights_fade_to(const lights_colour_t *target, uint32_t fade_ms)
{
    for (int i = 0; i < LIGHTS_NUM_CHANNELS; i++) {
        s_from[i] = s_now[i];
        s_to[i] = target->level[i];
    }
    s_fade_ms = fade_ms;
    s_fade_elapsed_ms = 0;
}

void lights_tick(uint32_t dt_ms)
{
    s_fade_elapsed_ms += dt_ms;
    if (s_fade_elapsed_ms > s_fade_ms) {
        s_fade_elapsed_ms = s_fade_ms;
    }
    float t = s_fade_ms == 0 ? 1.0f : (float)s_fade_elapsed_ms / (float)s_fade_ms;

    for (int i = 0; i < LIGHTS_NUM_CHANNELS; i++) {
        s_now[i] = s_from[i] + (s_to[i] - s_from[i]) * t;
        uint32_t duty = level_to_duty(s_now[i]);
        if (duty != s_duty[i]) {
            s_duty[i] = duty;
            ledc_set_duty(PWM_MODE, (ledc_channel_t)i, duty);
            ledc_update_duty(PWM_MODE, (ledc_channel_t)i);
        }
    }
}
