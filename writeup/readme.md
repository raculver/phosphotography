# Phosphotography

Dec 2026

This is a mostly chronological report of how I carried out this project, and my learnings along the way. For a more succinct description of the finished product, please see [Link].

# Introduction
The motivation behind this project was that I love playing with my Tektronix 2225 oscilloscope, and I just wanted to find an interesting use case for the Z-modulation feature, which, as far as I know is completely absent on all modern, digital oscilloscopes. For this reason, I decided to start this project, with the goal of rendering images on the oscilloscope screen.

<img src="./images/Tek2225.jpeg" alt="Behold, the Tektronix 2225." width="80%"/>

Another motivator for the project was that whilst I had used Arduino microcontrollers before, I had never needed to set up Direct Memory Access (DMA) and DAC buffering with robust hardware timing. These skills would be needed to raster through an image of severals 10'000s of pixels at (at least) 30 Hz. The DMA and hardware timing and synchronisations skills are looking increasingly relevant for my job, so this project couldn't have come at a better time, really.

Also, the idea of rendering images on glowing green phosphor is just fucking cool. So the project went ahead...

# Part 1: Mountaineering with the STM32 Nucleo F446RE

## Requirements

The initial project requirements were (you will see how these became refined as the project evolved):
- The ability to raster x-y voltages.
- The ability to modulate z.
- All three channels must have impeccable synchronisation.
- To be able to display reasonably-sized images (approx 256 pixels by 256 pixels) at close-to or above 30 Hz.

## Picking the STM32 Nucleo F446RE

For some reason I had an STM32 Nucleo F446RE in my posession (it was my first STM32 and looked like a fun board, so I bought one on a whim). It seemed like a rasonable choice at the time. Two 12-bit DAC channels, a 180 MHz clock and a bunch of other "peripherals" I'd heard of but never consciously used.. UART, SPI, I<sup>2</sup>C etc. Sounds good right? I technically needed a third analogue channel for the z axis, but that's a problem I'd figure out the answer to later.

<img src="./images/NUCLEO-F446RE.jpg" alt="The STM32 NUCLEO F446RE" width="50%"/>

| Feature | Specs |
| -------- | ------- |
| CPU | ARM Cortex-M4 |
| Clock | 180 MHz |
| DAC | 2x Channels, 12-bit |
| Flash Memory | 512 kB |
| SRAM | 128 kB |

This was my first time ever using an STM32, and I assumed it would be like programming an Arduino. Yeah. It turns out coding an STM32 is nothing like the basic shit I had been doing in Arduino...

Firstly, the software. After a quick bit of googling, I downloaded two bits of software:
- STM32CubeMX (v6.18.1), configuration tool
- STM32CubeIDE (v2.2.0), development environment

My initial question was "which do I need to download". From a quick search, the Cube MX software came with some graphical user interface, and I assumed this was for coding noobs who are afraid of code, and Cube IDE is for serious people. I was wrong, and you really need both bits of software. I came to find Cube MX is essential for navigating the gazillions of possible configurations that you could use when setting up these boards. I spent much more time in Cube MX configuring things than I would ever have imagined coming into this project. The output of Cube MX is basically a project that you can then import into Cube IDE to then modify for your exact purposes.

The STM32 learning curve turned out to be a cliff wall... you will fall and hurt yourself frequently, but eventually you will find the route up.
 
<img src="./images/cubemx_intro.png" alt="First looks at Cube MX" width="100%"/>

There is also new version of CubeMX "STM32CubeMX2", which targets newer boards and HAL (Hardware Abstraction Layer) libraries that I didn't get into on this project.

## Triangles: A Basic STM32 Test Project

My first test project was to simply display triangular waveforms via the DAC. Even this was non-trivial. I just wanted a single DAC channel for now. I could. If I go into the details, we'll be here all day, but the basic challenges were:
- Setting up the DAC (you need a trigger)
- Setting up the trigger (you need a timer)
- Setting up timers (you need to figure out the clock configuraiton and periods etc)
- Figuring out the clock configuration...
- Figuring out how to add a square wave that I could use as a reliable oscilloscope trigger
- Using a PWM channel on the same clock as the clock I was triggering the DAC
- ...

When you hit "generate code" in CubeMX it shits out an entire repo of HAL libraries with about 30 awkwardly named source files and a main.c with literally about 500 lines from the get-go. Welcome to STM32, this is your "blank" project. (Granted, many of the 500 lines are overbearing commented placeholder sectons)

I had barely left CubeMX before running into my first crippling challenge: the PWM channel wasn't PWM'ing. "Why isn't it running? Is the clock running?.. yes, the clock is running. Am I definitely looking at the correct pin? Is my scope broken? Do I need to turn the channel of the clock on?..." After about 3 hours of debugging I learnt that I had my pulse width set to zero. This is the default value for PWM channels, apparently. All of this was before getting into the ins-and-outs of DMA / buffering etc.. Gaah. I just wanted one (1) basic analogue trace to look at on my oscilloscope...

With a triangle wave and square PWM wave finally generating, I tried to understand what on earth frequency I was generating. It turns out this is not 100% trivial either.

$$
f_{timer} = \frac{f_{clock}}{(1+\text{Prescaler})(1+\text{Period})}
$$

