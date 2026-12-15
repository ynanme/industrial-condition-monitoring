#ifndef INC_CONDITION_MONITORING_H_
#define INC_CONDITION_MONITORING_H_

#include <stdint.h>
#include <stdbool.h>


typedef enum
{
    MACHINE_STATE_IDLE,
    MACHINE_STATE_RUNNING,
    MACHINE_STATE_ANOMALY
} MachineState;

typedef struct
{
    MachineState machine_state;
    MachineState previous_candidate_state;
    uint32_t state_transition_count;
} ConditionMonitor;

typedef struct
{
    MachineState state;
    bool shock;
    bool vibration_anomaly;
    bool spectral_anomaly;
} ConditionResult;


void ConditionMonitor_Init(ConditionMonitor *monitor);

ConditionResult ConditionMonitor_Update(
    ConditionMonitor *monitor,
    float vibration_level_g,
    float max_p2p_g,
    float dominant_frequency_hz,
    float dominant_magnitude_g,
    float peak_ratio
);

const char *MachineStateToString(MachineState state);

#endif
