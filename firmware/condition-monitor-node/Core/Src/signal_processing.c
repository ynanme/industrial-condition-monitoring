#include "signal_processing.h"

#include <math.h>
#include "arm_math.h"


#define PI_F 3.14159265358979323846f

#define ADXL355_SAMPLE_RATE_HZ 2000.0f
#define ADXL355_SENSITIVITY_LSB_PER_G 256000.0f

#define FFT_MAX_ANALYSIS_BIN 128


static float hann_window[ADXL355_BUFFER_SIZE];

static arm_rfft_fast_instance_f32 fft_instance;

static float fft_output[ADXL355_BUFFER_SIZE];
static float fft_input[ADXL355_BUFFER_SIZE];
static float fft_magnitude[ADXL355_BUFFER_SIZE / 2 + 1];
static float noise_work[FFT_MAX_ANALYSIS_BIN];

static float hann_coherent_gain;


static void InitHannWindow(void)
{
	hann_coherent_gain = 0.0f;
	for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
	{
		hann_window[i] = 0.5f * (1.0f - cosf(2 * PI_F * i / (ADXL355_BUFFER_SIZE - 1)));
		hann_coherent_gain += hann_window[i];
	}
	hann_coherent_gain /= ADXL355_BUFFER_SIZE;
}


bool SignalProcessing_Init(void)
{
    InitHannWindow();

    arm_status status =
        arm_rfft_fast_init_f32(&fft_instance, ADXL355_BUFFER_SIZE);

    return status == ARM_MATH_SUCCESS;
}


static void PrepareFFTInput(const ADXL355_Buffer *buffer, const ADXL355_Features *features)
{
	for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
	{
		fft_input[i] = (buffer->x[i] / ADXL355_SENSITIVITY_LSB_PER_G - features->mean_x_g) * hann_window[i];
	}
}


static void ComputeMagnitudeSpectrum(void)
{
	float scale = ADXL355_BUFFER_SIZE * hann_coherent_gain;

	fft_magnitude[0] = fabsf(fft_output[0]) / scale;

	for (int k = 1; k < ADXL355_BUFFER_SIZE / 2; k++)
	{
		float re = fft_output[2 * k];
		float im = fft_output[2 * k + 1];
		float raw_magnitude = sqrtf(re * re + im * im);

		fft_magnitude[k] = 2.0f * raw_magnitude / scale;
	}

	fft_magnitude[ADXL355_BUFFER_SIZE / 2] = fabsf(fft_output[1]) / scale;
}


static uint16_t FindDominantBin(void)
{
    uint16_t dominant_bin = 1;

    for (uint16_t i = 2; i <= FFT_MAX_ANALYSIS_BIN; i++)
    {
    	if (fft_magnitude[i] > fft_magnitude[dominant_bin])
    	{
    		dominant_bin = i;
    	}
    }

    return dominant_bin;
}


static float ComputeNoiseFloor(void)
{
    int n = FFT_MAX_ANALYSIS_BIN;

    for (int i = 0; i < n; i++)
    {
        noise_work[i] = fft_magnitude[i + 1];
    }

    for (int i = 1; i < n; i++)
    {
        float key = noise_work[i];
        int j = i - 1;

        while (j >= 0 && noise_work[j] > key)
        {
            noise_work[j + 1] = noise_work[j];
            j--;
        }

        noise_work[j + 1] = key;
    }

    return (noise_work[n / 2 - 1] + noise_work[n / 2]) / 2.0f;
}