The prescaler value I used throughout this whole project was zero. The remainder of the equation makes sense: you count a number of clock cycles (defined by the integer $\mbox{Period}$), and you get a resulting frequency. What isn't obvious is that there are many different clock sources used on an STM32, and you need to know which your DAC (or timer) is being driven by. This is the "clock configuration" screen in CubeMX.

<img src="./images/clocks_intro.png" alt="Clock configuration screen in Cube MX" width="100%"/>

So what on Earth are we looking at? It turns out that the STM32 Nucelo F446RE uses two APBs (Advanced Peripheral Bus). The timers and DAC will sit on one of these ABPs, and its the clock rate of this ABP that you need to be concerned with. These busses are described in the helpfully-named RM0390 document. This is a 1321 page reference manual (there are many manuals we need to consult...) for the STM32F446xx boards. The critical table appears in Section 2.1.8 "AHB/APB bridges".

<img src="./images/busses_F446RE.png" alt="F446RE Busses" width="70%"/>

From here, you can see that the DAC and TIM2 timer (the one I happened to be using) sit on the APB1, so this is the clock rate that defines the rate to use in the $f_{timer}$ equation. This is just the rate that DAC updates. The number of DAC samples in the DAC waveform sets the frequency of the triangular wave that is actually seen on the scope:

$$
f_{triangle} = \frac{f_{timer}}{N_{\mbox{samps}}}
$$

/// git commit

For the next stage of difficulty, I wanted to add a second DAC channel. If I could add a second DAC channel, I'd have most of the difficult parts of the project out of the way (or so I thought).

Adding a second DAC channel is easy, right? Just copy and paste the code for the first chanel and change a few names here and there, right?.. well, probably some people might be able to pull this off from within CubeIDE... but not me. There is a heck of a lot of stuff to set up, and the  The easiest way to add the second DAC channel is to go back to the drawing board in CubeMX. In doing this, I quickly realised I needed to start a fresh CubeMX project. I don't remember the exact details, but whatever settings I had been using previously was apparently incompatible with enabling a second DAC channel, so everything needed starting from scratch. Okay, it probably didn't need to be started from absolute scratch, but I was drowning in information and starting from scratch was the safest option.

I will skip the details, but I was able to get two arbitrary waveforms being populated and DMA'ing with an accompanying PWM trigger.

## Attempting to Add a Third Axis

So obviously there are only 2 DAC channels on the Nucleo F446RE, but I needed 3 channels for x,y and z. For the z axis, my thinking was that I might be able to use the duty cycle of a PWM channel. By modifying the duty cycle of the PWM channel once per x-y value, I might be able to get away without a third analogue channel.

To do this, I believed I needed a separate clock to the DAC trigger clock (in hindsight, this was not the case). I wanted the second clock to tick much faster (because I got confused) so I decided to use a DAC channel update frequency of 1 MHz (reasonable with about 50k pixels that I wanted to draw at 20 Hz) and a PWM update frequency of 8 MHz. In hindsight, these could have been updating at the same frequency. I was learning, okay?

Taking this approach meant I needed another timer, which meant I needed to go back into CubeMX. One thing led to another and I decided to make another completely fresh project again. Setting up the exact specifics of the DMA and clock interaction is too much info at this stage, but I will describe the specifics of the configuration with diagrams later. We have more failures to talk about before we get there.

For this stage, it's sufficient to know that the PWM duty cycle duration is controlled by the CCR (Capture / Compare Register). CCR1 for CH1 for a given timer. Yes, a single timer can have multiple channels, or no channels at all, if you don't want them.

The aproach for DMA-writing to CCR1 is different from the DMA approach used for DAC, and I learnt that even if you specifically set up a timer to trigger a non-DAC DMA stream request in CubeMX, you still need to manually add the line

```
__HAL_TIM_ENABLE_DMA(&htim2, TIM_DMA_UPDATE); 
```

to the code to enable the timer to actually be able to perform the DMA requests. I believe the reason I had to do this is because I use `HAL_DMA_Start_IT` to start the timer, rather than `HAL_TIM_Base_Start_DMA` (which itself contains the `__HAL_TIM_ENABLE_DMA` line). I don't need this if only using the timer to trigger DAC (the method the DAC uses is different, apparently).

This version of the repo has the relevant channels and DMAs configured:

https://github.com/raculver/phosphotography/blob/3642c0c9e5e70544de985c7f8d9b74819babce45/stm32/Core/Src/main.c

## Flash Memory vs SRAM
<a id="SRAM"></a>

My initial plan was to create (x,y,z) voltages in Python and send these to the STM32 over USB Serial (UART). One problem I wasn't expecting to run into on this project was that I would struggle fulfil the basic requirement of storing the (x,y,z) data on the board required to display a single image. My test image at this stage was 240 by 180 pixels. I had included a 10% retrace period on each row (completely unnecessary in retrospect), then an aditional row to slew back up the y axis after working the final row. The idea of the retrace period is to give the scope time to scan back to the first position on the row.

<img src="./images/" alt="Image showing the concept of retrace" width="70%"/>

This came to 180 × (240 + 24 retrace) + 24 retrace = 47544 samples in total, which I wanted to store directly in the DMA ring buffers, and use a timer to loop through the 3 ring buffers in a synchronised manner.

Let's just assume that x, y, and z are all 8-bit (1 byte) values. This gives 3 × 47544B = 142.6 kB for a full image. It's fine, I have 512 kB of flash memory on the board, right? Well, apparently this 512 kB is purely for our program itself, and can't be used as RAM during runtime. For this, we need SRAM, of which the F446RE has 128 kB. I believe it's possible to read from / write to flash during runtime, but this is much slower than SRAM.

