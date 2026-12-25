# Learning Log

## Session 1 — Toolchain and first firmware

- Set up STM32CubeMX + STM32CubeIDE workflow.
- Generated firmware for the NUCLEO-F401RE.
- Built and flashed firmware through the onboard ST-LINK.
- Implemented a first GPIO-based LED blink.
- Learned the role of CubeMX, HAL, CMSIS and the `.ioc` file.

## Session 2 — GPIO internals

- Traced `HAL_GPIO_TogglePin()` down to STM32 GPIO registers.
- Learned how GPIO ports group multiple physical pins.
- Understood bit masks such as `GPIO_PIN_5`.
- Studied `ODR` (Output Data Register) and `BSRR` (Bit Set/Reset Register).
- Understood how PA5 is configured as an output and drives the Nucleo LD2 LED.

## Session 3 — GPIO configuration and system time

- Traced `HAL_GPIO_Init()` down to STM32 GPIO configuration registers.
- Learned how `MODER`, `OTYPER`, `OSPEEDR` and `PUPDR` configure a GPIO pin.
- Understood the read-mask-modify-write pattern used to update register fields without affecting other pins.
- Traced `HAL_Delay()` through `HAL_GetTick()`, `uwTick` and `SysTick_Handler()`.
- Learned how the Cortex-M SysTick timer generates a 1 ms HAL time base.
- Introduced interrupt handling, ISR execution and NVIC interrupt priorities.
- Understood why blocking delays are unsuitable for precise periodic acquisition.

## Session 4 — Non-blocking software timing

- Replaced `HAL_Delay()` with non-blocking timing based on `HAL_GetTick()`.
- Used an elapsed-time check to toggle LD2 every 500 ms while keeping the main loop available.
- Understood the role of `last_toggle` as a timestamp of the previous event.
- Learned why `HAL_GetTick() - last_toggle >= period` remains safe across unsigned tick overflow.
- Compared blocking delays with polling-based periodic execution.

## Session 5 — Hardware timers and periodic interrupts

- Replaced software polling with a hardware timer for periodic execution.
- Configured TIM2 from the 84 MHz APB1 timer clock.
- Learned how the prescaler and auto-reload register determine the timer period.
- Generated a TIM2 interrupt every 500 ms.
- Used the HAL timer callback to toggle LD2 independently from the main loop.
- Introduced interrupt latency, jitter and the distinction between periodic hardware events and real-time guarantees.
- See [Timer basics](timer-basics.md) for the timer configuration and calculation.

## Session 6 — Interrupt flow and UART communication

- Traced the complete TIM2 interrupt path from the hardware update event to application code.
- Studied the TIM2 update flag, interrupt enable and NVIC handling.
- Located `TIM2_IRQHandler()` in the Cortex-M interrupt vector table.
- Understood how weak handlers and HAL callbacks allow application-specific interrupt handling.
- Configured USART2 in asynchronous 115200 8N1 mode.
- Used PA2 and PA3 through their USART2 alternate functions.
- Sent serial data from the STM32 to a Linux host through the onboard ST-LINK virtual serial port.
- Implemented a blocking UART echo between the PC and STM32.
- Observed that TIM2 interrupts continue executing while the main flow waits for UART input.
- See [Interrupt flow](interrupt-flow.md) and [UART basics](uart-basics.md).

## Session 7 — V1 sensor strategy

- Defined rotating machinery as the initial condition-monitoring use case.
- Selected vibration as the first physical quantity to monitor.
- Chose a 3-axis digital accelerometer as the first sensor type.
- Introduced I²C and SPI and compared their trade-offs for sensor acquisition.
- Introduced sampling frequency, Nyquist frequency and aliasing.
- Set an initial target of roughly 0–500 Hz useful vibration bandwidth with a 2 kHz sampling rate.
- Compared LIS3DH, ADXL355 and IIS3DWB as candidate accelerometers.
- Selected the ADXL355 as the current leading candidate for V1, with SPI as the preferred interface.
- See [Sampling basics](sampling-basics.md) for sampling frequency, Nyquist and aliasing.

## Session 8 — ADXL355 and SPI preparation

- Clarified the physical monitoring setup: the accelerometer is mechanically fixed to the rotating machine and measures its vibration.
- Studied the ADXL355 SPI interface and the role of SCK, MOSI, MISO and CS.
- Introduced SPI Mode 0 (`CPOL = 0`, `CPHA = 0`) and software-controlled chip select.
- Configured SPI2 on the STM32F401RE:
  - PB10: SCK
  - PC2: MISO
  - PC3: MOSI
  - PB12: ADXL355 chip select
