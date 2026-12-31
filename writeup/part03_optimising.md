# Part 3: Optimising The Approach

[Part 1](part01_initial_tests.md) was me learning the absolute basics of STM32, and [Part 2](part02_serious_design.md). was me developing this and progressing with the solution design in a much more deliberate, intentional way.

Part 3 is now me untangling a few weeds and learning more about debugging with the STM32, and trying to get the most out of the small but capable STM32. 

## Discovery of My PWM Misconception

My intention of changing the clock settings was to see if I could get ~ 43 Hz refresh rate on the CRT for a 240 by 180 shown image. This would be roughly double that used in my setup in Part 2, and would hopefully noticably reduce the flickering of my image.

As described in Part 1, for some stupid reason I thought the PWM duty cycle resolution was set by the timer frequency, not the parent clock frequency. This was plain wrong and it was in trying to optimise the refresh rate that I discovered this. I believe this misconception was aggravated by my genuine need when using the F446RE to reduce my greyscale bit depth to preserve SRAM.

One benefit of holding this misconception for so long was that it forced me to use two clocks with co-synchronisation. I only ever needed one clock, but without this weird setup I would never have learnt about slave modes, TRGO update events and ITR tables...

Anyway, I stuck with the unnecessary dual clock setup. The revised timer settings I used are below.

| Timer | APB1 Timer Clock | Prescaler | Period | Timer Freq |
| -------- | ------- | -------- | ------- | ------- |
| TIM2 | 240 MHz | 0 | 127 | 1.875 MHz |
| TIM4 | 240 MHz | 0 | 127 | 1.875 MHz |

Remembering that the timer frequency is given by:

$$
f_{timer} = \frac{f_{clock}}{(1+\text{Prescaler})(1+\text{Period})}
$$

The benefit of the `period = 127` timing is that it maps the PWM duty cycle perfectly onto 7-bit greyscale values, meaning that I could just downshift the original 8-bit greyscale pixel value by 1 bit to get the required duty cycle for that sample. Now that SRAM issues were a thing of the past (due to the H753ZI upgrade), I was no longer bound to 3-bit greyscale.

The revised settings meant, however, that DMA interrupts were happening at roughly twice the rate as before, so I also doubled the Cortex M7 clock rate (just in case) from 240 MHz used in Part 2, to 480 MHz (ABP1 timer clock remains at 240 MHz). If the CPU was able to service the 1 MHz DMA outputs when clocked at 240 MHz, it should have been able to service 1.875 MHz DMA outputs when clocked at 480 MHz.

My clock settings at this stage are shown below.

<img src="./images/clocks_H7_480.png" alt="480 MHz cortex settings on the Nucleo H7." width="100%"/>

The figure below shows my measurement of 1.875 MHz from the PWM channel (I was displaying a grey image). The time division is on 100 ns per div. For some reason my scope is calibrated to measure exactly half the genuine period of the signal. It has always been like this since I've owned it.

<img src="./images/PWM_1875kHz.jpeg" alt="The scope measuring 1.875 MHz PWM signal" width="70%"/>

## Side Notes on Hardware Capability

Before I discuss whether simply doubling my frequencies helped display an image at twice the rate (to reduce the flicker) I put some thought into whether the Nucleo hardware was actually capable of churning out these frequencies or whether my Tektronix scope was able to really receive them.