Long story short, I didn't have enough ram to store even one image. Bear in mind that I would also need SRAM for other variables in my programme too. 

What to do when you simply don't have enough RAM to store an image? There were several options around this problem:
1) Reduce the image resolution. I didn't want to do this, because the image dimensions were already very small by modern standards, and it felt too easy. Also, the rest of the programme has other variables for (ring buffers and other stuff), so how much headroom would I need to create by trimming a few pixels here and there? There had to be better options.
2) Don't store x and y at all, but generate these during runtime. This was an attractive option, as it instantly reduced my RAM size requirements by a factor of three. I did test this modification - more on this later.
3) Don't use 8-bit values for z. If I was using only 8 discrete greyscale values because of my PWM intensity approach, I only actually needed 3-bits per z value. I ended up using this modification also.

If that's storing the image, the buffers presented a slightly separate problem. I had originally expected that I would be able to just store a whole image in my 3 DMA ring buffers. That obviously wouldn't be the case because of the SRAM size, so my design becamne to use smaller buffers, and constantly repopulate the buffers during runtime, and limit SRAM consumption using options (2) and (3) above. There's an added complexity that the DMA buffers need to be the same bit depth as the destination being written to. For the DAC, this means 16-bit uint (we don't have 12-bit data types), and 32-bit uint for the PWM CCR1 register.

Interestingly, this means my original naive approach of "just store the image in the DMA ring buffers, why store image data twice?" would have actually required 47544 × (2B + 2B + 4B) = 381 kB of data! Hopefully this illustrates the rationale of storing image data separately from the ring buffers.

## Dynamic X-Y Scan Generation

It should be said that the computational expense of computing an x-y scan with retrace logic is significant. The calculation (my calculation, anyway) included several divisions and modulo operations. There will be more efficient ways of doing this, but my Cortex-M4 became significantly consumed by these operations, and this problem would eventually lead me to move away from the F446RE altogether...

I have gone back and forth on the row stepping algorithm used, but to be honest, I think the whole retrace approach was misguided. I'm not displaying images at rates high enough to warrant it, and my 50 MHz Tektronix 2225 seems to handle the raster just fine (although, the 50 MHz bandwidth isn't quite what you get in x-y mode).

Also, all rows were being scanned left-to-right. In everything else I was struggling with on this project, it never occured to me to raster in a zig-zag pattern, reducing the need for a retrace period. This would have been computationally much simpler, and reduced the need for a retrace period.

## 3-Bit Z Values

As mentioned, I had to use 3-bit greyscale values for my z samples to limit my SRAM usage. Since my Z values were being PWM-driven, I had to DMA the duty cycle of this PWM waveform to vary the intensity. For 3-bit values, this requied enough PWM flexibility to enable 8 unique duty cycles for each x-y sample.

IMPORTANT. At this phase of the project, I got confused and thought for some reason that if I was writing 8 unique duty cycle lengths (3-bit values) at 1 MHz, then I would need to have the timer actually running at 8 MHz to be able to divide the 1 MHz period into 8 elements. This is almost correct, but not quite. In STM32, there is a difference between clocks and timers. PWM waveforms are derived from timers, and timers are derived from clocks. You can have a *timer* running at 1 MHz, PWM'ing at 1 MHz. The number of unique duty cycle lengths you can have depends on the number of *clock* cycles that defines your timer period. In this case, the APB1 bus clock. If the total 1 MHz period is 8 (period = 7) or more clock cycles, then you can have 8 or more unique duty cycles... Forgive me for this confusion, because it takes me all the way until Part 3 to resolve this confusion.

At this point, my PWM frequency was 8 times the DAC frequency, meaning while I might have had 8 (or more) unique intensity values I can play with (equivalent to a 3-bit value per pixel), I also had 8 periods of this waveform for each x-y sample. This was completely unneccesary, but as I say, I was confused.

To store these values, I decided to use an 8-bit array, as there are no native 3-bit datatypes. The length of the 8-bit array that I ended up using was 18750, which came from 50000 (roughly 47544 samples with a bit of headroom) times by 3, divided by 8. 

50000 × 3 / 8 = 18750

This means that a 18750 long 8-bit array will be large enough to store 50k 3-bit samples.

From Python, these functions discretise uint8 values (0-255) to values 0-7 an creates a byte array from these values.

```
def convert_8bit_to_3bit(z8):
    z3 = z8 // 32
    return z3

def convert_3bit_to_binary(z3_array):
    output = bytearray()
    bit_buffer = 0
    bits_used = 0
    
    for z3 in z3_array:
        bit_buffer |= z3 << bits_used           # put 3 bits in bit buffer
        bits_used += 3                          # keep count of bits used
        
        if (bits_used >= 8):                    # if we've reached a whole byte
            output.append(bit_buffer & 0xFF)    # AND the first 8 bits (255 in binary)
            bit_buffer >>= 8                    # wipe the byte we just stored
            bits_used -= 8                      # keep track of bits used
            
    if (bits_used > 0):                         # non-integer bytes occupied
        output.append(bit_buffer & 0xFF)        # load in the remaining values
        
    return output
```

This binary dataset is sent over UART and stored in an 8-bit variable on the STM32.

On the STM32, the algorithm below rips 3-bit variables from the 8-bit storage variable. This function pulls out a 3-bit value at the index location and returns it as a uint8.