- Set the SPI prescaler to 8, giving an SCK frequency of approximately 5.25 MHz.
- Configured the ADXL355 CS pin to remain HIGH when idle.
- Prepared the firmware for the first ADXL355 register read.

## Session 9 — First ADXL355 driver function

- Clarified the STM32 hardware-peripheral model:
  - TIM2, USART2 and SPI2 are dedicated hardware peripherals.
  - GPIO ports are also hardware peripherals, but directly control physical pins.
  - PA5, PB12, PB10, PC2 and PC3 are physical MCU pins.
  - Alternate Functions connect pins to internal peripherals such as SPI2.
- Clarified the role of STM32 HAL handles such as `htim2`, `huart2` and `hspi2`.
- Created the first ADXL355 driver files:
  - `Core/Inc/adxl355.h`
  - `Core/Src/adxl355.c`
- Added the ADXL355 `PARTID` register constants.
- Implemented the first generic register-read function using:
  - software-controlled chip select;
  - `HAL_SPI_TransmitReceive`;
  - a command byte containing the register address and READ bit;
  - a dummy byte to clock the returned data.
- Verified the firmware still builds successfully with 0 errors and 0 warnings.
- See [STM32 MCU peripherals](mcu-peripherals.md) for the MCU peripheral and pin model.

## Session 10 — Robust register access and UART behaviour

- Reviewed the STM32 peripheral model: SPI2, its HAL handle, physical pins and the external ADXL355.
- Improved `ADXL355_ReadRegister()` to return a HAL status separately from the register value.
- Clarified that `HAL_OK` validates the STM32-side SPI transfer, not the identity or correctness of the external device.
- Implemented `ADXL355_WriteRegister()` using a two-byte SPI transaction.
- Introduced register readback as a way to verify configuration writes.
- Clarified hardware registers as addressable configuration/status/data storage inside peripherals.
- Prepared a `PARTID` verification in `main.c` with UART diagnostic messages.
- Tested SPI without an ADXL355 connected and confirmed that the transaction can succeed while the returned Part ID is unexpected.
- Explored blocking UART reception, timeouts and the persistence of the last received byte when timeout results are ignored.
- Documented the Linux `picocom` serial-console command.

## Session 11 — Sampling and filtering fundamentals

- Read the ADXL355 `FILTER` register description and its `ODR_LPF` configuration table.
- Interpreted the register fields, including the reserved bit, `HPF_CORNER` and `ODR_LPF`.
- Clarified the difference between:
  - acceleration samples expressed in `g`;
  - output data rate expressed in samples per second;
  - vibration frequency expressed in hertz.
- Clarified that vibration frequency is derived from a sequence of acceleration samples rather than measured directly at one instant.
- Studied why a low-pass filter can attenuate high-frequency content without explicitly calculating vibration frequencies.
- Clarified that filtering changes sample values but does not reduce the configured 2000 samples/s output rate.
- See [Sampling and filtering](sampling-and-filtering.md).

## Session 12 — ADXL355 configuration and initialization

- Revisited the relationship between ODR, internal filtering and the final acceleration samples exposed by the ADXL355.
- Studied the `RANGE` register and selected the ±2 g range for small vibration measurements.
- Clarified range, saturation and resolution trade-offs.
- Practiced read-modify-write operations on register bit fields using bit masks.
- Studied the `POWER_CTL` register and the `STANDBY` bit used to enter measurement mode.
- Implemented the first `ADXL355_Init()` sequence:
  - verify `PARTID`;
  - configure `FILTER` for 2 kHz ODR / 500 Hz LPF;
  - configure the ±2 g range;
  - clear `STANDBY` to start measurements.
  
## Session 13 — ADXL355 raw data representation

- Studied how each ADXL355 axis is encoded as a signed 20-bit value across three 8-bit registers.
- Reconstructed a 20-bit axis value using bit shifts and bitwise OR operations.
- Clarified why the three data registers are treated as raw unsigned bytes rather than independent signed values.
- Studied two's complement representation and why sign extension is required when storing a signed 20-bit value in an `int32_t`.
- Derived the sign-extension method using bit 19 as the sign bit.

## Session 14 — ADXL355 hardware bring-up and first real measurement

- Received and connected the EVAL-ADXL355-PMDZ board to the NUCLEO-F401RE over SPI.
- Mapped the ADXL355 SPI signals to the Nucleo board connectors:
  - `CS` → PB12
  - `MOSI` → PC3
  - `MISO` → PC2
  - `SCLK` → PB10
  - `VDD` → 3.3 V
  - `GND` → GND
