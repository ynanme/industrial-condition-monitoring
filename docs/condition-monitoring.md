# Condition Monitoring

Condition monitoring consists of observing physical quantities to evaluate the operating condition of a machine.

The current implementation uses vibration measurements and simple threshold-based detection.

## Vibration level

The standard deviation measures how much acceleration varies around its mean.

A global vibration indicator is obtained by combining the standard deviations of the three axes:

```text
vibration_level_g = sqrt(std_x_g² + std_y_g² + std_z_g²)
```

This corresponds to the RMS magnitude of the mean-centered three-axis acceleration signal.

Unlike raw acceleration magnitude, this indicator excludes the constant acceleration component of each buffer, including stationary gravity.

## Normal operating baseline

A baseline describes the expected behavior of a machine under normal operating conditions.

Initial measurements on the fan test bench showed:

- significantly higher vibration levels during rotation;
- increased peak-to-peak acceleration;
- recurring dominant frequencies around 111 Hz, 223 Hz and 449 Hz.

A dominant frequency does not necessarily correspond to the rotational frequency of the machine.

```text
rotational_frequency = RPM / 60
harmonic_frequency   = n × rotational_frequency
blade_passing_freq   = blade_count × rotational_frequency
```

Several dominant frequencies may therefore be associated with normal operation.

The observed frequency relationship has not yet been mechanically confirmed.

## Machine states

The firmware defines three machine states:

- `IDLE`: no significant vibration activity.
- `RUNNING`: vibration activity without a confirmed anomaly.
- `ANOMALY`: persistent abnormal vibration behavior.

These states describe the observed vibration behavior rather than directly measuring machine rotation or identifying mechanical faults.

## Hysteresis

Using a single threshold for both startup and shutdown detection can cause repeated state transitions when the vibration level fluctuates around that threshold.

Two separate thresholds are therefore used:

```text
IDLE    ── vibration >= 0.01 g ──> RUNNING
RUNNING ── vibration <= 0.005 g ─> IDLE
```

Between these thresholds, the previous IDLE or RUNNING state is preserved.

This mechanism is called hysteresis and prevents state chattering.

## Vibration anomaly detection

Excessive vibration is detected when:

```text
vibration_level_g >= 0.25 g
```

However, vibration intensity alone does not describe the frequency composition of the signal.

Two signals may have similar vibration levels while containing very different frequency components.

## Spectral anomaly detection

The frequency-domain features are described in [FFT Analysis](fft-analysis.md).

The initial expected frequency bands are:

```text
100–120 Hz
210–235 Hz
430–465 Hz
```

A spectral anomaly is detected when all the following conditions are satisfied:

```text
vibration_level_g   >= 0.01 g
dominant_frequency  outside expected bands
dominant_magnitude  >= 0.01 g
peak_ratio          >= 10
```

Each condition serves a different purpose:

- Vibration level excludes low-activity conditions.
- Frequency identifies unusual spectral components.
- Magnitude ensures sufficient absolute amplitude.
- Peak ratio ensures sufficient prominence above the spectral background.

A high peak ratio alone is insufficient, particularly when the noise floor is very low.

## State classification

The candidate state is determined using the following priority:

```text
Vibration anomaly OR spectral anomaly
    → ANOMALY

Vibration level <= idle threshold
    → IDLE

Vibration level >= running threshold
OR previous state is ANOMALY
    → RUNNING

Otherwise
    → preserve previous state
```

Anomaly detection takes priority over ordinary activity classification.

## Temporal persistence

A single abnormal buffer does not necessarily indicate a persistent change in machine condition.

The firmware distinguishes:

- `candidate_state`: state proposed by the current buffer.
- `machine_state`: confirmed machine state.

A transition requires three consecutive processed buffers proposing the same new state.

```text
Candidate: RUNNING  ANOMALY  ANOMALY  ANOMALY
Confirmed: RUNNING  RUNNING  RUNNING  ANOMALY
```

With the current acquisition configuration:

```text
Buffer duration = 512 / 2000 = 256 ms

Confirmation window = 3 × 256
                    = 768 ms
```

Changing the candidate state resets the confirmation sequence.

## Shock detection

Standard deviation describes variations across an entire buffer, whereas peak-to-peak acceleration depends only on its extreme values.

```text
peak_to_peak = maximum - minimum

max_p2p_g = max(p2p_x_g, p2p_y_g, p2p_z_g)
```

A short acceleration excursion can significantly increase the peak-to-peak value without producing an equally large increase in standard deviation.

A potential shock is detected when:

```text
max_p2p_g >= 1.0 g
```

Shock detection is independent of state confirmation.

A shock represents an event, whereas a machine state represents a persistent condition.

## Condition reporting

```text
Time-domain features ──┐
                       ├──> State classification
Spectral features ─────┘           ↓
                           Temporal persistence
                                   ↓
                           Confirmed machine state

Maximum peak-to-peak ─────> Shock detection
```

The confirmed state, shock event and per-buffer anomaly indicators are transmitted together through the [Telemetry Protocol](telemetry-protocol.md).

## Design assumptions

The current thresholds and expected frequency bands are provisional parameters based on initial fan measurements.

Manual vibration tests validate the detection logic but do not establish its ability to diagnose actual mechanical faults.

The parameters must be adapted to the monitored equipment, sensor mounting and normal operating conditions.