```
uint8_t Convert3BitBufferTo8Bit(uint8_t *data, uint32_t index){
	uint32_t bit_index = index * 3;			// find the bit position of the value
	uint32_t byte_index = bit_index / 8;	// find the index of the byte with the starting bit
	uint32_t offset = bit_index % 8;		// find the extra gubbins beyond the integer byte

	uint32_t word = data[byte_index];		// somewhere in this word is our 3 bit number
	if (offset > 5){						// checks if the 3 bits cross into the next byte
		word |= (uint32_t)data[byte_index + 1] << 8; //append the next byte to the word (left shift by a byte)
	}

	return (word >> offset & 0x07);			// shift right by the number of bits, then AND with 00000111
```


Loading these into the CCR1 DMA buffer, the number then needs to be converted to uint32, as uint32 is the data type of the pulse width variable.

```
uint8_t val = Convert3BitBufferTo8Bit(z_value_store, i % z_value_3bit_count);
sample_array_z[(offset + i) % MAX_SAMPLES] = (uint32_t)val;
```

## Learning to Debug in STM32 Cube IDE

I believed most of the code was baically correct, but an image wasn't being drawn. What was being plotted was a horizontal line that slowly scanned up the screen, then reset every three seconds. When I started debugging things on the oscilloscope and checking my expected waveform frequencies of the ramps from X and steps on Y (back to what I had learnt from tinkering with triangle ramps earlier), I found that both X and Y waveforms were considerably slower than expected... especially the Y channel, that had a total period of about 3 seconds (0.33 Hz)!

After lots of testing to improve the efficiency of my x-scan, I could get my x sawtooth to display at the expected rate of 3.7 kHz (my goal for achieving ~20 Hz at that time). The y-stepping was still only possible at 0.33 Hz or so. I was able to improve this a little bit by using test triangle waveforms again, but I was not able to get both channels firing at rates that made sense. I had given up looking at the z axis at this point... I had no idea what the PWM was doing. I had lowered my ambitions to just drawing a solid square for now.

I spent a lot of time understanding the debugging and Live Expression functionality within STM32CubeIDE, and after a lot of debugging and trying to understand what could be causing the apparenty reduction in frequency, two tools became very useful:
- Using a counting variable in each of the DMA callback functions (one variable for each of the x and y channels).
- Using a counting variable for idle CPU iterations (simply a counter in the `while(1){}` loop in `main()`).

The counters revealed that the DMA callbacks for x and y channels were not being serviced at identical rates as they should have been for their identical buffer sizes, and apparently my `idle_cpu_ctr` in main was pinned on zero, despite being right there in the main while loop!

```
while (1){
	idle_cpu_ctr++;
}
```

Checking the scope after lots of debugging, my x-y was rastering a square, but would occasionally blink a flat line. This was presumably when the y-callback function hadn't been serviced and the buffer was empty.

<video width="80%" controls>
  <source src="https://github.com/raculver/phosphotography/blob/main/writeup/images/blink.mp4" type="video/mp4">
</video>

These symptoms indicated that the ARM Cortex-M4 was being 100% utilised by servicing the DMA requests. In hindsight, my clock settings for this stage of the project were 80 MHz across the board. I would have been able to more than double the clock to the Cortex System Timer (max available for this board is 180 MHz). This may have fixed most of my problems, but I had naively assumed up to now that the board is a 180 MHz board, so the CPU is chucking data around at 180 MHz, right?.. nope. I had configured the processor to 80 MHz.

<img src="./images/clocks_80MHz.png" alt="80 MHz clock settings on the Nucleo F446RE. If only I'd known..." width="100%"/>

As someone doing a programming project, I expected most of my problems would be lurking in the code itself, and when I said earlier that I spent far more time than I expected fixing problems in STM32 Cube MX, this is the kind of thing I meant. The configuration of the board is everything. If the STM32 learning curve is a cliff face, people new to the STM32 should know that CubeMX is your preparation for the climb.

I believed that I was out of options with the STM32 Nucleo F446RE, so reached out to my other board I had on my shelf... The much more capable (and more expensive) STM32 Nucleo H753ZI, with its 480 MHz Cortex M7.

# Part 2: Getting More Serious with the STM32 Nucleo H753ZI
Part 1 was me learning the absolute basics of STM32. At this point, I had started a fresh project at least 3 or 4 times now, but I had learnt a lot. In Part 2, the focus was using what I'd learnt to move forward in a much more deliberate and planned way.

I had decided to the Nucleo H753ZI, which had considerably better specs than the F446RE.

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
    - Target 8 MHz rate... see my confusion in Part 1 as to why I chose this frequency.
    - DMA of CCR for the PWM channel
    - There will be 50k unique samples (one sample will last for 8 PWM ticks, i,e, a full x-y period).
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

For this project, I chose TIM2 as my PWM clock and TIM4 as my clock that generates my DMA requests. The reason for needing two clocks is that my PWM clock needs to tick 8 times faster than the clock triggering my DMA requests to enable me to use the PWM duty cycle to modulate the intensity of each pixel, as described in Part 1.

Why not use TIM2 and TIM5, you ask? Well, that's a good quesiton. They have the highest spec and are indended to be everyone's primary choice for timing. Why wouldn't you use them?