- Clarified the distinction between STM32 MCU pin names such as `PB10` and physical Nucleo connector pins such as `CN7` / `CN10`.
- Reviewed the CubeMX SPI2 pin configuration and the role of the custom `ADXL355_CS` GPIO label.
- Successfully validated real SPI communication by reading and verifying the ADXL355 `PARTID`.
- Replaced the standalone `PARTID` test in `main()` with `ADXL355_Init()`.
- Implemented `ADXL355_ReadX()`:
  - read `XDATA3`, `XDATA2` and `XDATA1`;
  - reconstructed the 20-bit raw value;
  - performed sign extension;
  - returned the result as `int32_t`.
- Successfully read real positive and negative X-axis acceleration values from the physical sensor.

## Session 15 — Three-axis burst reading

- Converted raw ADXL355 acceleration values to `g` using the ±2.048 g range sensitivity of 256000 LSB/g.
- Clarified the meaning of sensor sensitivity expressed in LSB/g.
- Identified the contiguous X, Y and Z data registers from `0x08` to `0x10`.
- Studied ADXL355 multi-byte reads and register address auto-increment.
- Implemented `ADXL355_ReadRegisters()` for burst SPI reads with a fixed maximum buffer size.
- Refactored `ADXL355_ReadRegister()` as a wrapper around the multi-register read function.
- Discussed fixed-size buffers versus variable-length arrays and predictable stack usage in embedded systems.
- Implemented a private `ADXL355_DecodeAxis()` helper for 20-bit reconstruction and sign extension.
- Implemented `ADXL355_ReadAcceleration()` to read X, Y and Z in a single 9-register SPI burst.
- Successfully validated real three-axis acceleration readings on the physical sensor.

## Session 16 — Live acceleration monitoring

- Enabled floating-point formatting for `printf` / `snprintf` using the linker option for newlib-nano.
- Displayed X, Y and Z acceleration values directly in `g`.
- Replaced the one-measurement-per-reset workflow with a non-blocking periodic acquisition using `HAL_GetTick()`.
- Removed the blocking UART receive from the main loop because it prevented periodic sensor reads from running independently.
- Validated live three-axis measurements at 10 Hz by physically rotating the sensor and observing gravity move between X, Y and Z.
- Clarified the distinction between the ADXL355 output data rate (2 kHz) and the slower debug/display rate.
- Introduced the target acquisition architecture: capture samples at sensor rate, store them in a buffer, then process or display them separately.

## Session 17 — DRDY interrupt preparation

- Chose a 512-sample block size as an initial acquisition buffer size.
- Introduced the role of `DRDY` (Data Ready) for synchronizing acquisition with the ADXL355 output data rate.
- Clarified the difference between GPIO polling and hardware interrupt-based event detection.
- Compared CPU execution times with the 0.5 ms sample period at 2 kHz.
- Connected the ADXL355 `DRDY` output to STM32 pin `PA0` (`A0`, CN8 pin 1).
- Configured `PA0` as `GPIO_EXTI0` in CubeMX.
- Configured a rising-edge external interrupt with no pull resistor.
- Enabled the corresponding EXTI interrupt in the NVIC.
- Regenerated the firmware configuration from CubeMX.

## Session 18 — Validating the ADXL355 data-ready interrupt

- Reviewed the GPIO/EXTI/NVIC code generated by CubeMX for the ADXL355 `DRDY` signal.
- Traced the complete interrupt path from the `PA0` rising edge to `EXTI0_IRQHandler()` and `HAL_GPIO_EXTI_Callback()`.
- Added a `volatile uint32_t` counter incremented from the GPIO EXTI callback.
- Physically validated the ADXL355 `DRDY` signal at approximately 2 kHz.
- Clarified why `volatile` is required for a variable modified asynchronously by an interrupt.
- Compared cumulative interrupt counting with per-second counting.
- Identified a measurement issue caused by reading `drdy_count` at different times around blocking UART transmissions; a single snapshot should be used for each measurement interval.
- Clarified that `DRDY` signals the availability of a sample, while the X/Y/Z measurements themselves will be stored in the acquisition buffer.

## Session 19 — First buffered acquisition

- Reviewed the distinction between the ADXL355 sampling clock, the STM32 clock and the SPI clock.
- Introduced a 512-sample acquisition buffer storing raw X, Y and Z acceleration values.
- Chose a Structure of Arrays layout with separate `x[]`, `y[]` and `z[]` arrays.
- Clarified the role of SRAM and why large long-lived buffers are better stored statically than as large local stack variables.
- Replaced the simple DRDY diagnostic counter logic with an event-production / event-consumption model using `drdy_events` and `handled_events`.
- Added SPI error counting and distinguished a handled DRDY event from a successfully stored sample.
- Implemented the first DRDY-driven buffered acquisition loop.
- Measured the time required to acquire a complete 512-sample block.
- Observed a clean acquisition result: 512 stored samples, 0 SPI errors and no final event backlog.
- Measured a buffer fill time of approximately 258 ms, consistent with the observed sensor sample rate.
- Identified an important startup issue: DRDY events generated before acquisition begins must be ignored, otherwise the main loop can consume a logical backlog and perform multiple reads without corresponding new sensor samples.