### The DAC Limitations
Firstly, the Application note AN4566 (Rev 6) shows in Table 2 (below) that the maximum DAC rate expected is about 40.8 Msps. I was trying to get it to write 1.875 Msps per channel, so no limitation there. [[1]](#AN4566)

<img src="./images/AN4566_table2.png" alt="The Application Note showing Maximum sampling rate for busses and DACs." width="80%"/>

Secondly, the datasheet suggests that the board has "12-bit D/A Converters (1 MHz)", as shown in the snippet below. This most likely refers to the electrical response of the DAC channel, rather than the max sampling frequency. [[2]](#h7datasheet)

<img src="./images/analog_peripherals_h7_datasheet.png" alt="The analogue peripheral specs shown on the datasheet." width="50%"/>

This is expanded on in the "Electrical Characteristics" section of the datasheet, where the `tSettling` time is described as being the time taken to go from the lowest value to the highest value, and settle to within 1 LSB (least significant bit). Apparently this settling time is typically 1.7 microseconds, which corresponds to approximately 3 pixel's worth of time. This will be affected by the capacitance of the load, which is apparently why you should use the ×10 probes. Note that you could see the ringing of the z-channel PWM shown earlier being measured without a ×10 probe (it's not a DAC channel, but it will suffer from the same issues when measured with a high capacitance load).

<img src="./images/h7_dac_electrical_characteristics.png" alt="The DAC electrical characteristics for the H7" width="80%"/>

I later updated the raster algorithm from what I had been using (left-to-right, row-by-row scan pattern) to a Serpentine pattern, meaning that large jumps in x-y were not expected, meaning the DAC electrical characteristics should not have been a limiting factor.

### The DMA Limitations
There is a question whether the DMA could ever become the bottleneck for writing to the DAC. I have not been able to find an outright number that specifies how many samples the DMA can write samples to the DAC buffer, but it seems safe to assume this limit will be much higher than the "maximum DAC rate" of 40.8 Msps described on the datasheet. In this case, I stopped looking for specifics about the DMA write rate limits.

### The Tektronix 2225
If we can produce samples at 1.875 MHz, can the 50 MHz oscilloscope detect them? Well it turns out that one would be naive to assume that 50 MHz meant 50 MHz bandwidth when in x-y mode. As can be seen from the Tek 2225 Operator's Manual 070-6298-01, the bandwidth in X-Y mode is 2 MHz for the X-Y channels, and 5 MHz for the Z channel. Regardless, this bandwidth was compatible with the proposed 1.875 MHz update rate. [[3]](#tek070-6298-01)

<img src="./images/Tek2225Specs.png" alt="Tech specs for Tek 2225 x-y mode." width="60%"/>

### Cortex-M7

As mentioned previously, if the CPU was able to service the previous 1 MHz DMA outputs when clocked at 240 MHz, it should now be able to service 1.875 MHz DMA outputs when clocked at 480 MHz.

### Conclusions on Hardware

From this, I concluded that roughly doubling the sampling frequency to 1.875 MHz would improve the image and would be compatible with the hardware.

## Did The Hardware Simply Work at 1.875 MHz?

No. Despite my working in the previous section, after doubling the clock rate, the image looked noticably more choppy, and I saw that my CPU counter (described at the end of Part 1) was pinned at zero. This suggested that the CPU was being 100% consumed by DMA interrupts and I had hit the limitations of the Cortex-M7, in the same way that I had hit the limitations of the Cortex-M4 earlier in the project.

... or so I thought!

Frankly, this didn't make any sense to me, so I decided to look harder at the numbers. The STM32 lets you directly count CPU cycles during the code.

```
// Data Watchpoint and Trace Cycle Counter for debugging
uint32_t cycle_start = DWT->CYCCNT;
	....
cycle_count = DWT->CYCCNT - cycle_start;
```

Note that this requires some setup, as can be seen in the `main.c`.
https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/stm32/H7_experiment/Core/Src/main.c#L545

I placed this cycle counter measurement in my `FillDACBuffers()` function, to see how many cycles the CPU was completing per execution of the function. This function is used in the x channel DMA callback and refills all three buffers - a design simplification from earlier to ensure all three buffers are being filled at the same rate. This funcitons runs every half buffer length, corresponding to 512 samples. Monitoring this in the STM32CubeIDE's Live Expression viewer in debug mode, I saw that approximately 140k cycles were being executed each function call.

<img src="./images/cycle_count_140k.png" alt="Debugging the H7 clock cycles. 140k cycle count." width="100%"/>

The time it takes to deplete the DMA buffer is given by 

$$
t_{buf/2} = \frac{N_{buf}/2}{f_{DMA}} = \frac{512}{1.875} = 273.1\mbox{μs}
$$

This corresponds to:

$$
N_{cyc} = t × f_{DMA} = (273.1 \mbox{μs}) × (480 \mbox{MHz}) = 131 \mbox{k Cycles}
$$

Basically, the half buffer depletes in 131 k cycles. This means we have 131 k cycles to get the other half of the buffer full until the DMA starves to death. Our problem was that the function to refill these buffers was taking 140 k cycles... hence, the DMA was stalling. It's till not clear to me why this problem appeared when I increased all frequencies (including the CPU frequency), but I do end up finding a fix for it later. The problem definitely did not exist during Part 2 of the project when the ratio of CPU to sampling rate was worse.

### Approach 1: Increase the Buffer Size?

The first thing I tried was to increase the buffer size. This would obviously increase the number of cycles in the `FillDACBuffers()` function required to refill the buffers, but maybe it was non-linear? Maybe it was better to have a longer buffer... Long story short, no, it looked basically linear. Doubling the buffer length would double the half-buffer cycle budget to 262 k cycles, but increased the cycle count in the function to 280 k cycles. The severity of the problem was identical to before.

<img src="./images/cycle_count_280k.png" alt="Debugging the H7 clock cycles. 280k cycle count." width="100%"/>

### Approach 2: Improve the Code Efficiency

Returning the half-buffer length to 512, I tried everything I could to reduce the cycles in the `FillDACBuffers()` function. Things I thought would result in fewer cycle counts consistently resulted in higher cycle counts! I never did manage to reduce the cycle count to less than 140 k cycles. Somehow I had already arrived at an extremely efficient implementation of this function. At this point, the function was simply pulling data from the large storage array and plonking it in the buffer. Nothing complex, and all modulo and division operations had already been removed...

https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/stm32/H7_experiment/Core/Src/main.c#L607

What was interesting was that even temporarily commenting out lines, such as the z refil line actually made the cpu cycle count increase! This just goes to show how wacky the compiler optimisations can be under the surf... wait a sec... compiler optimisations!

### Approach 3: Modifying the Compiler Optimisation

I was aware that building for debug mode might cause performance problems, but I was unsure how to investigate these problems outside of debug mode... thankfully (luckily?) the STM32CubeIDE comes with options for compiler optimisations. These can be found in:

```
Project
 > Properties
  > C/C++ Build
   > Settings
    > MCU / MPU GCC Compiler
     > Optimization
```

<img src="./images/stm32_compiler_optimisation.png" alt="Optimisation options for the Stm32 compiler." width="100%"/>

Simply changing this option from "None -O0" to "Optimize -O1" brought the cycle count down from 140 k to 30 k, well below our 131 k cycle budget. You can also see that the CPU counter that lives in the `main()` while loop now was incrementing, as expected.
	
<img src="./images/cycle_count_30k.png" alt="Debugging the H7 clock cycles. 30k cycle count." width="100%"/>

This was not a "satisfying" fix, but it makes me wonder what would have been possible with the Nucleo F446RE after all... I found the quantitative approach of having a ballpark figure for CPU cycle budget immensely helpful, and knowing that we can potentially slash this through compiler optimisations will be extremely valuable going forward into other projects.

## Raster Improvements

Previously, I had been using a Z-shaped raster method, shown [[here]](part01_initial_tests.md#sram). I was not a fan of this method, as the x-voltage was a discontinuous saw tooth, which might pose problems for the DAC tSettling time and probably the scope bandwidth / overshoot. For this reason, I implemented two different test raster algorithms in Python. As someone familiar with how best to "not do" things in Python, I need to stress here that these algorithms were deliberately written in a non-Pythonic way, to enable me to easily translate them into c code, hence the for loops are verbose and expanded.

https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/image_loader/raster_functions.py

The first algorithm I implemented was a Boustrophedon pattern, named after the approach used in some Ancient Greek writing that uses alternating left-right, right-left directions for each row. Ironically, this method was used to reduce hand movement and eye movement when writing and reading on tablets. Some things never change.

<img src="./images/scan_boustrophedon.svg" alt="The boustrophedon raster." width="70%"/>

The second algorithm I implemented I called a "Serpentine" pattern, although I'm not sure this is the official name for this pattern as I haven't found it referred to as this anywhere else.

<img src="./images/scan_serpentine.svg" alt="The serpentine raster." width="70%"/>

Although I wrote the initial prototype raster patterns in Python, I ended up implementing the serpentine raster in `main.c`, while also overhauling the Python COM client so that only the flattened z image and width and height needed to be sent over. This drastically simplifies the UART comms. Also, I had been temporarily computing these off-board and sending data for all three channels. This endedup being hree times slower, unsurprisingly, and UART is already slow. Hence, I decided to only send z data and compute the serpentine raster on-board.

https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/stm32/H7_experiment/Core/Src/main.c#L746
https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/image_loader/send_image.py

## The State of the Retrace Correction Period

Retrace logic was one of the first things I wrote in Python in Part 1, but after modifying the raster, I was unsure whether it was necessary. The images using the serpentine raster pattern showed that there was some noticable overshoot. Comparing with the figure of the theoretical waveforms for x and y in the previous section, the y axis slews no faster than the x axis during the loop closure, and in all cases, when one axis is slewing, the other axis is stationary. It's actually not clear to me why the overshoot occurs.

<img src="./images/overshoot_status_without_retrace.jpeg" alt="X-Y overshoot without retrace correction." width="70%"/>

I enabled my old, rudimentary retrace logic (it just adds a few extra zeroed samples to the end of the samples for the image) and it became apparent that it wasn't working as intended. It makes the overshoot worse, and adds a bright artefact in the bottom left corner.

<img src="./images/overshoot_status_with_retrace.jpeg" alt="X-Y overshoot with a (poorly attempted) retrace correction." width="70%"/>

Although the retrace samples are nominally zeroed, the bright artefact suggests that the added samples for retrace are being written as full intensity. This could be a bug with the greyscale to z channel PWM duty cycle interpretation.

At this point, all retrace logic has been disabled... I like the overshoot. It shows it's not an AI-generated image.

UPDATE 2026/12/31 - The overshoot shown in these images turned out to be due to poor compensation tuning of my oscilloscope probe. Retuning this completely resolved the overshoot issue!

# References
1. <a id="AN4566"></a>https://www.st.com/content/ccc/resource/technical/document/application_note/6f/35/61/e9/8a/28/48/8c/DM00129215.pdf/files/DM00129215.pdf/jcr:content/translations/en.DM00129215.pdf "Application Note AN4566")
2. <a id="h7datasheet"></a>https://www.st.com/resource/en/datasheet/stm32h753vi.pdf "STM32H753xI Datasheet")
3. <a id="tek070-6298-01"></a>https://docs.ampnuts.ru/eevblog.docs/Tektronix/TEK%202225%20Operation.pdf "Tektronix 2225 Operators Manual 070-6298-01")