static void ProcessBuffer(const ADXL355_Buffer *buffer, ADXL355_Features *features)
{
	int32_t min_x = buffer->x[0];
	int32_t max_x = buffer->x[0];
    int64_t sum_x = buffer->x[0];

	int32_t min_y = buffer->y[0];
	int32_t max_y = buffer->y[0];
    int64_t sum_y = buffer->y[0];

	int32_t min_z = buffer->z[0];
	int32_t max_z = buffer->z[0];
    int64_t sum_z = buffer->z[0];

    for (int i = 1; i < ADXL355_BUFFER_SIZE; i++)
    {
    	if (buffer->x[i] < min_x)
    	    min_x = buffer->x[i];
    	if (buffer->x[i] > max_x)
    	    max_x = buffer->x[i];
        sum_x += buffer->x[i];

    	if (buffer->y[i] < min_y)
			min_y = buffer->y[i];
		if (buffer->y[i] > max_y)
			max_y = buffer->y[i];
        sum_y += buffer->y[i];

		if (buffer->z[i] < min_z)
			min_z = buffer->z[i];
		if (buffer->z[i] > max_z)
			max_z = buffer->z[i];
        sum_z += buffer->z[i];
    }

    float mean_x_raw = (float)sum_x / ADXL355_BUFFER_SIZE;
    float mean_y_raw = (float)sum_y / ADXL355_BUFFER_SIZE;
    float mean_z_raw = (float)sum_z / ADXL355_BUFFER_SIZE;

    float squared_diff_sum_x = 0.0f;
    float squared_diff_sum_y = 0.0f;
    float squared_diff_sum_z = 0.0f;

    for (int i = 0; i < ADXL355_BUFFER_SIZE; i++)
    {
    	float diff_x = buffer->x[i] - mean_x_raw;
    	float diff_y = buffer->y[i] - mean_y_raw;
    	float diff_z = buffer->z[i] - mean_z_raw;
    	squared_diff_sum_x += diff_x * diff_x;
    	squared_diff_sum_y += diff_y * diff_y;
    	squared_diff_sum_z += diff_z * diff_z;
    }

    float std_x_raw = sqrtf(squared_diff_sum_x / ADXL355_BUFFER_SIZE);
    float std_y_raw = sqrtf(squared_diff_sum_y / ADXL355_BUFFER_SIZE);
    float std_z_raw = sqrtf(squared_diff_sum_z / ADXL355_BUFFER_SIZE);

    features->mean_x_g = mean_x_raw / ADXL355_SENSITIVITY_LSB_PER_G;
    features->mean_y_g = mean_y_raw / ADXL355_SENSITIVITY_LSB_PER_G;
    features->mean_z_g = mean_z_raw / ADXL355_SENSITIVITY_LSB_PER_G;

    features->std_x_g = std_x_raw / ADXL355_SENSITIVITY_LSB_PER_G;
    features->std_y_g = std_y_raw / ADXL355_SENSITIVITY_LSB_PER_G;
    features->std_z_g = std_z_raw / ADXL355_SENSITIVITY_LSB_PER_G;

    features->p2p_x_g = (max_x - min_x) / ADXL355_SENSITIVITY_LSB_PER_G;
    features->p2p_y_g = (max_y - min_y) / ADXL355_SENSITIVITY_LSB_PER_G;
    features->p2p_z_g = (max_z - min_z) / ADXL355_SENSITIVITY_LSB_PER_G;

    features->vibration_level_g = sqrtf(
        features->std_x_g * features->std_x_g +
        features->std_y_g * features->std_y_g +
        features->std_z_g * features->std_z_g
    );
    features->max_p2p_g = fmaxf(features->p2p_x_g, fmaxf(features->p2p_y_g, features->p2p_z_g));
}


void SignalProcessing_Process(
    const ADXL355_Buffer *buffer,
    ADXL355_Features *features,
    SpectrumFeatures *spectrum)
{
    ProcessBuffer(buffer, features);

    PrepareFFTInput(buffer, features);

    arm_rfft_fast_f32(&fft_instance, fft_input, fft_output, 0);

    ComputeMagnitudeSpectrum();

    uint16_t dominant_bin = FindDominantBin();

    spectrum->dominant_frequency_hz =
        dominant_bin * ADXL355_SAMPLE_RATE_HZ / ADXL355_BUFFER_SIZE;

    spectrum->dominant_magnitude_g = fft_magnitude[dominant_bin];

    spectrum->noise_floor_g = ComputeNoiseFloor();

    spectrum->peak_ratio = spectrum->noise_floor_g > 0.0f
        ? spectrum->dominant_magnitude_g / spectrum->noise_floor_g
        : 0.0f;

    if (!isfinite(spectrum->peak_ratio))
    {
        spectrum->peak_ratio = 0.0f;
    }
}
