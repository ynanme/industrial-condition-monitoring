# Industrial Condition Monitoring System

An end-to-end embedded condition monitoring system for industrial equipment.

The project aims to explore the design of a complete condition monitoring
system, from real-time sensor acquisition on an STM32 microcontroller to an
Embedded Linux edge gateway and cloud-based monitoring.

## Hardware

- STM32 NUCLEO-F401RE
- Analog Devices EVAL-ADXL355-PMDZ 3-axis accelerometer

## Current features

- Continuous three-axis acceleration acquisition at 2 kHz using SPI and DMA
- Double buffering with overrun detection
- Time-domain signal features: mean, standard deviation and peak-to-peak
- Frequency-domain analysis using a 512-point FFT
- Machine state classification with hysteresis and temporal persistence
- Vibration and spectral anomaly detection
- Independent shock detection
- Versioned NDJSON telemetry over UART
- Acquisition, processing and communication diagnostics

## Documentation

- [FFT Analysis](docs/fft-analysis.md)
- [Condition Monitoring](docs/condition-monitoring.md)
- [Telemetry Protocol](docs/telemetry-protocol.md)
- [Learning Log](docs/learning-log.md)

## Status

- **V0 — STM32 foundations:** completed
- **V1 — ADXL355 sensor acquisition:** completed
- **V2 — Real-time acquisition and signal processing:** completed
- **V3 — Firmware robustness:** in progress
