# Part 2: Getting More Serious with the STM32 Nucleo H753ZI
[Part 1](part01_initial_tests.md) was me learning the absolute basics of STM32. At this point, I had started a fresh project at least 3 or 4 times now, but I had learnt a lot. In Part 2, the focus was using what I'd learnt to move forward in a much more deliberate and planned way.

I had decided to use the Nucleo H753ZI, which had considerably better specs than the F446RE.

<img src="./images/NUCLEO-H753ZI.jpg" alt="80 MHz clock settings on the Nucleo F446RE. If only I'd known..." width="100%"/>

| Feature | F446RE | H753ZI |
| -------- | ------- | ------- |
| CPU | ARM Cortex-M4 | ARM Cortex-M7 |
| Clock | 180 MHz | 480 MHz |
| DAC | 2x Channels, 12-bit | 2x Channels, 12-bit |
| Flash Memory | 512 kB | 2 MB |
| SRAM | 128 kB | 1 MB |

## Requirements

- Basic DMA on X channel for X raster ramps.
    - Target 1 MHz rate (will give ~20 Hz)
    - 50k samples, 8 bit, stored in SRAM (could avoid SRAM usage and generate during DMA buffer transfer callbacks)
- Basic DMA on Y channel for Y raster steps
    - Target 1 MHz rate (will give ~20 Hz)
    - 50k samples, 8 bit, stored in SRAM (could avoid SRAM usage and generate during DMA buffer transfer callbacks)
- Modulation of the Z channel
    - PWM style modulation of Z channel
    - Target 8 MHz rate... see my confusion in Part 1 as to why I chose this frequency. It should have been 1 MHz, but let's run with it for now.
    - DMA of CCR for the PWM channel
    - There will be 50k unique samples (one sample will last for 8 PWM periods, i,e, 8 full x-y period).
- All three channels (2 DAC and 1 PWM) must be synchronised, and start counting at the same time (no software timing dependencies)

## Peripheral Configuration and Reading Datasheets

As mentioned in the previous part, this was my first time using an STM32, and through multiple failed avenues, I had learnt a considerable amount about the STM32, and one thing I had learnt was crucial: GET THE CONFIGURATION IN CUBE MX RIGHT.

At this point I spent maybe 3 hours in Cube MX exploring all the options and reading and trying to understand the documentation that people use when designing STM32 applications.

