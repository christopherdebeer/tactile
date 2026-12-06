#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The direct speed dial: one passage, read by turning the screen.
 *
 * Inputs are in the SCREEN frame: x right, y up the screen, z out of it
 * toward the reader. Mapping the IMU's own axes into that frame is the
 * board's job (board.h), not this module's. */

typedef struct {
    char word[22];
    char hint[22];
    char status[22];
    float text_rotation_degrees;
} aw_frame_t;

typedef struct {
    float roll_radians;          /* relative to the captured centre */
    float pitch_radians;         /* relative to the captured centre */
    float rate_multiplier;       /* signed words-per-pace, 0 when paused */
    float text_rotation_radians; /* absolute, independent of centre */
    int word_index;
    bool orientation_ready;      /* centre captured and estimate valid */
    bool dial_active;            /* outside the centre detent */
} aw_state_t;

/* Owned by one task: call everything below from the task that ticks. */
void aw_init(int pace_ms, bool invert_roll, uint32_t now_ms);
void aw_tick(uint32_t now_ms, const float acceleration_mps2[3],
             const float angular_velocity_rps[3], bool sensor_live);
void aw_frame(aw_frame_t *frame);
void aw_state(aw_state_t *state);
void aw_recentre(void);

bool aw_set_pace_ms(int pace_ms);
int aw_pace_ms(void);
void aw_set_roll_inverted(bool inverted);
bool aw_roll_inverted(void);
int aw_fixation_index(const char *word);
