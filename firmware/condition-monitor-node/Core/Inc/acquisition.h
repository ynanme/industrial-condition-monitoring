#ifndef INC_ACQUISITION_H_
#define INC_ACQUISITION_H_

#include "stm32f4xx_hal.h"
#include "sample_buffer.h"


typedef struct
{
    uint32_t dropped_buffers;
    uint32_t drdy_events;
    uint32_t dma_start_failures;
    uint32_t spi_errors;
} AcquisitionDiagnostics;


const ADXL355_Buffer *Acquisition_GetReadyBuffer(void);

void Acquisition_ReleaseBuffer(void);

void Acquisition_OnDataReady(SPI_HandleTypeDef *hspi);

void Acquisition_OnTransferComplete(void);

void ADXL355_HandleReadDMAError(void);

void Acquisition_OnTransferError(void);

AcquisitionDiagnostics Acquisition_GetDiagnostics(void);


#endif
