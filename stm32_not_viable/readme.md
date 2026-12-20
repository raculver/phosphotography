## STM32 Nucleo F446RE Project for Phosphotography

- Hardware: STM32 Nucleo F446RE

## ABANDONDED
This approach has been abandoned. The CPU on F4 chip was being 100% consumed by servicing DMA callbacks. This was evidenced by the mismatching x and y callback counter rates. The CPU idle counter was not progressing at all either.

There was a noticable flicker of the PA5 LED (shows activity of Y DAC chanel).

It was clear that the x,y DAC channel frequencies were not working correctly. Simplifying the DMA callbacks to the bare minimum still resulted in stuttering, hence why I'm deeming this approach not viable.

I will move to a H753ZI which has:
- A 480 MHz cpu rate (x2.68 faster than F4)
- 1 MB SRAM (x8 more than F4)

# Intent of project
- Two DAC channels for x and y
- z axis provided by PWM output
- Tim6 triggers both DACs at 1 MHz
- Tim2 supplies PWM at 8 MHz resln
- Tim2 CCR1 register is used to DMA-write duty cycle of PWM


# Complications, attempted to address before abandoning this approach...
- The STM32 Nucleo F446RE only has 128 kB of SRAM, which meant I was struggling for memory when transferring x,y,z samples.
- For this reason, I decided to transfer only the image size, retrace quantities, and (3-bit) Z values over UART to the Nucleo Board.
- The board then uses three small ring buffers for DAC1, DAC2 and Tim2 CCR1 (used to drive duty cycle of PWM on Tim2 Ch1).