The reason comes down to me needing to synchronise the two timers. Previously, I had been starting both timers for DAC (x,y) and PWM (z) using software timing. This creates some unpredictable delay beween the pixel scan and the intensity modulation. To properly synchronise these timers, one needs to use "slave mode" on the Timer configuration. To use this, a trigger source is required, and the options are a bunch of weird shit labelled stuff like "ITR1", "ITR2" etc..

<img src="./images/timer_config_H7.png" alt="Timer configurations for the H753ZI" width="100%"/>

What are these, I asked? Well these are the Internal Trigger (ITR) options. If I had actually RTFM'ed the 3300 page manual, I would already know that ITR1 is obviously the setting that slaves TIM4 to TIM2 (But seriously, there's a whole section of it in the manual and the tables give all the info you need (if you can find it, that is)).

Here's the relevant table from RM433 [[2]](#ref2).

<img src="./images/ITR_choice.png" alt="Internal Trigger Options for Timer Trigger Sources" width="100%"/>

As you can see, it's actually not possible to slave TIM2 to TIM5 or vice-versa, but it is possible with TIM2 and TIM4, hence my selection of these timers. In some cases, this might mean a compromise on timer bit depth for timer co-synchronisation.

The timer configuration for driving the DAC and TIM2-CH1 CCR1 DMA (the DMA that sets the Z-channel PWM duty cycle register) are shown in the diagram below. It may seem convoluted to trigger the PWM DMA for TIM2 with TIM4, but the reason I took this approach is that the number of samples in all three (x,y,z) channels will be identical. CCR1 (z) needs to be updated every time (x,y) update. Hence, we have this weird dependency loop. 

Remember that despite spending all this time in CubeMX configuring things, you still need to manually enable the timer's ability to trigger the type of DMA request that we're using here. The fugly function call to do this is (see my note on the `HAL_DMA_Start_IT` approach):

```
__HAL_TIM_ENABLE_DMA(&htim4, TIM_DMA_UPDATE); 
```

The timing design I ended up using is shown below.

<img src="./images/timing_diagram_h7.svg" alt="The timer triggering architecture I had chosen." width="80%"/>

A potential consequence of this setup is that CCR1 might be 1 DMA sample behind the other two channels, as I think the TIM4 TRGO event (the trigger output event that is set to "Update Event") fires when the period count ends. I didn't sweat this issue, becuase the DAC itself will have some output buffer lag which might also delay a few pixels here and there. I have designed the code in a way that I can (manually) dial in offsets into the DMA buffer start position to correct for these effects.

Another important but fiddly consideration (probably not a factor here, but something worth thinking about) is the CCR1 "output compare preload" option for the Tim2-CH1 PWM channel. Enabling the preload option means that the compare value (that dictates the duty cycle: whether the PWM voltage output is high or low) is stored prior to the period start, so if we overwrite CCR1 during a period, the duty cycle doesn't instantly change the active waveform for this PWM period. An alternative route is to offset one timer's CNT register prior to starting TIM2, but I prefer the ring buffer offset option.

To replicate what I was using in Part 1 with the Nucleo F446RE, I used the following clock, period and prescaler settings.

| Timer | Bus Clock (APB1) | Prescaler | Period | Freq |
| -------- | ------- |
| TIM2 | 240 MHz | 0 | 29 | 8 MHz |
| TIM4 | 240 MHz | 0 | 239 | 1 MHz |