## Session 20 — Dual-buffer acquisition timing

- Reviewed why 512 samples contain 511 intervals between the first and last sample.
- Reviewed how pre-existing DRDY events can create a logical backlog and cause repeated reads without corresponding new sensor samples.
- Introduced two 512-sample acquisition buffers and an `active_buffer` pointer to switch between them.
- Acquired 1024 consecutive samples by filling buffer A and then buffer B.
- Measured approximately 515 ms for the complete two-buffer acquisition.
- Measured approximately 258 ms as the available processing budget while the second 512-sample buffer fills.
- Completed the acquisition with zero SPI errors and no DRDY event backlog.
- Clarified that the current implementation only validates buffer switching: acquisition still depends on `main()` performing the blocking SPI reads, so heavy processing cannot yet run concurrently with acquisition.

## Session 21 — Introducing DMA for asynchronous acquisition

- Identified the limitation of the current dual-buffer design: `main()` still performs every blocking SPI read, so heavy buffer processing would interrupt acquisition.
- Compared possible approaches including interrupt-driven acquisition, threads/RTOS and hardware-assisted transfers.
- Introduced DMA (Direct Memory Access) as a hardware peripheral capable of transferring data between SPI and memory without continuous CPU involvement.
- Clarified that DMA provides hardware concurrency: the CPU can execute code while SPI and DMA perform a transfer.
- Defined the intended acquisition flow: DRDY/EXTI starts a SPI DMA transfer, DMA transfers the bytes, and a transfer-complete callback finalizes the sample.
- Clarified that DMA only transfers bytes; decoding ADXL355 X/Y/Z data and higher-level signal processing still require CPU code.
- Distinguished blocking `HAL_SPI_TransmitReceive()` from asynchronous `HAL_SPI_TransmitReceive_DMA()`.
- Identified that the current synchronous `ADXL355_ReadAcceleration()` API cannot be reused unchanged for asynchronous DMA acquisition because the data is not yet available when the start function returns.

## Session 22 — Configuring SPI2 DMA in CubeMX

- Configured DMA support for SPI2 in CubeMX.
- Added separate DMA streams for SPI2 RX and TX.
- Configured peripheral-to-memory transfer for RX and memory-to-peripheral transfer for TX.
- Enabled memory address increment while keeping the SPI peripheral address fixed.
- Used byte-sized transfers and normal DMA mode.
- Enabled DMA1 Stream3 and Stream4 interrupts in the NVIC.
- Reviewed the generated `MX_DMA_Init()` function and DMA IRQ handlers.
- Reviewed the generated SPI2 DMA configuration inside `HAL_SPI_MspInit()`.
- Identified how `__HAL_LINKDMA()` associates the SPI handle with its RX and TX DMA handles.
- Clarified the relationship between CubeMX configuration, generated HAL code and underlying MCU peripherals.
- Introduced the lifetime constraint of DMA buffers: memory used by an asynchronous transfer must remain valid after the start function returns.
- Clarified why chip select cannot be released immediately after starting an asynchronous SPI DMA transfer.

## Session 23 — Understanding and starting SPI DMA acquisition

- Clarified the roles of DMA controller, stream, channel and peripheral DMA requests.
- Identified the DMA stream as the hardware transfer engine and the channel as the request-routing selection used by the stream.
- Clarified that SPI2 paces DMA transfers by issuing TX and RX requests when its data register is ready.
- Reviewed full-duplex SPI behavior with DMA: TX supplies the command and dummy bytes while RX simultaneously stores returned bytes.
- Clarified that the SPI peripheral address remains fixed while the DMA memory address increments through the TX and RX buffers.
- Related the generated CubeMX DMA configuration to the underlying SPI2 and DMA hardware behavior.
- Introduced static driver-private DMA TX/RX buffers whose lifetime extends beyond the asynchronous start function.
- Implemented `ADXL355_StartReadDMA()` as the asynchronous start half of an acceleration read.
- Kept chip select asserted after starting the DMA transfer because the transaction continues after the function returns.

## Session 24 — Completing the DMA acquisition path

