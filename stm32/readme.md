## Requirements

- Basic DMA on X channel for X raster ramps.
    - Target 1 MHz rate (could reduce)
    - 50k samples, 8 bit, stored in SRAM (could avoid SRAM usage and generate during DMA callbacks)
- Basic DMA on Y channel for Y raster steps
    - Target 1 MHz rate (could reduce)
    - 50k samples, 8 bit, stored in SRAM (could avoid SRAM usage and generate during DMA callbacks)
- Modulation of the Z channel (I am somewhat solutionising in my requirements here... see experiment below)
    - PWM style modulation of Z channel
    - Target 8 MHz rate (duty cycle has 8 unique values). This corresponds to writing a 3-bit value for each sample of the X,Y data.
    - DMA of CCR for the PWM channel
    - There will be 50k unique samples (one sample will last for 8 PWM ticks, i,e, a full x-y period).
- All three channels (2 DAC and 1 PWM) must be synchronised, and start counting at the same time.

## Experiment

- Basic X, Y raster to draw box.
- Add PWM on Z to shade. We'll vary the modulation rate of the CCR to assess feasibility of PWM-based modulation for the Z channel.
