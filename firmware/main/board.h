#pragma once
/* AtomS3R: https://docs.m5stack.com/en/core/AtomS3R
 * INTERNAL SYS I2C: SCL=GPIO0, SDA=GPIO45 (BMI270 @ 0x68 + LP5562)
 * SCREEN BUTTON: GPIO41 (active low)
 * EXTERNAL GROVE: G1 white, G2 yellow, red 5V (NOT 3.3V)
 * LCD hardware revisions vary; M5GFX performs the panel probe.
 */
#define TACTILE_SYS_SCL 0
#define TACTILE_SYS_SDA 45
#define TACTILE_INTERNAL_I2C_PORT 1
#define TACTILE_BUTTON 41
#define TACTILE_BMI270_ADDR 0x68
#define TACTILE_BMI270_CHIP_ID 0x24

/* How the BMI270 sits under the LCD, as quarter turns about the screen
 * normal. The reader works in the screen frame (x right, y up the screen,
 * z toward the viewer); raw telemetry stays in the sensor frame.
 *
 * 0 assumed sensor +Y was screen-up: on pebble-01 the v0.7.0 text then sat
 * 90 degrees counter-clockwise, which puts screen-up along sensor -X. A turn
 * about z leaves gyro z (the dial) unchanged. USB `reader mount <0-3>`
 * overrides this per device without a rebuild. */
#define TACTILE_IMU_QUARTER_TURNS 1

/* Rotate an in-plane sensor vector into the screen frame. */
static inline void tactile_imu_to_screen(const float in[3], float out[3],
                                         int quarter_turns) {
    float x = in[0], y = in[1];
    switch (quarter_turns & 3) {
    case 1: out[0] = y;  out[1] = -x; break;
    case 2: out[0] = -x; out[1] = -y; break;
    case 3: out[0] = -y; out[1] = x;  break;
    default: out[0] = x; out[1] = y;  break;
    }
    out[2] = in[2];
}