- Introduced `HAL_SPI_TxRxCpltCallback()` as the CPU callback executed when a SPI DMA transfer completes.
- Added a driver-level completion function to keep the private DMA RX buffer encapsulated inside `adxl355.c`.
- Decoded the received DMA bytes into raw X, Y and Z acceleration values after transfer completion.
- Released the ADXL355 chip select only after the asynchronous SPI transaction had actually finished.
- Clarified why short, bounded work such as axis decoding and buffer writes can reasonably run inside the completion callback, while blocking I/O and heavy signal processing should not.
- Clarified the role of `NULL` pointer checks and why `HAL_StatusTypeDef` is not necessarily useful for a completion function that cannot currently fail.
- Moved sample storage and buffer index advancement into the DMA completion path.
- Clarified that `main()` must process a completed buffer, not the currently active acquisition buffer.
- Introduced the need for a separate ready-buffer indication so the DMA callback can hand a full buffer to `main()` while acquisition continues in the other buffer.

## Session 25 — Continuous DMA double buffering

- Connected the ADXL355 DRDY interrupt to asynchronous SPI DMA acquisition.
- Validated continuous alternating acquisition between two 512-sample buffers.
- Introduced `ready_buffer` as the handoff mechanism between interrupt-driven acquisition and processing in `main()`.
- Clarified the distinction between the active acquisition buffer and the completed buffer being processed by `main()`.
- Used a local buffer pointer in `main()` as a snapshot of the volatile shared `ready_buffer`.
- Clarified why `ready_buffer` remains `volatile` even though `main()` also modifies it.
- Added detection of the case where a buffer becomes full while the previous ready buffer has not yet been released.
- Validated repeated A/B buffer handoffs with zero observed buffer overruns and zero observed SPI start failures during the final run.
- Identified two points to resolve next: the overrun recovery policy and the distinction between a DMA start failure and an SPI/DMA transfer error.

## Session 26 — DMA failures and buffer overrun policy

- Clarified the lifecycle of an asynchronous SPI DMA transaction:
  - the return value of `HAL_SPI_TransmitReceive_DMA()` reports whether the transfer could be started;
  - completion and error callbacks report what happened after a successfully started transfer.
- Introduced a dedicated `dma_start_fail_count` to track failed acquisition starts separately from SPI transfer errors.
- Analyzed the double-buffer overrun case: one buffer is still being processed while the second buffer becomes full, leaving no free acquisition buffer.
- Compared three possible overrun policies: stop acquisition, discard the newly completed buffer, or sacrifice the older buffer currently being processed.

## Session 27 — Buffer overrun handling

- Explored how real embedded systems handle temporary processing delays using additional buffering, queues, and buffer pools.
- Chose a simple overrun policy for the current two-buffer architecture: preserve the buffer already being processed and discard the newly completed buffer when no processing slot is available.
- Artificially introduced a 700 ms processing delay to validate the overrun policy.
- Observed approximately two dropped 512-sample buffers per processed buffer, matching the expected ~258 ms buffer period.
- Identified the next stage of the project: processing the acquired X/Y/Z samples into useful condition-monitoring features. RMS and FFT will be introduced from first principles before implementation.

## Session 28 — First signal-processing concepts

- Started processing the acquired 512-sample X/Y/Z buffers.
- Introduced mean, RMS, standard deviation, and peak-to-peak concepts.
- Established the relation `RMS² = mean² + std²`.
- Started implementing the first processing pass: accumulation of X/Y/Z sums and computation of raw means.
- Reviewed CubeMX user-code sections: PTD, PD, PM, PV and PFP.
- Identified the next step: second pass over the buffer to compute variance / standard deviation, then convert features to g.

## Session 29 — First condition-monitoring features

- Completed two-pass processing of 512-sample X/Y/Z acceleration buffers.
- Computed mean acceleration and standard deviation for each axis.
- Validated mean values against the expected ~1 g gravity vector while the sensor was stationary.
- Validated standard deviation as a vibration indicator by physically moving the sensor.
- Added peak-to-peak acceleration for each axis using min/max tracking during the first processing pass.
- Observed peak-to-peak saturation near 4.096 g while using the ADXL355 ±2.048 g range.
- Measured `ProcessBuffer()` at approximately 1.5 ms after adding mean, standard deviation and peak-to-peak processing, versus an acquisition-buffer period of roughly 258 ms.
- Next step: introduce frequency-domain information from first principles before implementing FFT-based features.

## Session 30 — Sampling, aliasing and FFT foundations

- Connected the 2 kHz ADXL355 sampling rate to frequency analysis.
- Introduced the sampling frequency `Fs` and the relationship between signal frequency and samples per period:
  - `samples_per_period = Fs / f`.
- Introduced the Nyquist limit:
  - a signal sampled at `Fs` can only be represented without ambiguity up to `Fs / 2`;
  - for the current `Fs ≈ 2000 Hz`, the Nyquist frequency is approximately 1000 Hz.
