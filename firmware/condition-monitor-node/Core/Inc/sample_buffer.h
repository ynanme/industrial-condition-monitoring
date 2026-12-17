#ifndef INC_SAMPLE_BUFFER_H_
#define INC_SAMPLE_BUFFER_H_

#include <stdint.h>


#define ADXL355_BUFFER_SIZE 512


typedef struct
{
    int32_t x[ADXL355_BUFFER_SIZE];
    int32_t y[ADXL355_BUFFER_SIZE];
    int32_t z[ADXL355_BUFFER_SIZE];
    uint16_t index;
} ADXL355_Buffer;


#endif
