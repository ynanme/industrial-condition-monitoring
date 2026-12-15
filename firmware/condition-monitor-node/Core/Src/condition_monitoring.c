#include "condition_monitoring.h"


#define VIBRATION_IDLE_THRESHOLD_G     0.005f
#define VIBRATION_RUNNING_THRESHOLD_G  0.01f
#define VIBRATION_ANOMALY_THRESHOLD_G  0.25f
#define STATE_CONFIRMATION_BUFFERS     3U

#define P2P_SHOCK_THRESHOLD_G 1.0f

#define SPECTRAL_MIN_MAGNITUDE_G 0.01f
#define SPECTRAL_MIN_PEAK_RATIO 10.0f

#define EXPECTED_BAND_1_MIN_HZ 100.0f
#define EXPECTED_BAND_1_MAX_HZ 120.0f

#define EXPECTED_BAND_2_MIN_HZ 210.0f
#define EXPECTED_BAND_2_MAX_HZ 235.0f

#define EXPECTED_BAND_3_MIN_HZ 430.0f
#define EXPECTED_BAND_3_MAX_HZ 465.0f


void ConditionMonitor_Init(ConditionMonitor *monitor)
{
    monitor->machine_state = MACHINE_STATE_IDLE;
    monitor->previous_candidate_state = MACHINE_STATE_IDLE;
    monitor->state_transition_count = 0U;
}


static bool DetectShock(float max_p2p_g)
{
    return max_p2p_g >= P2P_SHOCK_THRESHOLD_G;
}


static bool DetectVibrationAnomaly(float vibration_level_g)
{
    return vibration_level_g >= VIBRATION_ANOMALY_THRESHOLD_G;
}


static bool IsExpectedFrequency(float frequency_hz)
{
    return (frequency_hz >= EXPECTED_BAND_1_MIN_HZ &&
            frequency_hz <= EXPECTED_BAND_1_MAX_HZ) ||
           (frequency_hz >= EXPECTED_BAND_2_MIN_HZ &&
            frequency_hz <= EXPECTED_BAND_2_MAX_HZ) ||
           (frequency_hz >= EXPECTED_BAND_3_MIN_HZ &&
            frequency_hz <= EXPECTED_BAND_3_MAX_HZ);
}


static bool DetectSpectralAnomaly(
	float frequency_hz,
	float magnitude_g,
	float peak_ratio)
{
    return !IsExpectedFrequency(frequency_hz) &&
           magnitude_g >= SPECTRAL_MIN_MAGNITUDE_G &&
           peak_ratio >= SPECTRAL_MIN_PEAK_RATIO;
}


static MachineState ClassifyMachineState(
    float vibration_level_g,
    MachineState previous_state,
    bool spectral_anomaly)
{
	if (DetectVibrationAnomaly(vibration_level_g) || spectral_anomaly)
    {
        return MACHINE_STATE_ANOMALY;
    }

    if (vibration_level_g <= VIBRATION_IDLE_THRESHOLD_G)
    {
        return MACHINE_STATE_IDLE;
    }

    if (vibration_level_g >= VIBRATION_RUNNING_THRESHOLD_G ||
        previous_state == MACHINE_STATE_ANOMALY)
    {
        return MACHINE_STATE_RUNNING;
    }

    return previous_state;
}


ConditionResult ConditionMonitor_Update(
    ConditionMonitor *monitor,
    float vibration_level_g,
    float max_p2p_g,
    float dominant_frequency_hz,
    float dominant_magnitude_g,
    float peak_ratio)
{
    ConditionResult result;

    result.shock = DetectShock(max_p2p_g);

    result.vibration_anomaly =
        DetectVibrationAnomaly(vibration_level_g);

    result.spectral_anomaly =
        vibration_level_g >= VIBRATION_RUNNING_THRESHOLD_G &&
        DetectSpectralAnomaly(dominant_frequency_hz,
                              dominant_magnitude_g,
                              peak_ratio);

    MachineState candidate_state =
        ClassifyMachineState(vibration_level_g,
                             monitor->machine_state,
                             result.spectral_anomaly);

    if (candidate_state == monitor->machine_state)
    {
        monitor->state_transition_count = 0U;
    }
    else if (candidate_state == monitor->previous_candidate_state)
    {
        monitor->state_transition_count++;
    }
    else
    {
        monitor->state_transition_count = 1U;
    }

    if (monitor->state_transition_count >= STATE_CONFIRMATION_BUFFERS)
    {
        monitor->machine_state = candidate_state;
        monitor->state_transition_count = 0U;
    }

    monitor->previous_candidate_state = candidate_state;

    result.state = monitor->machine_state;

    return result;
}


const char *MachineStateToString(MachineState state)
{
    switch (state)
    {
        case MACHINE_STATE_IDLE:
            return "IDLE";

        case MACHINE_STATE_RUNNING:
            return "RUNNING";

        case MACHINE_STATE_ANOMALY:
            return "ANOMALY";

        default:
            return "UNKNOWN";
    }
}
