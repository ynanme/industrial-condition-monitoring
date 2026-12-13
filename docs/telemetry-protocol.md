# Telemetry Protocol

## Serialization and message framing

Serialization converts internal data structures into a representation suitable for storage or transmission. Deserialization performs the reverse operation.

Common serialization formats include:

- CSV: compact but dependent on an agreed field order.
- JSON: explicit field names, native types and nested structures.
- Binary formats: compact but require dedicated encoding and decoding.

JSON was selected for its readability, flexibility and ease of integration with external systems.

UART transmits a continuous stream of bytes without preserving message boundaries. A framing mechanism is therefore required.

NDJSON (Newline Delimited JSON) represents each message as a complete JSON object followed by a newline:

```json
{"seq":1,"state":"IDLE"}
{"seq":2,"state":"RUNNING"}
{"seq":3,"state":"ANOMALY"}
```

The firmware uses CRLF (`\r\n`) as its message delimiter.

## Transport configuration

The UART configuration is described in [UART Basics](uart-basics.md).

- Baud rate: 115200.
- Configuration: 8N1.
- Flow control: none.

With 8N1, each transmitted byte requires 10 bits.

```
Transmission time = message size × 10 / baud rate
```

A 680-byte message requires approximately 59 ms of transmission, representing about 23% of the nominal 256 ms acquisition window.

## Message types

Two message types share the same communication channel:

- `telemetry`: periodic measurements and diagnostics.
- `status`: firmware lifecycle events.

Common fields:

- `version`: communication schema version, independent of the firmware version.
- `type`: message category.
- `uptime_ms`: system uptime at message construction, obtained from `HAL_GetTick()`.

The uptime is relative to startup, not an absolute timestamp. Its 32-bit counter wraps around after approximately 49.7 days.

## Telemetry message

One telemetry message is generated per processed acquisition buffer.

```json
{
    "version": 1,
    "type": "telemetry",
    "seq": 1,
    "uptime_ms": 264,
    "acceleration": {
        "x": {"mean_g": -0.482380, "std_g": 0.000415, "p2p_g": 0.002867},
        "y": {"mean_g": -0.014169, "std_g": 0.000404, "p2p_g": 0.002621},
        "z": {"mean_g": 0.876134, "std_g": 0.000553, "p2p_g": 0.003852}
    },
    "spectrum": {
        "axis": "X",
        "dominant_frequency_hz": 27.343750,
        "dominant_magnitude_g": 0.000204,
        "noise_floor_g": 0.000042,
        "peak_ratio": 4.912460
    },
    "condition": {
        "vibration_g": 0.000801,
        "max_p2p_g": 0.003852,
        "state": "IDLE",
        "shock": false,
        "vibration_anomaly": false,
        "spectral_anomaly": false
    },
    "diagnostics": {
        "dropped_buffers": 0,
        "dma_start_failures": 0,
        "spi_errors": 0,
        "processing_time_us": 6830.62,
        "serialization_errors": 0,
        "transmission_errors": 0
    }
}
```

The message is formatted here for readability but transmitted on a single line.

Measurements and diagnostics are grouped within the same message to simplify data correlation.

### Sequence number

`seq` identifies processed buffers and resets upon MCU restart.

Sequence gaps indicate missing telemetry messages, not necessarily acquisition buffer losses. Buffers dropped before processing do not receive a sequence number.

### Signal features

Acceleration features contain the mean, standard deviation and peak-to-peak acceleration for each axis.

Spectral features are computed on the X axis over FFT bins 1–128 (approximately 3.91–500 Hz).

See [FFT Analysis](fft-analysis.md).

Invalid peak ratios are represented as zero.

### Condition monitoring

The condition object contains:

- `vibration_g`: combined standard deviation across the three axes.
- `max_p2p_g`: maximum peak-to-peak acceleration across the three axes.
- `state`: confirmed machine condition (`IDLE`, `RUNNING`, `ANOMALY`).
- `shock`: instantaneous excessive acceleration excursion.
- `vibration_anomaly`: excessive vibration indicator.
- `spectral_anomaly`: unusual spectral component indicator.

State transitions require three consecutive buffers proposing the same new state.

Anomaly indicators describe the current buffer, whereas the machine state represents a confirmed condition. Shock detection is independent of state confirmation.

See [Condition Monitoring](condition-monitoring.md) for the classification and detection logic.

### Diagnostics

Diagnostic error counters are cumulative and reset upon MCU restart.

`processing_time_us` measures signal processing and condition evaluation, excluding serialization and transmission.

## Status messages

Status messages report firmware events independently of acquisition buffers.

```json
{"version":1,"type":"status","uptime_ms":1,"event":"BOOT"}
{"version":1,"type":"status","uptime_ms":6,"event":"ADXL355_INITIALIZED"}
```

Supported events:

- `BOOT`
- `ADXL355_INITIALIZED`
- `ADXL355_INIT_FAILED`

Status messages do not contain a sequence number.

## Firmware implementation

Message construction and transmission are separate responsibilities.

```text
BuildTelemetry() ──┐
                   ├──> SendMessage() ──> UART
BuildStatus() ─────┘
```

Both builders serialize data using `snprintf()` into a shared 1024-byte buffer owned by `main()`.

Static allocation keeps the buffer off the stack while preserving its local scope.

### Bounds checking

`snprintf()` returns the number of characters required, excluding the terminating null character, even when the output is truncated.

The returned length must therefore be validated before transmission:

```c
if (len <= 0 || (size_t)len >= capacity)
{
    message_serialization_error_count++;
    return;
}
```

This prevents out-of-bounds reads and transmission of truncated messages.

UART transmission uses a bounded timeout of 150 ms. Serialization and transmission errors are counted separately.

## Linux reception

Configure the serial interface:

```bash
stty -F /dev/ttyACM0 115200 cs8 -cstopb -parenb raw -echo -ixon -ixoff -crtscts
```

Parse incoming messages independently:

```bash
jq -Rc --unbuffered 'try fromjson catch {"parse_error": .}' < /dev/ttyACM0
```

Line-based parsing allows the receiver to recover from malformed or incomplete messages without interrupting the entire stream.