- Explored aliasing with visual examples:
  - frequencies above Nyquist can produce exactly the same sampled values as lower frequencies;
  - therefore the original high-frequency signal cannot be uniquely recovered from the samples.
- Related this to the current ADXL355 configuration:
  - nominal ODR ≈ 2000 Hz;
  - configured low-pass filter ≈ 500 Hz;
  - useful vibration band is therefore comfortably below Nyquist.
- Introduced the FFT as a fast algorithm for computing the DFT and converting a time-domain buffer into frequency-domain information.
- Introduced FFT bins as discrete measurable frequency positions.
- For `Fs = 2000 Hz` and `N = 512`, established:
  - frequency resolution `Δf = Fs / N ≈ 3.906 Hz`;
  - bin `k` corresponds to `f_k = k × Fs / N`;
  - the useful real-signal spectrum extends from bin 0 to bin `N/2`.
- Noted that very low frequencies may not align with an FFT bin and may not complete even one cycle inside a 512-sample window.
- Identified the next topic: how FFT magnitude is distributed across bins when a signal frequency does not fall exactly on one bin.

## Session 31 — FFT magnitude, spectral leakage and windowing

- Clarified why an FFT bin contains magnitude and phase information.
- Introduced the complex FFT output and magnitude calculation.
- Explained why a frequency aligned with an FFT bin can concentrate its energy in that bin.
- Introduced spectral leakage for frequencies that do not complete an integer number of periods inside the buffer.
- Introduced the Hann window as a way to reduce leakage at the cost of a wider main spectral peak.
- Clarified that windowing intentionally modifies the signal and requires amplitude correction when physical amplitudes are needed.


## Session 32 — FFT preprocessing

- Introduced removal of the buffer mean before vibration FFT processing.
- Clarified that subtracting the mean removes only the DC component, not the signal variations.
- Defined the preprocessing chain: centering → Hann window → FFT → magnitude spectrum.
- Introduced the Hann coefficient formula for a 512-sample buffer.
- Implemented a precomputed `hann_window[]` using `cosf()`.
- Added one-time Hann-window initialization during application startup.

## Session 33 — FFT input and CMSIS-DSP integration

- Added a dedicated `fft_input[]` buffer for per-buffer frequency analysis.
- Implemented preprocessing of the X axis: conversion to g, mean removal and Hann windowing.
- Introduced CMSIS-DSP and `arm_rfft_fast_instance_f32`.
- Clarified the relationship between STM32, the ARM Cortex-M4 core, STM32 HAL and CMSIS-DSP.
- Integrated CMSIS-DSP headers and source files into the project.

## Session 34 — First real FFT on STM32

- Integrated a minimal CMSIS-DSP build for the Cortex-M4 instead of compiling the complete library.
- Resolved the required RFFT/CFFT source and table dependencies.
- Executed the first real FFT on the windowed X-axis ADXL355 data.
- Added magnitude-spectrum computation, including the special DC and Nyquist bins.
- Implemented dominant-bin detection and converted the bin index to frequency using `f = k × Fs / N`.
- Observed real dominant-frequency results while maintaining continuous acquisition with no buffer drops.
- Identified that raw FFT magnitudes are not yet physical amplitudes in g and that a stationary sensor still produces varying dominant bins due to its non-zero spectrum.
- Next step: inspect/normalize the spectrum and determine how to distinguish meaningful vibration peaks from the noise floor.

## Session 35 — FFT magnitude normalization and noise-floor estimation

- Normalized FFT magnitudes into approximate physical amplitudes in `g`.
- Computed the actual coherent gain of the 512-point Hann window.
- Added amplitude correction for ordinary FFT bins while handling DC and Nyquist separately.
- Introduced the spectral noise floor and used the median rather than the mean or minimum.
- Restricted noise-floor estimation to the useful 0–500 Hz band.
- Observed stationary peak/noise ratios typically around a few units, with occasional large outliers.
- Next step: investigate high-ratio outliers before defining any vibration-detection threshold.

## Session 36 — Investigating FFT peak-ratio outliers

- Investigated unexpectedly large peak-to-noise ratios while the ADXL355 was stationary.
- Identified an inconsistency: dominant peaks were searched over 0–1000 Hz while the noise floor was estimated only over the 0–500 Hz useful band.
- Restricted dominant-bin detection to bins `1..128`, matching the current 0–500 Hz analysis band.
- Observed persistent high-ratio events mainly around bin 3 (`≈11.72 Hz`), with occasional peaks around `≈47–51 Hz`.
- Inspected bins `1..8` during high-ratio events and observed a repeatable peak centered around bin 3 with elevated neighboring bins.
- Identified the next diagnostics: inject a zero FFT input to validate the processing pipeline, then compare the sensor directly on the table versus mechanically isolated.

