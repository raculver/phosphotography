

\# STM32 Oscilloscope Project – Refactoring \& Improvement Plan



\## 1. Fix correctness issues first



\- \[ ] Fix the `nSamps` calculation in `ReceiveSettings()`:

&#x20; - Currently: `nSamps = (uint32\_t)z\_value\_store\*8U/3U;`

&#x20; - This casts a pointer rather than using the received byte count.

&#x20; - Correct calculation: `nSamps = z\_used\_bytes \* 8U / 3U;`

\- \[ ] Ensure X, Y and Z all wrap at the actual frame length (`nSamps`), not `MAX\_SAMPLES`.

\- \[ ] Ensure `PrepareData\_z()` never reads beyond the received payload.

\- \[ ] Validate image dimensions and sample counts before processing.

\- \[ ] Check that `TOTAL\_LENGTH <= MAX\_SAMPLES`.

\- \[ ] Remove redundant initialisation loops in `PrepareData\_x/y/z()`.

\- \[ ] Verify that all three DMA channels use the same effective sample rate and phase.

\- \[ ] Verify DMA buffer memory placement and cache coherency.



\## 2. Refactor into separate modules



Eventually split `main.c` into:



\- `main.c`

&#x20; - Peripheral initialisation.

&#x20; - Main application loop.

&#x20; - Application state management.



\- `image.c / image.h`

&#x20; - Image storage.

&#x20; - 3-bit Z-value decoding.

&#x20; - Image preparation.

&#x20; - Image metadata.



\- `raster.c / raster.h`

&#x20; - X/Y coordinate generation.

&#x20; - Raster dimensions.

&#x20; - Horizontal and vertical retrace.



\- `display.c / display.h`

&#x20; - DMA buffer management.

&#x20; - DMA callbacks.

&#x20; - Sample indices.

&#x20; - Display start/stop.



\- `comms.c / comms.h`

&#x20; - UART protocol.

&#x20; - Data reception.

&#x20; - Upload state machine.

&#x20; - Acknowledgements and error handling.



\- `config.h`

&#x20; - Image dimensions.

&#x20; - Buffer sizes.

&#x20; - Compile-time configuration.



\## 3. Improve DMA architecture



\- \[ ] Group X/Y/Z sample indices into a single structure.

\- \[ ] Consider maintaining one shared logical sample position if synchronisation permits.

\- \[ ] Keep DMA callbacks lightweight.

\- \[ ] Monitor callback execution times.

\- \[ ] Consider moving more preparation work outside interrupt context.

\- \[ ] Explicitly place DMA buffers in DMA-accessible SRAM.

\- \[ ] Ensure appropriate 32-byte alignment for cache-line management.

\- \[ ] Handle D-cache coherency if enabled.

\- \[ ] Investigate DMA double-buffer mode as a future optimisation.



\## 4. Implement live image updates



Target architecture: double-buffered image storage.



\- \[ ] Maintain separate active and inactive image storage.

\- \[ ] Continue displaying the active image while receiving a new image.

\- \[ ] Receive incoming UART data into inactive storage.

\- \[ ] Use UART interrupts or DMA for reception.

\- \[ ] Implement a UART reception state machine.

\- \[ ] Keep interrupt callbacks lightweight.

\- \[ ] Perform image decoding and preparation in the main loop.

\- \[ ] Set a flag when the new image is ready.

\- \[ ] Swap the active image pointer at a safe frame boundary.

\- \[ ] Make the previous image storage available for the next upload.

\- \[ ] Add protocol acknowledgements and error recovery.



Consider double-buffering compressed image data rather than all expanded X/Y/Z arrays to reduce RAM consumption.



\## 5. General code cleanup



\- \[ ] Rename functions for clarity:

&#x20; - `StartBrrt()` -> `Display\_Start()`

&#x20; - `SetupDMAs()` -> `Display\_Init()`

&#x20; - `PrepareData()` -> `Image\_Prepare()`

&#x20; - `FillDMABuffer\_z()` -> `Display\_FillZBuffer()`

\- \[ ] Remove unused variables (`idle\_cpu\_ctr`, etc.).

\- \[ ] Remove unused function prototypes.

\- \[ ] Remove obsolete commented-out code once no longer needed.

\- \[ ] Replace runtime constants with compile-time definitions where appropriate.

\- \[ ] Add static assertions for buffer sizes and image dimensions.

\- \[ ] Simplify `Error\_Handler()`; avoid repeatedly transmitting UART messages in an infinite loop.

\- \[ ] Use meaningful error codes and debugging indicators.



\## 6. Future optimisation ideas



\- \[ ] Reduce RAM consumption.

\- \[ ] Profile interrupt execution times.

\- \[ ] Experiment with image compression formats.

\- \[ ] Add configurable brightness and contrast.

\- \[ ] Add gamma correction.

\- \[ ] Experiment with different raster resolutions.

\- \[ ] Investigate more efficient image decoding.



\## 7. Long-term architectural goal



Make the display engine independent of the image source.



The display engine should simply consume three synchronised arrays of samples (X, Y and Z) and output them through DMA.



It shouldn't care whether the data originated from:



\- A JPEG image.

\- A procedural checkerboard.

\- A live camera.

\- A mathematical function.

\- A UART-uploaded image.



This would turn the project into a reusable oscilloscope graphics engine rather than a one-off image viewer.



\## Recommended order of work



1\. Fix correctness and buffer-length issues.

2\. Verify DMA memory placement and synchronisation.

3\. Refactor into separate modules.

4\. Implement UART reception state machine.

5\. Implement double-buffered image updates.

6\. Optimise RAM usage and DMA performance.

7\. Add image-processing features.



