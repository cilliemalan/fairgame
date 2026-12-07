/*
 * Fair Game board and behaviour constants. Tweak here.
 */
#pragma once

#include "sdkconfig.h"

/* MOSFET gate outputs (active high). */
#define PIN_LED_RED    26
#define PIN_LED_GREEN  27
#define PIN_LED_BLUE   25
#define PIN_LED_WHITE  14

/* Toggle switches: switch closes the pin to GND = colour enabled.
 * Header H2 pins 8, 9, 11, 12 (GND is on pin 7). */
#define PIN_SW_RED     19
#define PIN_SW_GREEN   18
#define PIN_SW_BLUE    17
#define PIN_SW_YELLOW  16

/*
 * What each colour looks like, as {red, green, blue, white} channel levels.
 * 0-255, perceptual brightness (gamma corrected before it reaches the PWM),
 * so 128 looks about half as bright as 255.
 *
 * The white LED is much brighter than the others; keep its values low if
 * you mix it in.
 */
#define COLOUR_RED     {255,   0,   0,   0}
#define COLOUR_GREEN   {  0, 255,   0,   0}
#define COLOUR_BLUE    {  0,   0, 255,   0}
#define COLOUR_YELLOW  {255, 140,   0,   0}

/* Timing. Turn and warning lengths come from menuconfig ("Fair Game"). */
#define TURN_MS          (CONFIG_FAIRGAME_TURN_SECONDS * 1000u)
#define WARNING_MS       (CONFIG_FAIRGAME_WARNING_SECONDS * 1000u)
#define FLASH_PERIOD_MS  1000u  /* one warning flash per second */
#define FLASH_ON_MS      150u   /* how long a flash shows the next colour */
#define FADE_MS          1000u  /* colour change, fade on, fade off */
#define FLASH_FADE_MS    30u    /* ramp in and out of a warning flash */
#define RAINBOW_MS       1000u  /* power-up rainbow sweep; 0 disables it */

#define TICK_MS          10u    /* main loop period */
#define DEBOUNCE_MS      50u    /* switch must be stable this long */

/* PWM. */
#define PWM_FREQ_HZ      5000
#define PWM_GAMMA        2.2f
