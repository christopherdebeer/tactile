/* Real sensor-frame signs: clockwise screen roll produces negative gyro Z. */
#include "afterword.h"
#include "board.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PI 3.14159265358979323846f
#define DEG (PI/180.0f)
static uint32_t clock_ms;
static float pose_roll, pose_pitch;
static aw_state_t state(void) { aw_state_t s; aw_state(&s); return s; }
static aw_frame_t frame(void) { aw_frame_t f; aw_frame(&f); return f; }

static void sample(float roll, float pitch, const float *gyro, float force, int ms) {
    float a[] = {-sinf(roll)*cosf(pitch)*force,
                  cosf(roll)*cosf(pitch)*force, sinf(pitch)*force};
    for (int t=0; t<ms; t+=20) {
        clock_ms += 20;
        aw_tick(clock_ms, a, gyro, true);
    }
    pose_roll=roll; pose_pitch=pitch;
}
static void hold(int ms) {
    const float g[]={0,0,0};
    sample(pose_roll, pose_pitch, g, 9.81f, ms);
}
static void move(float roll, float pitch, int ms) {
    float from=pose_roll, from_pitch=pose_pitch;
    int steps=ms/20;
    float velocity=(roll-from)/(ms*.001f);
    for(int i=1;i<=steps;i++) {
        float r=from+(roll-from)*i/steps;
        float p=from_pitch+(pitch-from_pitch)*i/steps;
        /* Pure Z roll; pitch motion uses a matching in-plane axis. */
        float pv=(pitch-from_pitch)/(ms*.001f);
        float g[]={-pv*cosf(r),-pv*sinf(r),-velocity};
        sample(r,p,g,9.81f,20);
    }
}
static void init(float roll, float pitch) {
    aw_init(440,false,clock_ms);
    pose_roll=roll; pose_pitch=pitch;
    hold(600);
    assert(state().orientation_ready);
    assert(state().rate_multiplier==0);
}
static void close_to(float actual, float expected, float tolerance) {
    assert(fabsf(actual-expected)<tolerance);
}
int main(void) {
    // Settling in a tilted pose captures it as centre; text is upright.
    init(0.4f,0.3f);
    assert(!strcmp(frame().word,"a"));
    close_to(frame().text_rotation_degrees,-0.4f/DEG,.26f);
    assert(state().word_index==0);
    hold(3000);
    assert(state().word_index==0);

    // Angle sets speed; holding does not accelerate and slow turns work.
    move(.4f+20*DEG,.3f,1000);
    hold(300);
    float rate=state().rate_multiplier;
    assert(rate>.5f && rate<.9f);
    hold(5000);
    close_to(state().rate_multiplier,rate,.01f);
    close_to(frame().text_rotation_degrees,-(.4f+20*DEG)/DEG,.26f);
    move(.4f,.3f,200);
    hold(100);
    assert(state().rate_multiplier==0);
    int stopped=state().word_index;
    hold(2000);
    assert(state().word_index==stopped);

    // Broad detent and hysteresis suppress tremor near centre.
    move(.4f+7*DEG,.3f,300); hold(300);
    assert(state().rate_multiplier==0);
    move(.4f+9*DEG,.3f,200); hold(300);
    assert(state().rate_multiplier>0);
    move(.4f+5*DEG,.3f,200); hold(300);
    assert(state().rate_multiplier==0);

    // Symmetric bounded forward/reverse; no focus or pitch navigation.
    move(.4f-35*DEG,.3f,400); hold(300);
    close_to(state().rate_multiplier,-3,.02f);
    move(.4f+35*DEG,.3f,500); hold(300);
    close_to(state().rate_multiplier,3,.02f);
    move(.4f,.3f,300); hold(300);
    stopped=state().word_index;
    move(.4f,.7f,400); hold(700);
    assert(state().word_index==stopped);

    // Stale or flat readings stop immediately; pickup recaptures neutral
    // without moving the current word.
    clock_ms+=20; aw_tick(clock_ms,NULL,NULL,false);
    assert(!state().orientation_ready && state().rate_multiplier==0);
    sample(0,PI/2,NULL,9.81f,600);
    assert(!state().orientation_ready);
    sample(-.7f,.2f,NULL,9.81f,600);
    assert(state().orientation_ready && state().rate_multiplier==0);
    assert(state().word_index==stopped);
    close_to(frame().text_rotation_degrees,.7f/DEG,.26f);

    // Deliberate centre capture retains the word; inversion changes the dial
    // only, never the direction of display stabilisation.
    aw_recentre(); hold(600);
    assert(state().word_index==stopped);
    aw_set_roll_inverted(true); hold(600);
    move(-.7f+20*DEG,.2f,300); hold(300);
    assert(state().rate_multiplier<0);
    close_to(frame().text_rotation_degrees,-(-.7f+20*DEG)/DEG,.26f);

    // Wrap across +/-pi follows the short rotation and stabilises the text.
    init(179*DEG,0);
    move(199*DEG,0,400); hold(300);
    close_to(state().roll_radians,20*DEG,.01f);
    close_to(frame().text_rotation_degrees,161,.26f);

    // Gyro prediction follows fast roll without low-pass display lag.
    init(0,0);
    move(30*DEG,0,100);
    close_to(state().roll_radians,30*DEG,.01f);
    close_to(frame().text_rotation_degrees,-30,.26f);
    // Translation invalidates rate, rather than becoming a dial command.
    sample(30*DEG,0,NULL,14,100);
    assert(state().rate_multiplier==0);
    // Long task gap also stops; never replay a backlog as a burst of words.
    float upright[]={0,9.81f,0};
    clock_ms+=500; aw_tick(clock_ms,upright,NULL,true);
    assert(!state().orientation_ready && state().rate_multiplier==0);

    // A little bias cannot integrate indefinitely against trusted gravity.
    init(0,0);
    const float bias[]={0,0,.01f};
    sample(0,0,bias,9.81f,30000);
    close_to(state().roll_radians,0,.01f);
    assert(state().rate_multiplier==0);
    assert(aw_set_pace_ms(150) && aw_set_pace_ms(2000));
    assert(!aw_set_pace_ms(149) && !aw_set_pace_ms(2001));
    assert(aw_fixation_index("garden")==2);

    // Board mounting: on pebble-01 an upright screen reads gravity on
    // sensor -X. Unmapped (0 turns) that drew the text 90 degrees
    // counter-clockwise, as observed on v0.7.0; one quarter turn is upright.
    const float raw_upright[]={-9.81f,0,0}, still[]={0,0,0};
    for (int turns=0; turns<4; turns++) {
        float a[3], g[3];
        tactile_imu_to_screen(raw_upright,a,turns);
        tactile_imu_to_screen(still,g,turns);
        aw_init(440,false,clock_ms);
        for (int t=0;t<600;t+=10) { clock_ms+=10; aw_tick(clock_ms,a,g,true); }
        float expected[]={-90,0,90,180};
        float actual=frame().text_rotation_degrees;
        if (turns==3) actual=fabsf(actual);
        close_to(actual,expected[turns],.26f);
    }
    // Every mount is a proper rotation about the screen normal: gyro z (the
    // dial axis) and the vector length are preserved, and four turns are
    // the identity.
    const float v[]={1.5f,-2.0f,3.0f};
    float r[3]={v[0],v[1],v[2]};
    for (int i=0;i<4;i++) {
        float next[3];
        tactile_imu_to_screen(r,next,1);
        close_to(next[2],v[2],1e-6f);
        close_to(hypotf(next[0],next[1]),hypotf(v[0],v[1]),1e-5f);
        memcpy(r,next,sizeof(r));
    }
    for (int i=0;i<3;i++) close_to(r[i],v[i],1e-6f);
    // Turning the casing clockwise about the screen normal still reads
    // forward through the mapping (the dial does not flip with the mount).
    aw_init(440,false,clock_ms);
    {
        float a[3], g[3], zero[3];
        tactile_imu_to_screen(raw_upright,a,1);
        tactile_imu_to_screen(still,zero,1);
        for (int t=0;t<600;t+=10) { clock_ms+=10; aw_tick(clock_ms,a,zero,true); }
        assert(state().orientation_ready);
        /* Clockwise as seen: positive roll, negative gyro z. */
        float angle=0, w=20*DEG/0.2f;
        for (int t=0;t<200;t+=10) {
            angle+=w*0.01f;
            float sensor_a[]={-9.81f*cosf(angle), -9.81f*sinf(angle), 0};
            float sensor_g[]={0,0,-w};
            tactile_imu_to_screen(sensor_a,a,1);
            tactile_imu_to_screen(sensor_g,g,1);
            clock_ms+=10; aw_tick(clock_ms,a,g,true);
        }
        for (int t=0;t<300;t+=10) {
            float sensor_a[]={-9.81f*cosf(angle), -9.81f*sinf(angle), 0};
            tactile_imu_to_screen(sensor_a,a,1);
            clock_ms+=10; aw_tick(clock_ms,a,zero,true);
        }
        assert(state().rate_multiplier>0);
        close_to(state().roll_radians,20*DEG,.01f);
    }
    puts("Direct dial, stabilisation, detent, pickup and board mounting passed");
}