The documents I found useful:
- STM32H753xI Datasheet [[1]](#ref1)
- RM0433 Reference Manual [[2]](#ref2)
- UM2407 User Manual [[3]](#ref3)

## Choosing Timers

The Nucleo H753ZI board comes with what appears to be a total of 20 timers... because of course it does. What is fascinating is that not all timers are equal. Some timers can generate DMA requests and some cant. Different timers have different timing bit-depth, and some timers have more channels than others. These options can be navigated with Table 5 of the datasheet [[1]](#ref1).

<img src="./images/timers_H7.png" alt="All the timers that are present on the H753ZI" width="80%"/>

For this project, I chose TIM2 as my PWM clock and TIM4 as my clock that generates my DMA requests. The reason for needing two clocks is that my PWM frequency has been chosen be 8 times faster than the timer triggering my DMA requests. This setting is weird, but the reasoning is that I got somewhat overwhelmed with options in Part 1. Having multiple, synchronised clocks turns out to be a good learning experience, though.

Why not use TIM2 and TIM5 as the two clocks, you ask? Well, that's a good quesiton. They have the highest spec and are indended to be everyone's primary choice for timing. Why wouldn't you use them?

The reason comes down to my desire to synchronise the two timers. Previously, I had been starting both timers for DAC (x,y) and PWM (z) using software timing. This creates some unpredictable delay between the pixel scan and the intensity modulation. To properly synchronise these timers, one needs to use "slave mode" on the Timer configuration. To use this, a trigger source is required, and the options are some strange fields labelled stuff like "ITR1", "ITR2" etc..

<img src="./images/timer_config_H7.png" alt="Timer configurations for the H753ZI" width="100%"/>

What are these, I asked? Well these are the Internal Trigger (ITR) options. If I had actually RTFM'ed the 3300 page manual, I would already know that ITR1 is obviously the setting that slaves TIM4 to TIM2 (But seriously, there's a whole section of it in the manual and the tables give all the info you need (if you can find it, that is)).

Here's the relevant table from RM433 [[2]](#ref2).

<img src="./images/ITR_choice.png" alt="Internal Trigger Options for Timer Trigger Sources" width="100%"/>

As you can see, it's actually not possible to slave TIM2 to TIM5 or vice-versa, but it is possible with TIM2 and TIM4, hence my selection of these timers. In some cases, this might mean a compromise on timer bit depth for timer co-synchronisation.

The timer configuration for driving the DAC and TIM2-CH1 CCR1 DMA (the DMA that sets the Z-channel PWM duty cycle register) are shown in the diagram below. It may seem convoluted to trigger the PWM DMA for TIM2 with TIM4, but the reason I took this approach is that the number of samples in all three (x,y,z) channels will be identical. CCR1 (z) needs to be updated every time (x,y) update. Hence, we have this weird dependency loop. 

Remember that despite spending all this time in CubeMX configuring things, you still need to manually enable the timer's ability to trigger the type of DMA request that we're using here. The fugly function call to do this is (see my [note](part01_initial_tests.md#TIM_ENABLE) on the `HAL_DMA_Start_IT` approach):

```
__HAL_TIM_ENABLE_DMA(&htim4, TIM_DMA_UPDATE); 
```

The timing design I ended up using is shown below.

<img src="./images/timing_diagram_h7.svg" alt="The timer triggering architecture I had chosen." width="80%"/>

A potential consequence of this setup is that CCR1 might be 1 DMA sample behind the other two channels, as I think the TIM4 TRGO event (the trigger output event that is set to "Update Event") fires when the period count ends. I didn't sweat this issue, because the DAC itself will have some output buffer lag which might also delay a few pixels here and there. I have designed the code in a way that I can (manually) dial in offsets into the DMA buffer start position to correct for these effects.

Another important but fiddly consideration (probably not a factor here, but something worth thinking about) is the CCR1 "output compare preload" option for the Tim2-CH1 PWM channel. Enabling the preload option means that the compare value (that dictates the duty cycle: whether the PWM voltage output is high or low) is stored prior to the period start, so if we overwrite CCR1 during a period, the duty cycle doesn't instantly change the active waveform for this PWM period. An alternative route is to offset one timer's CNT register prior to starting TIM2, but I prefer the ring buffer offset option.

To replicate what I was using in Part 1 with the Nucleo F446RE, I used the following clock, period and prescaler settings.

| Timer | Bus Clock (APB1) | Prescaler | Period | Freq |
| -------- | ------- | -------- | -------- | ------- |
| TIM2 | 240 MHz | 0 | 29 | 8 MHz |
| TIM4 | 240 MHz | 0 | 239 | 1 MHz |

As with Part 1, you can tell which Advanced Peripheral Bus (APB) the timers are on by consulting the RM0433 document, Table 8 [[2]](#ref2). 

<img src="./images/busses_H753ZI.png" alt="The table that describes the peripherals on each bus." width="80%"/>

The STM32 clock configuration screen is too large to add here, but just know the APB1 timer was set to 240 MHz.

While I've mentioned that my approach to having a higher PWM frequency didn't make any sense, the period of 30 clock divisions per sample was not only unneccesary but was also very awkward, as it didn't divide nicely with the 3-bit number system I had been using. In the next part of this project, I overhaul this aspect completely.

## Configuring UART

The board comes with 4 UART and 4 USART peripherals. I'm not really sure what the difference is between UART and USART, but I do know that I struggled for a while to get my STM32 talking to my Python code over the COM port.

<img src="./images/USART_H7.png" alt="USART note in the user guide... only one is for COM port." width="80%"/>

The reason was because I had chosen USART1. A peek in the UM2407 User Manual [[3]](#ref3) has a whole section on Virtual COM port (VCP), and Table 10 revealed that USART3 was the correct peripheral to be using. What was really weird was that enabling USART3 in Cube MX didn't actually work right away. I had to manually set the pins I was using to PD8 and PD9. By default it had set these to PB10 and PB11! It just goes to show the wits you have to have about you when using the STM32.

## Connection Overview

The final pinout is shown below.

<img src="./images/nucleo-h753zi.svg" alt="Final board pinout." width="50%"/>

## Memory Management Engineering

One problem I had in Part 1 was that I just didn't have enough SRAM for even one image. Whilst I largely solved this problem through the 3-bit number approach, moving to the H753ZI board with more headroom meant I could move to higher resolutions. I actually don't move on from 3-bit numbers until Part 3, but know that it's coming.

What I found interesting learning about SRAM was that although the Nucleo H753ZI nominally has 1 MB of SRAM, that SRAM isn't all in one place. It's actually distributed across different busses and different bus matrices, as shown in the bus matrix diagram from Figure 3 of the datasheet [[1]](#ref1).

<img src="./images/bus_matrix_H7.png" alt="The amazing bus matrix of the H753xI." width="100%"/>

What the diagram shows is that we get three chunks of SRAM in the APB (Advanced Peripheral Bus) D2 domain, then we get a big block of AXI SRAM in the advanced extensible interface (AXI) D1 domain.

Consulting the text in Section 2.4 "Embedded SRAM" of RM0433 [[2]](#ref2), the The addresses of SRAMs 1-3 are consecutive, so they can be used contiguously. AXI SRAM has a completely different address, so SRAMs aren't interchangable.

By default the compiler will make the program shove runtime variables into the AXI SRAM (512 kB). For fun, I wanted to precalculate x and y before the raster, rather than during the DMA callbacks (which I was unable to do in Part 1 because of SRAM limitations). I would store these in AHB SRAM in D2, while storing the z-values in the AXI SRAM.

To do this, I had to manually modify the linker script (STM32H753ZITX_FLASH.ld). The linker has this section near the top that defines the memory regions:

```
/* Specify the memory areas */
MEMORY
{
  FLASH (rx)     : ORIGIN = 0x08000000, LENGTH = 2048K
  DTCMRAM (xrw)  : ORIGIN = 0x20000000, LENGTH = 128K
  RAM_D1 (xrw)   : ORIGIN = 0x24000000, LENGTH = 512K
  RAM_D2 (xrw)   : ORIGIN = 0x30000000, LENGTH = 288K
  RAM_D3 (xrw)   : ORIGIN = 0x38000000, LENGTH = 64K
  ITCMRAM (xrw)  : ORIGIN = 0x00000000, LENGTH = 64K
}
```

Based on sizes and address (and RTFM'ing section 2.4 of RM0433), we can figure out RAM_D2 is the RAM we want. (Obvious really... RAM on Domain D2). The `.bss` block of this script defines where uninitialised variables end up. This is our typical RAM, and the address and size correspond to the AXI SRAM.

```
.bss :
{
	/* This is used by the startup in order to initialize the .bss section */
	_sbss = .;         /* define a global symbol at bss start */
	__bss_start__ = _sbss;
	*(.bss)
	*(.bss*)
	*(COMMON)

	. = ALIGN(4);
	_ebss = .;         /* define a global symbol at bss end */
	__bss_end__ = _ebss;
} >RAM_D1
```

Adding this block below the `.bss` block defines a new 'section'. Literally, the name for these memory blocks is called a 'section'. `bss` is one section, and `dma_buffer` is the name of this new section.

```
.dma_buffer (NOLOAD) :
{
	. = ALIGN(32);
	*(.dma_buffer)
	*(.dma_buffer*)
	. = ALIGN(32);
} >RAM_D2
```

The "NOLOAD" is optional, but it tells the chip to allocate memory, but not to worry about initialising data. This helps reduce the flash size. In my code, I was not initialising the array. If I was, I would eat into flash memory. Not a factor for me with 2 MB flash memory, but it's something worth considering.

To assign variables to `dma_buffer` I had to use the following macro on my large arrays that store the full, precalculated image data for x,y channels:
```
__attribute__((section(".dma_buffer"), aligned(32)))
uint16_t sample_array_x [MAX_SAMPLES];
__attribute__((section(".dma_buffer"), aligned(32)))
uint16_t sample_array_y [MAX_SAMPLES];
```

I left the z image data as default.
```
uint16_t sample_array_z [MAX_SAMPLES];
```

This way, the x and y channels will use the SRAM1 in domain D2, and the z channel will use AXI SRAM. In hindsight, this was probably over-engineered, but hey, I got to learn about linker scripts.

## Figuring Out the Awful Function Names Again

Rather than copying and pasting from my efforts in Part 1, I wanted to explore more of the gazillions of files genereated by CubeMX.

I've pulled out the ones I acutally ended up looking at in more detail

```
root
├── Application
│   └── User
│       └── Core
│           ├── main.c				 // Main
│           ├── stm32h7xx_hal_msp.c  // MCU Support Package, defines pins, buffer types etc
│           └── stm32h7xx_it.c       // Defines interrupt (it) handlers
│	
└── Drivers
    ├── stm32h7xx_hal_dac.c    // Standard DAC peripheral functions
    ├── stm32h7xx_hal_dma.c    // DMA configuration
    ├── stm32h7xx_hal_uart.c   // UART communication
    ├── stm32h7xx_hal_tim.c    // Timer configuration
    └── ...
```
These files provide hints on init, start and config functions, such as:
- `HAL_DAC_Init()`
- `HAL_DAC_ConfigChannel()`
- `HAL_DAC_Start_DMA()`
- `HAL_DMA_Start_IT()`
- `HAL_DMA_RegisterCallback()`
- `HAL_TIM_Base_Init()`
- `HAL_TIM_PWM_Init()`
- `HAL_TIM_Base_Start()`
- `HAL_TIM_PWM_Start()`
- `HAL_UART_Init()`
- `HAL_UART_Transmit()`
- `HAL_UART_Receive()`

And callback function names like:
- `HAL_DAC_ConvCpltCallbackCh1()`
- `HAL_DAC_ConvHalfCpltCallbackCh1()`
- `HAL_DACEx_ConvCpltCallbackCh2()`
- `HAL_DACEx_ConvHalfCpltCallbackCh2()`
- `HAL_DAC_ErrorCallbackCh1()`
- `HAL_DACEx_ErrorCallbackCh2()`
- `HAL_DACEx_DMAUnderrunCallbackCh2()`
- `HAL_DAC_DMAUnderrunCallbackCh1()`
- `PWM_DMA_CpltTransferCallback()`
- `PWM_DMA_HalfCpltTransferCallback()`
- `PWM_DMA_ErrorCallback()`
- `HAL_UART_RxCpltCallback()`

Enough spam... just know that of the gazillions of files, some of them are useful to look at in more detail.

## CubeMX's Excessive Auto-Generated Comment Sections

I mentioned previously that CubeMX auto-generates - quite frankly - an unreasonable amount of commented lines in its auto-generated code. I personally find these reams of comments extremely distracting and they generally just add to the number of lines you need to scroll through.

Are these comments really necessary? Nobody reads them... or so I thought.

It turns out that CubeMX reads them, and if you don't place your custom code neatly inside the fenced areas, it will completely overwrite your existing code when you hit the "Generate Project" button. It doesn't even warn you that it's going to overwrite your code. I had assumed there would be some clever diff checking, but no, it just looks for its own auto-generated comments and deletes anything outside the marked area!

``` 
  /* USER CODE BEGIN */
	// user code here
	// you can put your code here if you'd like to
	// please don't put your code anywhere else!
	// has this comment taken up enough of the page yet?
  /* USER CODE END */
```

I almost lost several hour's worth of work because I used CubeMX to reconfigure a ring buffer. Be careful.

## First Image Being Successfully Displayed

<img src="./images/first_image.jpg" alt="The first image being displayed." width="60%"/>

After a good deal of slogging, I finally had my image being displayed! It looked terrible, but the image was being drawn. I used the same technique as in Part 1 with callback counters to detect whether the DMA callbacks were maintaining synchronicity. They were. All three DMA streams. The idle CPU counter in the main while loop was also ticking away nicely.

<video width="80%" controls>
  <source src="https://github.com/raculver/phosphotography/blob/main/writeup/images/first_image.mp4" type="video/mp4">
</video>

A few issues / improvements that I noted at the time, and addressed in Part 3:
- The contrast is bad. Part of the problem is that the H753ZI only generates 3.3V on the PWM, but the scope requires 5V for extinction. That said, I know the contrast can improve based on my checkerboard tests. I also have more than 8 bits to play with in my PWM sequence. I also have more AXI-SRAM for z value storage. PWM period to 32 to enable 5-bit shading rather than 3-bit.
- The screen is flickery and annoying. 20 Hz isn't enough. 40 Hz would be better.
- The retrace logic is annoying and pointless... it's not needed and it just adds a bunch of confusing logic to the x,y waveform generation.
- My Cortex M7 can run twice as fast as it is doing. It's currently on 240 MHz, but it can run at 480 MHz.
- The image size is completely hard coded into the code. I would like to dynamically modify this via UART.
- There are strange vertical streaks on my image, and I'm not sure of their origin.
- The `main.c` is massive. I need to refactor.

https://github.com/raculver/phosphotography/tree/a6194e13b4843a88614709549d42ed9090ffcf36

The story continues in [Part 3: Optimising The Approach](part03_optimising.md).

# References
1. <a id="ref1"></a>https://www.st.com/resource/en/datasheet/stm32h753vi.pdf "STM32H753xI Datasheet")
2. <a id="ref2"></a> https://www.st.com/resource/en/reference_manual/rm0433-stm32h742-stm32h743753-and-stm32h750-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf "RM0433 Reference Manual")
3. <a id="ref3"></a> https://www.st.com/resource/en/user_manual/um2407-stm32h7-nucleo144-boards-mb1364-stmicroelectronics.pdf "UM2407 User Manual")