## Session 37 — Frequency-band assumptions and FFT documentation

- Reconstructed the FFT analysis path from first principles after the previous investigation became difficult to follow.
- Distinguished the 1000 Hz Nyquist limit from the current 500 Hz application analysis band.
- Clarified that the 0–500 Hz band is an initial design assumption based on the current ADXL355 ODR/LPF configuration, not a guaranteed property of the monitored machine.
- Defined how this assumption can later be validated by comparing measurements with a wider sensor bandwidth.
- Reviewed the purpose of the peak-to-noise ratio and the earlier mismatch between peak-search and noise-floor frequency bands.

## Session 38 — Investigating unexpected FFT peaks

- Performed a zero-input FFT test by replacing all 512 FFT input samples with zero and confirmed that all tested FFT magnitudes remained zero, ruling out the FFT/magnitude pipeline as the source of the observed spectral peaks.
- Restored real ADXL355 samples and compared stationary measurements on the table and on a fabric surface.
- Improved debug logging to record peak ratio, dominant frequency, peak magnitude, noise floor and X-axis standard deviation.
- Confirmed that high-ratio events are not restricted to the previously observed 11.72 Hz bin.
- Observed recurring dominant components mainly in the low-frequency region, particularly around 15–31 Hz, with occasional higher-frequency events.
- Started recording longer UART runs directly to a file with picocom for more reliable offline analysis.
- Next session: analyze the 5-minute log globally before continuing the investigation.

## Session 39 — Closing the FFT investigation

- Analyzed the long stationary ADXL355 capture and confirmed that high FFT peak/noise ratios were not caused by an unstable noise floor.
- Inspected raw time-domain samples and found no obvious SPI, DMA, buffering or decoding corruption.
- Recomputed the FFT offline and confirmed that the observed spectral peaks were already present in the acquired signal.
- Closed the FFT outlier investigation: no software-processing bug was identified.
- Removed the temporary diagnostics and restored the clean V2 processing path, with continuous acquisition running without errors or dropped buffers.

## Session 40 — First rotating machinery experiment

- Set up a 5 V fan power supply using a USB-C PD trigger module.
- Investigated mechanical mounting issues that initially prevented the fan from rotating.
- Successfully acquired vibration data with the ADXL355 mounted on the stationary rear side of the fan.
- Recorded and compared fan OFF and fan ON measurements.
- Observed a significant increase in standard deviation, peak-to-peak acceleration and FFT peak magnitude during rotation.
- Identified recurring dominant frequencies around 111 Hz, 223 Hz and 449 Hz, suggesting a possible harmonic relationship.
- Observed continuous acquisition without reported buffer drops, DMA start failures or SPI errors.
- Next session: interpret the experimental results, improve the mechanical mounting and perform a repeatable OFF–ON–OFF experiment.

## Session 41 — Vibration-based machine state classification

- Interpreted the experimental vibration measurements acquired in Session 40.
- Introduced the concepts of normal operating baseline, rotational frequency, harmonics and blade passing frequency.
- Clarified the complementary roles of time-domain and frequency-domain features.
- Introduced a global vibration level combining the standard deviations of all three axes.
- Defined a configurable vibration threshold based on the experimental fan measurements.
- Implemented the first machine state classifier with IDLE and RUNNING states.
- Validated state transitions through manual vibration of the ADXL355.
- Next step: stabilize state transitions and introduce anomaly detection.

## Session 42 — Machine state stabilization and anomaly detection

- Introduced hysteresis to prevent state chattering.
- Implemented temporal persistence using consecutive buffer confirmation.
- Introduced an ANOMALY state based on excessive vibration levels.
- Implemented candidate state tracking to ensure consistent transition confirmation.
- Validated state transitions through manual vibration testing.
- Next step: extend anomaly detection using complementary signal features.

## Session 43 — Feature-based anomaly detection

- Explored the complementary roles of time-domain and frequency-domain features.
- Introduced maximum peak-to-peak acceleration across the three axes.
- Distinguished persistent machine conditions from transient events.
- Implemented independent shock event detection.
- Defined provisional expected frequency bands based on experimental fan measurements.
- Implemented spectral anomaly detection using dominant frequency, magnitude and peak ratio.
- Verified detection logic through manual vibration testing.
- Next step: implement structured UART telemetry for the Linux gateway.

## Session 44 — Structured UART telemetry

