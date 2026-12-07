# P1 telemetry protocol

Firmware 0.2.0 and later emits UTF-8 newline-delimited JSON (JSONL) over native USB
serial at 115200 baud. Send `stream on` to begin and `stream off` to stop.
Diagnostic text may share the serial connection, so collectors accept only
lines containing a valid JSON object.

## Observation record

```json
{"schema_version":1,"type":"observation","device_id":"d34238","role":"pebble-01","firmware_version":"0.7.1","sequence":790,"monotonic_us":9090090,"dropped":0,"acceleration_mps2":[0.708684,8.432379,4.384382],"angular_velocity_rps":[-0.001065,0.002131,0.0],"magnetic_field_ut":[30.0,5.0,2.0],"reader":{"ready":true,"roll_rad":0.12,"pitch_rad":-0.03,"rate":1.3,"text_rotation_rad":-0.4,"word_index":7,"dial_active":true,"mount_quarter_turns":1},"button":false,"capacitance":[],"pressure":[],"quality_flags":7}
```

Fields:

- `schema_version`: integer protocol version; currently `1`.
- `type`: `observation`.
- `device_id`: stable lower 24 bits of the factory MAC, encoded as six hex
  characters.
- `role`: locally assigned device role.
- `firmware_version`: build version.
- `sequence`: unsigned sample-attempt sequence. Gaps indicate unavailable
  samples or missed scheduling periods.
- `monotonic_us`: microseconds since device boot from the ESP monotonic timer.
- `dropped`: sequence slots missing since the previous emitted observation.
- `acceleration_mps2`: x/y/z acceleration in metres per second squared, in
  the BMI270's own sensor frame (never remapped).
- `angular_velocity_rps`: x/y/z angular velocity in radians per second, in the
  sensor frame.
- `magnetic_field_ut`: compensated x/y/z magnetic field in microtesla, or
  `null` when the BMM150 is unavailable.
- `reader`: optional reader state (firmware 0.7.1 and later; see the history
  below for earlier fields):
  - `ready`: a stable centre pose has been captured.
  - `roll_rad`, `pitch_rad`: screen-frame angles relative to that centre.
  - `rate`: signed angle-to-speed multiplier; negative reads backward and
    zero is paused.
  - `text_rotation_rad`: absolute text counter-rotation, independent of the
    centre and of dial inversion.
  - `word_index`: index into the fixed 25-word passage.
  - `dial_active`: outside the centre detent.
  - `mount_quarter_turns`: quarter turns from sensor to screen frame used by
    the reader (`board.h`, overridable by `reader mount`). Replaying raw
    samples through the reader must apply the same rotation.
- `button`: current active-low screen-button state.
- `capacitance`, `pressure`: reserved raw vectors, empty until later phases.
- `quality_flags`: bit mask: `0x01` acceleration valid, `0x02` gyro valid,
  `0x04` magnetometer valid, `0x08` sample follows a missed deadline.

The nominal rate is 100 Hz. Consumers must use timestamps rather than assuming
perfect cadence.

## Marker record

The USB command `mark <label>` emits:

```json
{"schema_version":1,"type":"marker","device_id":"d34238","role":"pebble-01","firmware_version":"0.2.0","sequence":812,"monotonic_us":9315000,"provenance":"usb-console","label":"roll-left"}
```

Labels are 1-48 ASCII letters, digits, `.`, `_`, or `-`. A recorder stores
observation and marker JSON unchanged.

## Derived stream

Interpretation never mutates the raw capture. The P1 reference interpreter
maps button edges to separate `button-clutch/1` intention records. Running
`tools/replay.py` over the same JSONL must produce byte-identical transition
records to those produced during capture.

Schema additions remain optional within version 1. Removing fields, changing
units or changing field meaning requires a new `schema_version`.

## Reader field history

The `reader` object is optional diagnostic state, not part of the immutable raw
observation, so its fields follow the firmware experiment:

- 0.6.x: retained-pace recogniser with `roll_active`, `roll_armed`,
  `tilt_latched`, `focused`, `tutorial_active`, `tutorial_complete`,
  `tutorial_stage`.
- 0.7.0: direct dial; same fields as 0.6 (most constant) plus
  `text_rotation_rad` and `word_index`. The reader assumed sensor +Y was
  screen-up, which put the text 90° counter-clockwise on the device.
- 0.7.1: drops the constant legacy fields; adds `dial_active` and
  `mount_quarter_turns`; the reader now ticks at 100 Hz in the sensor task on
  each sample's timestamp.

Consumers should key reader interpretation on `firmware_version`. The replay
CLI still replays button transitions, not the dial engine.
