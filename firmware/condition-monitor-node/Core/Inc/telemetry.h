#ifndef INC_TELEMETRY_H_
#define INC_TELEMETRY_H_

#include <stddef.h>
#include <stdint.h>

#include "signal_processing.h"
#include "condition_monitoring.h"


typedef struct {
    uint32_t dropped_buffers;
    uint32_t dma_start_failures;
    uint32_t spi_errors;
    float processing_time_us;
    uint32_t serialization_errors;
    uint32_t transmission_errors;
} TelemetryDiagnostics;


int Telemetry_Build(
    char *msg,
    size_t capacity,
    uint32_t seq,
    uint32_t uptime_ms,
    const ADXL355_Features *features,
    const SpectrumFeatures *spectrum,
    const ConditionResult *condition,
    const TelemetryDiagnostics *diagnostics
);


int Telemetry_BuildStatus(
    char *msg,
    size_t capacity,
    const char *event,
    uint32_t uptime_ms
);


#endif
