#ifndef INC_SIGNAL_PROCESSING_H_
#define INC_SIGNAL_PROCESSING_H_

#include <stdbool.h>
#include "sample_buffer.h"


typedef struct
{
    float mean_x_g;
    float mean_y_g;
    float mean_z_g;

    float std_x_g;
    float std_y_g;
    float std_z_g;

    float p2p_x_g;
    float p2p_y_g;
    float p2p_z_g;

    float vibration_level_g;
    float max_p2p_g;
} ADXL355_Features;

typedef struct
{
    float dominant_frequency_hz;
    float dominant_magnitude_g;
    float noise_floor_g;
    float peak_ratio;
} SpectrumFeatures;


bool SignalProcessing_Init(void);

void SignalProcessing_Process(
    const ADXL355_Buffer *buffer,
    ADXL355_Features *features,
    SpectrumFeatures *spectrum
);


#endif
