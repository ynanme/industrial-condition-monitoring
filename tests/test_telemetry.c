#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "telemetry.h"


static void TestStatusMessage(void)
{
    char msg[128];

    const char *expected =
        "{\"version\":1,\"type\":\"status\","
        "\"uptime_ms\":42,\"event\":\"BOOT\"}\r\n";

    int len = Telemetry_BuildStatus(
        msg,
        sizeof(msg),
        "BOOT",
        42U
    );

    assert(strcmp(msg, expected) == 0);
    assert(len == (int)strlen(expected));
}


static void TestTelemetryMessage(void)
{
    char msg[1024];

    const ADXL355_Features features = {
        .mean_x_g = -0.5f,
        .mean_y_g = 0.25f,
        .mean_z_g = 0.75f,

        .std_x_g = 0.125f,
        .std_y_g = 0.0625f,
        .std_z_g = 0.03125f,

        .p2p_x_g = 1.0f,
        .p2p_y_g = 0.5f,
        .p2p_z_g = 0.25f,

        .vibration_level_g = 0.25f,
        .max_p2p_g = 1.0f
    };

    const SpectrumFeatures spectrum = {
        .dominant_frequency_hz = 125.0f,
        .dominant_magnitude_g = 0.125f,
        .noise_floor_g = 0.015625f,
        .peak_ratio = 8.0f
    };

    const ConditionResult condition = {
        .state = MACHINE_STATE_ANOMALY,
        .shock = true,
        .vibration_anomaly = true,
        .spectral_anomaly = false
    };

    const TelemetryDiagnostics diagnostics = {
        .dropped_buffers = 1U,
        .dma_start_failures = 2U,
        .spi_errors = 3U,
        .processing_time_us = 6500.25f,
        .serialization_errors = 4U,
        .transmission_errors = 5U
    };

    const char *expected =
        "{\"version\":1,"
        "\"type\":\"telemetry\","
        "\"seq\":7,"
        "\"uptime_ms\":1800,"
        "\"acceleration\":{"
            "\"x\":{\"mean_g\":-0.500000,\"std_g\":0.125000,\"p2p_g\":1.000000},"
            "\"y\":{\"mean_g\":0.250000,\"std_g\":0.062500,\"p2p_g\":0.500000},"
            "\"z\":{\"mean_g\":0.750000,\"std_g\":0.031250,\"p2p_g\":0.250000}"
        "},"
        "\"spectrum\":{"
            "\"axis\":\"X\","
            "\"dominant_frequency_hz\":125.000000,"
            "\"dominant_magnitude_g\":0.125000,"
            "\"noise_floor_g\":0.015625,"
            "\"peak_ratio\":8.000000"
        "},"
        "\"condition\":{"
            "\"vibration_g\":0.250000,"
            "\"max_p2p_g\":1.000000,"
            "\"state\":\"ANOMALY\","
            "\"shock\":true,"
            "\"vibration_anomaly\":true,"
            "\"spectral_anomaly\":false"
        "},"
        "\"diagnostics\":{"
            "\"dropped_buffers\":1,"
            "\"dma_start_failures\":2,"
            "\"spi_errors\":3,"
            "\"processing_time_us\":6500.25,"
            "\"serialization_errors\":4,"
            "\"transmission_errors\":5"
        "}}\r\n";

    int len = Telemetry_Build(
        msg,
        sizeof(msg),
        7U,
        1800U,
        &features,
        &spectrum,
        &condition,
        &diagnostics
    );

    assert(len == (int)strlen(expected));
    assert(strcmp(msg, expected) == 0);
}


static void TestExactFit(void)
{
    const char expected[] =
        "{\"version\":1,\"type\":\"status\","
        "\"uptime_ms\":42,\"event\":\"BOOT\"}\r\n";

    char msg[sizeof(expected)];

    int len = Telemetry_BuildStatus(
        msg, sizeof(msg), "BOOT", 42U
    );

    assert(len == (int)sizeof(msg) - 1);
    assert(strcmp(msg, expected) == 0);
}


static void TestTruncation(void)
{
    const char expected[] =
        "{\"version\":1,\"type\":\"status\","
        "\"uptime_ms\":42,\"event\":\"BOOT\"}\r\n";

    char msg[16];

    memset(msg, 'X', sizeof(msg));

    int len = Telemetry_BuildStatus(
        msg, 8U, "BOOT", 42U
    );

    assert(len == (int)strlen(expected));
    assert(strncmp(msg, expected, 7U) == 0);
    assert(msg[7] == '\0');

    for (size_t i = 8U; i < sizeof(msg); i++)
    {
        assert(msg[i] == 'X');
    }
}


static void TestZeroCapacity(void)
{
    int len = Telemetry_BuildStatus(
        NULL, 0U, "BOOT", 42U
    );

    const char *expected =
        "{\"version\":1,\"type\":\"status\","
        "\"uptime_ms\":42,\"event\":\"BOOT\"}\r\n";

    assert(len == (int)strlen(expected));
}


static void TestSingleByteCapacity(void)
{
    char msg[1] = {'X'};

    int len = Telemetry_BuildStatus(
        msg, sizeof(msg), "BOOT", 42U
    );

    assert(len > 0);
    assert(msg[0] == '\0');
}


static void TestMaximumUptime(void)
{
    char msg[128];

    const char *expected =
        "{\"version\":1,\"type\":\"status\","
        "\"uptime_ms\":4294967295,\"event\":\"BOOT\"}\r\n";

    int len = Telemetry_BuildStatus(
        msg, sizeof(msg), "BOOT", UINT32_MAX
    );

    assert(len == (int)strlen(expected));
    assert(strcmp(msg, expected) == 0);
}


int main(void)
{
    TestStatusMessage();
    TestTelemetryMessage();
    TestExactFit();
    TestTruncation();
    TestZeroCapacity();
    TestSingleByteCapacity();
    TestMaximumUptime();

    printf("All telemetry tests passed.\n");

    return 0;
}