- Explored serialization formats and selected NDJSON for UART telemetry.
- Introduced newline-based message framing and data correlation.
- Defined a versioned telemetry schema grouping acceleration, spectrum, condition onitoring and firmware diagnostics.
- Implemented a dedicated telemetry serialization and transmission function.
- Introduced a bounded UART transmission timeout.
- Added defensive checks for invalid peak ratio values.
- Replaced per-buffer human-readable logs with structured JSON messages.
- Next step: structure startup messages, validate automated JSON parsing and document the telemetry schema.

## Session 45 — Communication architecture and telemetry validation

- Introduced structured status messages and message type discrimination.
- Separated message serialization from UART transmission.
- Configured and accessed the serial interface directly under Linux.
- Introduced automated NDJSON parsing using jq.
- Observed message corruption and sequence gaps when connecting to an already active serial stream.
- Explored error handling and message framing recovery.
- Next step: finalize telemetry validation, document the communication rotocol and close V2.

## Session 46 — V2 finalization

- Validated nominal UART telemetry reception under Linux.
- Documented the NDJSON communication protocol and message structure.
- Centralized expected frequency-band parameters.
- Documented vibration and spectral anomaly detection, hysteresis, temporal persistence and shock detection.
- Closed V2 and identified firmware robustness as the next milestone.

## Session 47 — Firmware architecture and modularization

- Reviewed the existing firmware architecture and module responsibilities.
- Distinguished hardware-dependent and hardware-independent logic.
- Defined the target modular firmware architecture.
- Defined ConditionMonitor and ConditionResult structures.
- Next step: define the public condition monitoring API and extract the classification logic from main.c.

## Session 48 — Module interfaces and encapsulation in C

- Explored low coupling and high cohesion as software design principles.
- Distinguished public interfaces from private implementation details.
- Understood internal and external linkage in C and the role of `static` functions.
- Applied caller-owned state management to separate persistent context from per-call results.
- Compared passing structures by pointer and returning structures by value.
- Understood how hardware-independent modules enable host-based testing.
- Introduced regression testing to verify behavior preservation during refactoring.

## Session 49 — Host-based unit testing

- Distinguished unit, integration, system and regression testing.
- Understood host-based testing of hardware-independent embedded software.
- Explored assertions, process exit statuses and automated test validation.
- Distinguished black-box and white-box testing.
- Explored table-driven testing, boundary value testing and stateful testing.
- Understood dependency-based builds with Make, prerequisites and phony targets.

## Session 50 — Signal processing modularization

- Distinguished persistent state, initialized context and scratch memory.
- Distinguished memory ownership from variable lifetime.
- Compared caller-owned and module-owned memory in terms of instance management encapsulation and memory reuse.
- Understood reentrancy and the limitations of shared mutable workspaces.
- Explored shared data contracts and private module dependencies.

## Session 51 — Numerical unit testing
- Explored native compilation of architecture-independent third-party code.
- Understood executable metadata, ELF architecture and dynamic linking.
- Distinguished standard output from standard error.
- Explored absolute and relative tolerances in floating-point comparisons.
- Distinguished integer truncation from rounding and their impact on quantization.
- Explored type-generic mathematics and generic selection in C.
- Understood synthetic signals as deterministic inputs for numerical testing.
- Applied bin-centered frequencies to avoid scalloping loss in FFT amplitude validation.

## Session 52 — Telemetry modularization

- Distinguished serialization from transport.
- Understood justified dependencies between software modules.
- Explored platform-dependent integer types and portable format specifiers.
- Understood the return value and truncation semantics of snprintf.
- Explored designated initializers and diagnostic snapshots.
- Distinguished individual counter reads from an atomic snapshot.

## Session 53 — Telemetry unit testing

- Distinguished compilation dependencies from linking dependencies.
- Compared exact string comparison with structural JSON validation.
- Explored test fixtures and isolation of module responsibilities.
- Distinguished array size, pointer size and string length.
- Explored sentinel values for detecting out-of-bounds writes.
- Understood the test oracle problem and test brittleness.
- Discovered mutation testing, property-based testing and differential testing.

## Session 54 — Acquisition modularization
- Distinguished device driver responsibilities from acquisition management.
- Explored zero-copy buffer sharing, ownership and lifetime.
- Distinguished volatile pointers from pointers to volatile data.
- Understood why volatile does not guarantee synchronization.
- Distinguished module interfaces from external communication protocols.
- Explored the limitations of DRY when modeling distinct concepts.
- Understood structure return-by-value semantics in C.

## Session 55 — Acquisition robustness
- Explored race conditions between peripheral initialization and interrupt-driven acquisition.
- Distinguished lifecycle gating from resource availability checks.
- Distinguished hardware transfer completion from software transaction completion.
- Understood why successful asynchronous initiation does not guarantee successful execution.
- Distinguished error handling from error recovery.