As with Part 1, you can tell which Advanced Peripheral Bus (APB) the timers are on by consulting the RM0433 document, Table 8 [[2]](#ref2). 

<img src="./images/busses_H753ZI.png" alt="The table that describes the peripherals on each bus." width="80%"/>

The STM32 clock configuration screen is too large to add here, but just know the APB1 timer was set to 240 MHz.

In hindsight, my approach to having a higher PWM frequency didn't make any sense, and the period of 30 clock divisions per sample was not only unneccesary but was very awkward, as it didn't divide nicely with the 3-bit number system I had been using. In the next part of this project, I overhaul this aspect completely.

## Configuring UART

The board comes with 4 UART and 4 USART peripherals. I'm not really sure what the difference is between UART and USART, but I do know that I struggled for a while to get my STM32 talking to my Python code over the COM port.

<img src="./images/USART_H7.png" alt="USART note in the user guide... only one is for COM port." width="80%"/>

The reason was because I had chosen USART1. A peek in the UM2407 User Manual [[3]](#ref3) has a whole section on Virtual COM port (VCP), and Table 10 revealed that USART3 was the correct peripheral to be using. What was really weird was that enabling USART3 in Cube MX didn't actually work right away. I had to manually set the pins I was using to PD8 and PD9. By default it had set these to PB10 and PB11! It just goes to show the wits you have to have about you when using the STM32.

## Memory Management Engineering

One problem I had in Part 1 was that I just didn't have enough SRAM for even one image, whilst I largely solved this problem, moving to a board with more headroom would allow me to explore higher resolutions / bit depths later.

What I found interesting learning about SRAM was that although the Nucleo H753ZI nominally has 1 MB of SRAM, that SRAM isn't all in one place. It's actually distributed across different busses and different bus matrices, as shown in the bus matrix diagram from Figure 3 of the datasheet [[1]](#ref1).

<img src="./images/bus_matrix_H7.png" alt="The amazing bus matrix of the H753xI." width="80%"/>

What the diagram shows is that we get three chunks of SRAM in the APB D2 domain, then we get a big block of AXI SRAM in the advanced extensible interface (AXI) D1 domain.

Consulting the text in Section 2.4 "Embedded SRAM" of RM0433 [2], the The addresses of SRAMs 1-3 are consecutive, so they can be used contiguously. AXI SRAM has a completely different address, so SRAMs aren't interchangable.

By default the compiler will make the program shove runtime variables into the AXI SRAM (512 kB). For fun, I wanted to precalculate x and y (which I was unable to do in Part 1 because of SRAM limitations). I would store these in AHB SRAM in D2, while storing the z-values in the AXI SRAM.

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
│           ├── main.c					// Main
│           ├── stm32h7xx_hal_msp.c		// MCU Support Package, defines pins, buffer types etc
│           └── stm32h7xx_it.c			// Defines interrupt (it) handlers
│	
└── Drivers
    ├── stm32h7xx_hal_dac.c				// Standard DAC peripheral functions
	├── stm32h7xx_hal_dma.c				// DMA configuration
    ├── stm32h7xx_hal_uart.c			// UART communication
    ├── stm32h7xx_hal_tim.c				// Timer configuration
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

I mentioned previously that CubeMX auto-generates - quite frankly - an unreasonable amount of commented lines in its auto-generated code. I personally find these reams of comments extremely distracting and they generally just add to the number of lines you need to scroll through. Nobody reads them... or so I thought.

It turns out that CubeMX reads them, and if you don't place your custom code neatly inside the fenced areas, it will completely overwrite your existing code when you hit the "Generate Project" button. It doesn't even warn you that it's going to overwrite your code. I had assumed there would be some clever diff checking, but no, it just looks for its own auto-generated comments and deletes anything outside the marked area!

``` 
  /* USER CODE BEGIN */
	// user code here
	// you can put your code here if you'd like to
	// please don't put your code anywhere else!
  /* USER CODE END */
```

I almost lost several hour's worth of work because I used CubeMX to reconfigure a ring buffer.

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

# References
1. <a id="ref1"></a>https://www.st.com/resource/en/datasheet/stm32h753vi.pdf "STM32H753xI Datasheet")
2. <a id="ref2"></a> https://www.st.com/resource/en/reference_manual/rm0433-stm32h742-stm32h743753-and-stm32h750-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf "RM0433 Reference Manual")
3. <a id="ref3"></a> https://www.st.com/resource/en/user_manual/um2407-stm32h7-nucleo144-boards-mb1364-stmicroelectronics.pdf "UM2407 User Manual")


# Part 3: Optimising The Approach

Part 1 was me learning the absolute basics of STM32, and Part 2 was me developing this and progressing with the solution design in a much more deliberate way. Part 3 is now me untangling a few weeds and learning more about debugging with the STM32.

## Discovery of PWM Misconception

My intention of changing the clock settings was to see if I could get ~ 43 Hz refresh rate on the CRT for a 240 by 180 pixel image. This would be roughly double my setup in Part 2, and would hopefully reduce the noticable flickering of the image...

As described in Part 1, for some stupid reason I thought the PWM duty cycle resolution was set by the timer frequency, not the parent clock frequency. This was plain wrong and it was in trying to optimise the refresh rate that I discovered this. I believe this misconception was aggrovated by my genuine need when using the F446RE to use 3-bit numbers to preserve SRAM. One benefit of this misconception was that it forced me to use two clocks and a slave mode. I only ever needed one clock, but without this weird setup I would never have learnt about slave modes, TRGO update events and ITR tables...

Anyway, I stuck with the unnecessary dual clock setup. The revised timer settings I used are below.

| Timer | APB1 Timer Clock | Prescaler | Period | Timer Freq |
| -------- | ------- | -------- | ------- | ------- |
| TIM2 | 240 MHz | 0 | 127 | 1.875 MHz |
| TIM4 | 240 MHz | 0 | 127 | 1.875 MHz |

Remembering that the timer frequency is given by:

$$
f_{timer} = \frac{f_{clock}}{(1+\text{Prescaler})(1+\text{Period})}
$$

The benefit of the `period = 127` timing is that it maps the PWM duty cycle perfectly onto 7-bit greyscale values, meaning that I could just downshift the original 8-bit greyscale pixel value to get the required duty cycle for that sample. Bow that SRAM issues were a thing of the past (due to the H753ZI upgrade), I was no longer bound to 3-bit greyscale.

The revised settings meant, however, that DMA interrupts were happening at roughly twice the rate as before, so I also doubled the Coretex M7 clock rate (just in case) from 240 MHz to 480 MHz (ABP1 timer clock remains at 240 MHz). If the CPU was able to service the 1 MHz DMA outputs when clocked at 240 MHz, it should have been able to service 1.875 MHz DMA outputs when clocked at 480 MHz.

My clock settings at this stage are shown below.
<img src="./images/clocks_H7_480.png" alt="480 MHz cortex settings on the Nucleo H7." width="80%"/>

## Side Notes on Hardware Capability

Before I discuss whether simply doubling my frequencies helped display an image at twice the rate (to reduce the flicker) I put some thought into whether the Nucleo hardware was actually capable of churning out these frequencies or whether my Tektronix scope was able to really receive them.

### The DAC Limitations
Firstly, the Application note AN4566 (Rev 6) shows in Table 2 (below) that the maximum DAC rate expected is about 40.8 Msps. I was trying to get it to write 1.875 Msps per channel, so no limitation there. [[1]](#AN4566)

<img src="./images/AN4566_table2.png" alt="The Application Note showing Maximum sampling rate for busses and DACs." width="80%"/>

Secondly, the datasheet suggests that the board has "12-bit D/A Converters (1 MHz)", as shown in the snippet below. This most likely refers to the electrical response of the DAC channel, rather than the max sampling frequency. [[2]](#h7datasheet)

<img src="./images/analog_peripherals_h7_datasheet.png" alt="The analogue peripheral specs shown on the datasheet." width="50%"/>

This is expanded on in the "Electrical Characteristics" section of the datasheet, where the `tSettling` time is described as being the time taken to go from the lowest value to the highest value, and settle to within 1 LSB (least significant bit). Apprently this settling time is typically 1.7 microseconds, which corresponds to approximately 3 pixel's worth of time. This will be affected by the capacitance of the load, which is apparently why you should use the ×10 probes.

<img src="./images/h7_dac_electrical_characteristics.png" alt="The DAC electrical characteristics for the H7" width="80%"/>

I later updated the raster algorithm from what I had been using left-to-right, row-by-row scan pattern to a Serpentine pattern, meaning that large jumps in x-y were not expected, meaning the DAC electrical characteristics should not have been a limiting factor.

### The DMA Limitations
There is a question whether the DMA could ever become the bottleneck for writing to the DAC. I have not been able to find an outright number that specifies how many samples the DMA can write samples to the DAC buffer, but it seems safe to assume this limit will be much higher than the "maximum DAC rate" of 40.8 Msps described on the datasheet. In this case, I stopped looking for specifics about the DMA write rates.

### The Tektronix 2225
If we can produce samples at 1.875 MHz, can the 50 MHz oscilloscope detect them? Well it turns out that you would be naive to assume that 50 MHz meant 50 MHz bandwidth when in x-y mode. As can be seen from the Tek 2225 Operator's Manual 070-6298-01, the bandwidth in X-Y mode is 2 MHz for the X-Y channels, and 5 MHz for the Z channel. Either way, this bandwidth is compatible with the optimised 1.875 MHz update rate. [[3]](#tek070-6298-01)

<img src="./images/Tek2225Specs.png" alt="Tech specs for Tek 2225 x-y mode." width="60%"/>

### Cortex-M7

As mentioned previously, if the CPU was able to service the previous 1 MHz DMA outputs when clocked at 240 MHz, it should now be able to service 1.875 MHz DMA outputs when clocked at 480 MHz.

### Conclusions on Hardware

From this, I concluded that roughly doubling the sampling frequency to 1.875 MHz would improve the image and would be compatible with the hardware.

## Did The Hardware Simply Work at 1.875 MHz?

No. Despite my working in the previous section, after doubling the clock rate, the image looked noticably more choppy, and I saw that my CPU counter (described at the end of Part 1) was pinned at zero. This suggested that the CPU was being 100% consumed by DMA interrupts and I had hit the limitations of the Cortex-M7, in the same way that I had hit the limitations of the Cortex-M4 earlier in the project.

... or so I thought! Frankly, this didn't make any sense to me, so I decided to look harder at the numbers. 

The STM32 lets you directly count CPU cycles during the code.

```
// Data Watchpoint and Trace Cycle Counter for debugging
uint32_t cycle_start = DWT->CYCCNT;
	....
cycle_count = DWT->CYCCNT - cycle_start;
```

Note that this requires some setup, as can be seen in the `main.c`.
https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/stm32/H7_experiment/Core/Src/main.c#L545

I placed this cycle counter measurement in my `FillDACBuffers()` function, to see how many cycles the CPU was completing per execution of the function. This function refills all three buffers - a design simplification from earlier to ensure all three buffers are being filled at the same rate. This funcitons runs every half buffer length, corresponding to 512 samples. Monitoring this in the STM32CubeIDE's Live Expression viewer in debug mode, I saw that approximately 140k cycles were being executed each function call.

<img src="./images/cycle_count_140k.png" alt="Debugging the H7 clock cycles. 140k cycle count." width="100%"/>

The time it takes to deplete the DMA buffer is given by 

$$
t_{buf/2} = \frac{N_{buf}/2}{f_{DMA}} = \frac{512}{1.875} = 273.1\mbox{μs}
$$

This corresponds to:

$$
N_{cyc} = t × f_{DMA} = (273.1 \mbox{μs}) × (480 \mbox{MHz}) = 131 \mbox{k Cycles}
$$

Basically, the half buffer depletes in 131 k cycles. This means we have 131 k cycles to get the other half of the buffer full until the DMA starves to death. Our problem was that the function to refill these buffers was taking 140 k cycles... hence, the DMA was stalling. It's till not clear to me why this problem appeared when I increased frequencies, but I do end up finding a fix for it later. The problem definitely did not exist during Part 2 of the project.

### Approach 1: Increase the Buffer Size?

The first thing I tried was to increase the buffer size. This would obviously increase the number of cycles in the `FillDACBuffers()` function required to refill the buffers, but maybe it was non-linear? Maybe it was better to have a longer buffer... Long story short, no, it looked basically linear. Doubling the buffer length would double the half-buffer cycle budget to 261 k cycles, but increased the cycle count in the function to 280 k cycles. The severity of the problem was identical to before.

<img src="./images/cycle_count_280k.png" alt="Debugging the H7 clock cycles. 280k cycle count." width="100%"/>

### Approach 2: Improve the Code Efficiency

Returning the half-buffer length to 512, I tried everything I could to reduce the cycles in the `FillDACBuffers()` function. Things I thought would result in fewer cycle counts consistently resulted in higher cycle counts! I never did manage to reduce the cycle count to 140 k cycles. Somehow I had already arrived at an extremely efficient implementation of this function. At this point, the function was simply pulling data from the large storage array and plonking it in the buffer. Nothing complex, and all modulo and division operations had already been removed...

https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/stm32/H7_experiment/Core/Src/main.c#L607

What was interesting was that even temporarily commenting out lines, such as the z refil line actually made the cpu cycle count increase! This just goes to show how wacky the compiler optimisations can be under the surf... wait a sec... compiler optimisations!

### Approach 3: Modifying the Compiler Optimisation

I was aware that debug builds mode might cause performance problems, but I was unsure how to investigate these problems outside of debug mode... thankfully (luckily?) the STM32CubeIDE comes with options for compiler optimisations. These can be found in:

```
Project
 > Properties
  > C/C++ Build
   > Settings
    > MCU / MPU GCC Compiler
     > Optimization
```

<img src="./images/stm32_compiler_optimisation.png" alt="Optimisation options for the Stm32 compiler." width="100%"/>

Simply changing this option from "None -O0" to "Optimize -O1" brought the cycle count down from 140 k to 30 k, well below our 131 k cycle budget. You can also see that the CPU counter that lives in the `main()` while loop now was imcrementing, as expected.
	
<img src="./images/cycle_count_30k.png" alt="Debugging the H7 clock cycles. 30k cycle count." width="100%"/>

This was not a "satisfying" fix, but it make me wonder what would have been possible with the Nucleo F446RE after all... I found the quantitative approach of having a ballpark figure for CPU cycle budget immensely helpful, and knowing that we can potentially slash this through compiler optimisations will be extremely valuable going forward into other projects.

## Raster Improvements

Previously, I had been using a Z-shaped raster method, shown [[here]](#sram). I was not a fan of this method, as the x-voltage is a discontinuous saw tooth, which might pose problems for the DAC tSettling time and the probably the scope bandwidth. For this reason, I implemented two different test raster algorithms in Python. As someone familiar with how best to "not do" things in Python, I need to stress here that these algorithms were deliberately written in a non-Pythonic way, to enable me to easily translate them into c code, hence the for loops are verbose and expanded.

https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/image_loader/raster_functions.py

The first algorithm I implemented was a Boustrophedon pattern, named after the approach used in some Ancient Greek writing that uses alternating left-right, right-left directions for each row. Ironically, this method was used to reduce hand movement and eye movement when writing and reading on tablets. Some things never change.

<img src="./images/scan_boustrophedon.svg" alt="The boustrophedon raster." width="70%"/>

The second algorithm I implemented I called a "Serpentine" pattern, although I'm not sure this is strictly correct as I haven't found it referred to as this anywhere else.

<img src="./images/scan_serpentine.svg" alt="The serpentine raster." width="70%"/>

Although I wrote the initial prototype raster patterns in Python, I ended up implementing the serpentine raster in `main.c`, while also overhauling the Python COM client so that only the flattened z image and width and height needs to be sent over. This drastically simplifies the UART comms. Also, I had been temporarily been computing the off board and sending data for all three channels. This is three times slower, unsurprisingly, and UART is already slow. In the end, I only send z data and compute the raster on-board.

https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/stm32/H7_experiment/Core/Src/main.c#L746
https://github.com/raculver/phosphotography/blob/3061a1531b203617bd06df2a6cf175394b2a0baa/image_loader/send_image.py

## The State of the Retrace Correction Period

Retrace logic was one of the first things I wrote in Python in Part 1, but after modifying the raster, I was unsure whether it was necessary. The images using the serpentine raster pattern showed that there was some noticable overshoot. Comparing with the figure of the theoretical waveforms for x and y in the previous section, the y axis slews no faster than the x axis during the loop closure, and in all cases, when one axis is slewing, the other axis is stationary. It's actually not clear to me why the overshoot occurs.

<img src="./images/overshoot_status_without_retrace.png" alt="X-Y overshoot without retrace correction." width="70%"/>

I enabled my old, rudimentary retrace logic (it just adds zeroed samples to the end of the samples) and it became apparent that it wasn't working as intended.

<img src="./images/overshoot_status_with_retrace.png" alt="X-Y overshoot with a (poorly attempted) retrace correction." width="70%"/>

Also, the retrace samples are nominally zeroed, but from the figure, it can be seen that corresponds to full intensity. This could be a bug with the greyscale to z channel PWM duty cycle interpretation.

At this point, all retrace logic has been disabled... I like the overshoot. It shows it's not an AI-generated image.

# References
1. <a id="AN4566"></a>https://www.st.com/content/ccc/resource/technical/document/application_note/6f/35/61/e9/8a/28/48/8c/DM00129215.pdf/files/DM00129215.pdf/jcr:content/translations/en.DM00129215.pdf "Application Note AN4566")
2. <a id="h7datasheet"></a>https://www.st.com/resource/en/datasheet/stm32h753vi.pdf "STM32H753xI Datasheet")
3. <a id="tek070-6298-01"></a>https://docs.ampnuts.ru/eevblog.docs/Tektronix/TEK%202225%20Operation.pdf "Tektronix 2225 Operators Manual 070-6298-01")