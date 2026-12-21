#include "telemetry.h"
#include <stdio.h>


#define MESSAGE_SCHEMA_VERSION 1U


int Telemetry_Build(
    char *msg,
    size_t capacity,
    uint32_t seq,
    uint32_t uptime_ms,
    const ADXL355_Features *features,
    const SpectrumFeatures *spectrum,
    const ConditionResult *condition,
    const TelemetryDiagnostics *diagnostics)
{
    return snprintf(msg, capacity,
        "{\"version\":%u,"
        "\"type\":\"telemetry\","
        "\"seq\":%lu,"
        "\"uptime_ms\":%lu,"
        "\"acceleration\":{"
            "\"x\":{\"mean_g\":%.6f,\"std_g\":%.6f,\"p2p_g\":%.6f},"
            "\"y\":{\"mean_g\":%.6f,\"std_g\":%.6f,\"p2p_g\":%.6f},"
            "\"z\":{\"mean_g\":%.6f,\"std_g\":%.6f,\"p2p_g\":%.6f}"
        "},"
        "\"spectrum\":{"
            "\"axis\":\"X\","
            "\"dominant_frequency_hz\":%.6f,"
            "\"dominant_magnitude_g\":%.6f,"
            "\"noise_floor_g\":%.6f,"
            "\"peak_ratio\":%.6f"
        "},"
        "\"condition\":{"
            "\"vibration_g\":%.6f,"
            "\"max_p2p_g\":%.6f,"
            "\"state\":\"%s\","
            "\"shock\":%s,"
            "\"vibration_anomaly\":%s,"
            "\"spectral_anomaly\":%s"
        "},"
        "\"diagnostics\":{"
            "\"dropped_buffers\":%lu,"
            "\"dma_start_failures\":%lu,"
            "\"spi_errors\":%lu,"
            "\"processing_time_us\":%.2f,"
            "\"serialization_errors\":%lu,"
            "\"transmission_errors\":%lu"
        "}}\r\n",

        MESSAGE_SCHEMA_VERSION,
        (unsigned long)seq,
        (unsigned long)uptime_ms,

        features->mean_x_g,
        features->std_x_g,
        features->p2p_x_g,

        features->mean_y_g,
        features->std_y_g,
        features->p2p_y_g,

        features->mean_z_g,
        features->std_z_g,
        features->p2p_z_g,

        spectrum->dominant_frequency_hz,
        spectrum->dominant_magnitude_g,
        spectrum->noise_floor_g,
        spectrum->peak_ratio,

        features->vibration_level_g,
        features->max_p2p_g,
        MachineStateToString(condition->state),
        condition->shock ? "true" : "false",
        condition->vibration_anomaly ? "true" : "false",
        condition->spectral_anomaly ? "true" : "false",

        (unsigned long)diagnostics->dropped_buffers,
        (unsigned long)diagnostics->dma_start_failures,
        (unsigned long)diagnostics->spi_errors,
        diagnostics->processing_time_us,
        (unsigned long)diagnostics->serialization_errors,
        (unsigned long)diagnostics->transmission_errors);
}


int Telemetry_BuildStatus(
    char *msg,
    size_t capacity,
    const char *event,
    uint32_t uptime_ms)
{
    return snprintf(msg, capacity,
        "{\"version\":%u,"
        "\"type\":\"status\","
        "\"uptime_ms\":%lu,"
        "\"event\":\"%s\"}\r\n",

        MESSAGE_SCHEMA_VERSION,
        (unsigned long)uptime_ms,
        event);
}
