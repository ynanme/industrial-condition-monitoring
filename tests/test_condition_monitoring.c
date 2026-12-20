#include <assert.h>
#include <stdio.h>

#include "condition_monitoring.h"


static void TestIdleCondition(void)
{
    ConditionMonitor monitor;
    ConditionMonitor_Init(&monitor);

    ConditionResult result = ConditionMonitor_Update(
        &monitor,
        0.001f,
        0.003f,
        25.0f,
        0.0002f,
        5.0f
    );

    assert(result.state == MACHINE_STATE_IDLE);
    assert(!result.shock);
    assert(!result.vibration_anomaly);
    assert(!result.spectral_anomaly);
}


static void TestRunningTransition(void)
{
    ConditionMonitor monitor;
    ConditionMonitor_Init(&monitor);

    ConditionResult result;

    for (int i = 0; i < 2; i++)
    {
        result = ConditionMonitor_Update(
            &monitor, 0.02f, 0.1f, 110.0f, 0.005f, 5.0f
        );

        assert(result.state == MACHINE_STATE_IDLE);
    }

    result = ConditionMonitor_Update(
        &monitor, 0.02f, 0.1f, 110.0f, 0.005f, 5.0f
    );

    assert(result.state == MACHINE_STATE_RUNNING);
}


static void TestInterruptedTransition(void)
{
    ConditionMonitor monitor;
    ConditionMonitor_Init(&monitor);

    const float vibrations[] = {
        0.02f, 0.02f, 0.001f, 0.02f, 0.02f, 0.02f
    };

    const MachineState expected_states[] = {
        MACHINE_STATE_IDLE,
        MACHINE_STATE_IDLE,
        MACHINE_STATE_IDLE,
        MACHINE_STATE_IDLE,
        MACHINE_STATE_IDLE,
        MACHINE_STATE_RUNNING
    };

    for (size_t i = 0; i < sizeof(vibrations) / sizeof(vibrations[0]); i++)
    {
        ConditionResult result = ConditionMonitor_Update(
            &monitor, vibrations[i], 0.1f, 110.0f, 0.005f, 5.0f
        );

        assert(result.state == expected_states[i]);
    }
}


static void TestHysteresis(void)
{
    ConditionMonitor monitor;
    ConditionMonitor_Init(&monitor);

    // Remain IDLE within the hysteresis band.
    for (int i = 0; i < 10; i++)
    {
        ConditionResult result = ConditionMonitor_Update(
            &monitor, 0.007f, 0.1f, 110.0f, 0.005f, 5.0f
        );

        assert(result.state == MACHINE_STATE_IDLE);
    }

    // Transition to RUNNING.
    for (int i = 0; i < 3; i++)
    {
        ConditionMonitor_Update(
            &monitor, 0.02f, 0.1f, 110.0f, 0.005f, 5.0f
        );
    }

    // Remain RUNNING within the same hysteresis band.
    for (int i = 0; i < 10; i++)
    {
        ConditionResult result = ConditionMonitor_Update(
            &monitor, 0.007f, 0.1f, 110.0f, 0.005f, 5.0f
        );

        assert(result.state == MACHINE_STATE_RUNNING);
    }
}


static void TestAnomalyRecovery(void)
{
    ConditionMonitor monitor;
    ConditionMonitor_Init(&monitor);

    const float vibrations[] = {
        0.250f, 0.250f, 0.250f,
        0.007f, 0.007f, 0.007f,
        0.005f, 0.005f, 0.005f
    };

    const MachineState expected_states[] = {
        MACHINE_STATE_IDLE,
        MACHINE_STATE_IDLE,
        MACHINE_STATE_ANOMALY,

        MACHINE_STATE_ANOMALY,
        MACHINE_STATE_ANOMALY,
        MACHINE_STATE_RUNNING,

        MACHINE_STATE_RUNNING,
        MACHINE_STATE_RUNNING,
        MACHINE_STATE_IDLE
    };

    for (size_t i = 0; i < sizeof(vibrations) / sizeof(vibrations[0]); i++)
    {
        ConditionResult result = ConditionMonitor_Update(
            &monitor, vibrations[i], 0.1f, 110.0f, 0.005f, 5.0f
        );

        assert(result.state == expected_states[i]);
        assert(result.vibration_anomaly == (i < 3));
    }
}


static void TestDetectionIndicators(void)
{
    const struct
    {
        float vibration;
        float p2p;
        float frequency;
        float magnitude;
        float ratio;
        bool expected_shock;
        bool expected_spectral_anomaly;
    } cases[] = {
        {0.02f, 0.999f, 110.0f, 0.02f, 15.0f, false, false},
        {0.02f, 1.000f, 110.0f, 0.02f, 15.0f, true,  false},
        {0.01f, 0.100f,  50.0f, 0.01f, 10.0f, false, true },
        {0.02f, 0.100f, 110.0f, 0.02f, 15.0f, false, false},
        {0.02f, 0.100f,  50.0f, 0.009f,15.0f, false, false},
        {0.02f, 0.100f,  50.0f, 0.02f,  9.0f, false, false},
        {0.001f,0.100f,  50.0f, 0.02f, 15.0f, false, false}
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        ConditionMonitor monitor;
        ConditionMonitor_Init(&monitor);

        ConditionResult result = ConditionMonitor_Update(
            &monitor,
            cases[i].vibration,
            cases[i].p2p,
            cases[i].frequency,
            cases[i].magnitude,
            cases[i].ratio
        );

        assert(result.shock == cases[i].expected_shock);
        assert(result.spectral_anomaly == cases[i].expected_spectral_anomaly);
        assert(!result.vibration_anomaly);
        assert(result.state == MACHINE_STATE_IDLE);
    }
}


int main(void)
{
    TestIdleCondition();
    TestRunningTransition();
    TestInterruptedTransition();
    TestHysteresis();
    TestAnomalyRecovery();
    TestDetectionIndicators();

    printf("All condition monitoring tests passed.\n");

    return 0;
}
