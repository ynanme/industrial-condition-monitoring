#include <assert.h>
#include <stdio.h>

#include <math.h>

#include "signal_processing.h"


static void AssertNear(float actual, float expected, float tolerance)
{
    assert(fabsf(actual - expected) <= tolerance);
}


static void TestConstantSignal(void)
{
    static ADXL355_Buffer buffer = {0};

    ADXL355_Features features;
    SpectrumFeatures spectrum;

    for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
    {
        buffer.x[i] = 25600;
        buffer.y[i] = -51200;
        buffer.z[i] = 204800;
    }

    SignalProcessing_Process(&buffer, &features, &spectrum);

    const float tolerance = 1e-6f;

    AssertNear(features.mean_x_g, 0.1f, tolerance);
    AssertNear(features.mean_y_g, -0.2f, tolerance);
    AssertNear(features.mean_z_g, 0.8f, tolerance);

    AssertNear(features.std_x_g, 0.0f, tolerance);
    AssertNear(features.std_y_g, 0.0f, tolerance);
    AssertNear(features.std_z_g, 0.0f, tolerance);

    AssertNear(features.p2p_x_g, 0.0f, tolerance);
    AssertNear(features.p2p_y_g, 0.0f, tolerance);
    AssertNear(features.p2p_z_g, 0.0f, tolerance);

    AssertNear(features.vibration_level_g, 0.0f, tolerance);
    AssertNear(features.max_p2p_g, 0.0f, tolerance);

    AssertNear(spectrum.dominant_frequency_hz, 3.90625f, tolerance);
    AssertNear(spectrum.dominant_magnitude_g, 0.0f, tolerance);
    AssertNear(spectrum.noise_floor_g, 0.0f, tolerance);
    AssertNear(spectrum.peak_ratio, 0.0f, tolerance);
}


static void TestAlternatingSignal(void)
{
    static ADXL355_Buffer buffer = {0};

    ADXL355_Features features;
    SpectrumFeatures spectrum;

    for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
    {
        buffer.x[i] = (i % 2 == 0) ? 64000 : -64000;
        buffer.y[i] = (i % 2 == 0) ? 256000 : 0;
        buffer.z[i] = -256000;
    }

    SignalProcessing_Process(&buffer, &features, &spectrum);

    const float tolerance = 1e-6f;

    AssertNear(features.mean_x_g, 0.0f, tolerance);
    AssertNear(features.mean_y_g, 0.5f, tolerance);
    AssertNear(features.mean_z_g, -1.0f, tolerance);

    AssertNear(features.std_x_g, 0.25f, tolerance);
    AssertNear(features.std_y_g, 0.5f, tolerance);
    AssertNear(features.std_z_g, 0.0f, tolerance);

    AssertNear(features.p2p_x_g, 0.5f, tolerance);
    AssertNear(features.p2p_y_g, 1.0f, tolerance);
    AssertNear(features.p2p_z_g, 0.0f, tolerance);

    AssertNear(features.vibration_level_g, 0.559017f, tolerance);
    AssertNear(features.max_p2p_g, 1.0f, tolerance);
}


static void TestSinusoidalSignal(void)
{
    static ADXL355_Buffer buffer = {0};

    ADXL355_Features features;
    SpectrumFeatures spectrum;

    const float pi = 3.14159265358979323846f;
    const float frequency_hz = 125.0f;
    const float amplitude_g = 0.2f;
    const float offset_g = 0.5f;
    const float sample_rate_hz = 2000.0f;
    const float sensitivity = 256000.0f;

    for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
    {
        float phase = 2.0f * pi * frequency_hz * i / sample_rate_hz;
        float acceleration_g = offset_g + amplitude_g * sinf(phase);

        buffer.x[i] = (int32_t)lroundf(acceleration_g * sensitivity);
        buffer.y[i] = 0;
        buffer.z[i] = 0;
    }

    SignalProcessing_Process(&buffer, &features, &spectrum);

    AssertNear(features.mean_x_g, 0.5f, 1e-5f);
    AssertNear(features.std_x_g, 0.141421f, 1e-5f);
    AssertNear(features.p2p_x_g, 0.4f, 1e-5f);

    AssertNear(spectrum.dominant_frequency_hz, 125.0f, 1e-6f);
    AssertNear(spectrum.dominant_magnitude_g, 0.2f, 1e-4f);

    assert(spectrum.noise_floor_g >= 0.0f);
    assert(isfinite(spectrum.peak_ratio));
    assert(spectrum.peak_ratio > 100.0f);
}


static void TestFrequencyBandRestriction(void)
{
    static ADXL355_Buffer buffer = {0};

    ADXL355_Features features;
    SpectrumFeatures spectrum;

    const float pi = 3.14159265358979323846f;
    const float sample_rate_hz = 2000.0f;
    const float sensitivity = 256000.0f;

    for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
    {
        float t = i / sample_rate_hz;

        float acceleration_g =
            0.1f * sinf(2.0f * pi * 125.0f * t) +
            0.3f * sinf(2.0f * pi * 625.0f * t);

        buffer.x[i] = (int32_t)lroundf(acceleration_g * sensitivity);
        buffer.y[i] = 0;
        buffer.z[i] = 0;
    }

    SignalProcessing_Process(&buffer, &features, &spectrum);

    AssertNear(spectrum.dominant_frequency_hz, 125.0f, 1e-6f);
    AssertNear(spectrum.dominant_magnitude_g, 0.1f, 1e-4f);

    assert(spectrum.noise_floor_g > 0.0f);
    assert(isfinite(spectrum.peak_ratio));
    assert(spectrum.peak_ratio > 100.0f);
}


int main(void)
{
    if (!SignalProcessing_Init())
    {
        fprintf(stderr, "Signal processing initialization failed.\n");
        return 1;
    }

    TestConstantSignal();
    TestAlternatingSignal();
    TestSinusoidalSignal();
    TestFrequencyBandRestriction();

    printf("All signal processing tests passed.\n");

    return 0;
}
