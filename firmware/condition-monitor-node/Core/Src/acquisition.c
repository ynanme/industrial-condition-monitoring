#include <stddef.h>

#include "acquisition.h"
#include "adxl355.h"


static ADXL355_Buffer buffer_a;
static ADXL355_Buffer buffer_b;

static ADXL355_Buffer *active_buffer = &buffer_a;
static ADXL355_Buffer * volatile ready_buffer = NULL;

static volatile uint32_t dropped_buffer_count = 0;
static volatile uint32_t drdy_events = 0;
static volatile uint32_t dma_start_fail_count = 0;
static volatile uint32_t spi_error_count = 0;


const ADXL355_Buffer *Acquisition_GetReadyBuffer(void)
{
    return ready_buffer;
}


void Acquisition_ReleaseBuffer(void)
{
    ready_buffer = NULL;
}


void Acquisition_OnDataReady(SPI_HandleTypeDef *hspi)
{
    drdy_events++;

    if (ADXL355_StartReadDMA(hspi) != HAL_OK)
    {
        dma_start_fail_count++;
    }
}


void Acquisition_OnTransferComplete(void)
{
    int32_t x_raw, y_raw, z_raw;

    ADXL355_CompleteReadDMA(&x_raw, &y_raw, &z_raw);

    active_buffer->x[active_buffer->index] = x_raw;
    active_buffer->y[active_buffer->index] = y_raw;
    active_buffer->z[active_buffer->index] = z_raw;
    active_buffer->index++;

    if (active_buffer->index == ADXL355_BUFFER_SIZE)
    {
        if (ready_buffer == NULL)
        {
            ready_buffer = active_buffer;

            if (active_buffer == &buffer_a)
            {
                active_buffer = &buffer_b;
            }
            else
            {
                active_buffer = &buffer_a;
            }
        }
        else
        {
            dropped_buffer_count++;
        }

        active_buffer->index = 0;
    }
}


void ADXL355_HandleReadDMAError(void)
{
    HAL_GPIO_WritePin(
        ADXL355_CS_GPIO_Port,
        ADXL355_CS_Pin,
        GPIO_PIN_SET
    );
}


void Acquisition_OnTransferError(void)
{
    ADXL355_HandleReadDMAError();
    spi_error_count++;
}


AcquisitionDiagnostics Acquisition_GetDiagnostics(void)
{
    AcquisitionDiagnostics diagnostics = {
        .dropped_buffers = dropped_buffer_count,
        .drdy_events = drdy_events,
        .dma_start_failures = dma_start_fail_count,
        .spi_errors = spi_error_count
    };

    return diagnostics;
}
