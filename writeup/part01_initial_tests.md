# Part 1: Mountaineering with the STM32 Nucleo F446RE

## Requirements

The initial project requirements were (you will see how these became refined as the project evolved):
- The ability to raster x-y voltages.
- The ability to modulate z.
- All three channels must have impeccable synchronisation.
- To be able to display reasonably-sized images (approx 256 pixels by 256 pixels) at close-to or above 30 Hz.

## Picking the STM32 Nucleo F446RE

For some reason I had an STM32 Nucleo F446RE in my possession (it was my first STM32 and looked like a fun board, so I bought one on a whim). It seemed like a reasonable choice at the time. Two 12-bit DAC channels, a 180 MHz clock and a bunch of other "peripherals" I'd heard of but never consciously used.. UART, SPI, I<sup>2</sup>C etc. Sounds good right? I technically needed a third analogue channel for the z axis, but that's a problem I'd figure out the answer to later.

<img src="./images/NUCLEO-F446RE.jpg" alt="The STM32 NUCLEO F446RE" width="50%"/>

| Feature | Specs |
| -------- | ------- |
| CPU | ARM Cortex-M4 |
| Clock | 180 MHz |
| DAC | 2x Channels, 12-bit |
| Flash Memory | 512 kB |
| SRAM | 128 kB |

This was my first time ever using an STM32, and I assumed it would be like programming an Arduino. Yeah. It turns out coding an STM32 is nothing like the basic stuff I had been doing in Arduino...

Firstly, the software. After a quick bit of googling, I downloaded two bits of software:
- STM32CubeMX (v6.18.1), configuration tool
- STM32CubeIDE (v2.2.0), development environment

My initial question was "which do I need to download". From a quick search, the Cube MX software came with some graphical user interface, and I assumed this was for coding noobs who are afraid of code, and Cube IDE is for serious people. I was wrong, and you really need both bits of software. I came to find Cube MX essential for navigating the gazillions of possible configurations that you could use when setting up these boards. I spent much more time in Cube MX configuring things than I would ever have imagined coming into this project. The output of Cube MX is basically a project that you can then import into Cube IDE to then modify for your exact purposes.

The STM32 learning curve turned out to be a cliff wall... you will fall and hurt yourself frequently, but eventually you will find the route up.
 
<img src="./images/cubemx_intro.png" alt="First looks at Cube MX" width="100%"/>

There is also new version of CubeMX "STM32CubeMX2", which targets newer boards and HAL (Hardware Abstraction Layer) libraries that I didn't get into on this project.

## Triangles: A Basic STM32 Test Project

My first test project was to simply display triangular waveforms via the DAC. Even this was non-trivial. I just wanted a single DAC channel for now. If I go into the details, we'll be here all day, but the basic challenges were:
- Setting up the DAC (you need a trigger)
- Setting up the trigger (you need a timer)
- Setting up timers (you need to figure out the clock configuration and periods etc)
- Figuring out the clock configuration...
- Figuring out how to add a square wave that I could use as a reliable oscilloscope trigger
- Using a PWM channel on the same clock as the clock I was triggering the DAC
- ...

When you hit "generate code" in CubeMX it shits out an entire repo of HAL libraries with about 30 awkwardly named source files and a main.c with literally about 500 lines from the get-go. Welcome to STM32, this is your "blank" project. (Granted, many of the 500 lines are overbearing commented placeholder sections).

I will talk through some of HAL Driver files that are created by Cube MX in Part 2.

I had barely left CubeMX before running into my first crippling challenge: the PWM channel wasn't PWM'ing. "Why isn't it running? Is the clock running?.. yes, the clock is running. Am I definitely looking at the correct pin? Is my scope broken? Do I need to turn the channel of the clock on?..." After about 3 hours of debugging I learnt that I had my pulse width set to zero. This is the default value for PWM channels, apparently. All of this was before getting into the ins-and-outs of DMA / buffering etc.. Gaah. I just wanted one (1) basic analogue trace to look at on my oscilloscope...

With a triangle wave and square PWM wave finally generating, I tried to understand what frequency I was generating. It turns out this is not 100% trivial either.

$$
f_{timer} = \frac{f_{clock}}{(1+\text{Prescaler})(1+\text{Period})}
$$

The prescaler value I used throughout this whole project was zero. The remainder of the equation makes sense: you count a number of clock cycles (defined by the integer $\mbox{Period}$), and you get a resulting frequency. What isn't obvious is that there are many different clock sources used on an STM32, and you need to know which your DAC (or timer) is being driven by. This is the "clock configuration" screen in CubeMX.

<img src="./images/clocks_intro.png" alt="Clock configuration screen in Cube MX" width="100%"/>

So what on Earth are we looking at? It turns out that the STM32 Nucelo F446RE uses two APBs (Advanced Peripheral Bus). The timers and DAC will sit on one of these ABPs, and its the clock rate of this ABP that you need to be concerned with. These busses are described in the helpfully-named RM0390 document. This is a 1321 page reference manual (there are many manuals we need to consult, all with random names...) for the STM32F446xx boards. The critical table appears in Section 2.1.8 "AHB/APB bridges". [[1]](#RM0390)

<img src="./images/busses_F446RE.png" alt="F446RE Busses" width="70%"/>

From here, you can see that the DAC and TIM2 timer (the one I happened to be using) sit on the APB1, so this is the clock rate that defines the rate to use in the $f_{timer}$ equation. This is just the rate that DAC updates. The number of DAC samples in the DAC waveform sets the frequency of the triangular wave that is actually seen on the scope:

$$
f_{triangle} = \frac{f_{timer}}{N_{\mbox{samps}}}
$$

For the next stage of difficulty, I wanted to add a second DAC channel. If I could add a second DAC channel, I'd have most of the difficult parts of the project out of the way (or so I thought).

Adding a second DAC channel is easy, right? Just copy and paste the code for the first channel and change a few names here and there, right?.. well, probably some people might be able to pull this off from within CubeIDE... but not me. There is a heck of a lot of stuff to set up, and the  The easiest way to add the second DAC channel is to go back to the drawing board in CubeMX. In doing this, I quickly realised I needed to start a fresh CubeMX project. I don't remember the exact details, but whatever settings I had been using previously was apparently incompatible with enabling a second DAC channel, so everything needed starting from scratch. Okay, it probably didn't need to be started from absolute scratch, but I was drowning in information and starting from scratch was the safest option.

I will skip the details, but I was able to get two arbitrary waveforms being populated and DMA'ing with an accompanying PWM trigger.

## Attempting to Add a Third Axis

So obviously there are only 2 DAC channels on the Nucleo F446RE, but I needed 3 channels for x,y and z. For the z axis, my thinking was that I might be able to use the duty cycle of a PWM channel. By modifying the duty cycle of the PWM channel once per x-y value, I might be able to get away without a third analogue channel.

To do this, I believed I needed a separate clock to the DAC trigger clock (in hindsight, this was not the case). I wanted the second clock to tick much faster (because I got confused) so I decided to use a DAC channel update frequency of 1 MHz (reasonable with about 50k pixels that I wanted to draw at 20 Hz) and a PWM update frequency of 8 MHz. In hindsight, these could have been updating at the same frequency. I was learning, okay?

Taking this approach meant I needed another timer, which meant I needed to go back into CubeMX. One thing led to another and I decided to make another completely fresh project again. Setting up the exact specifics of the DMA and clock interaction is too much info at this stage, but I will describe the specifics of the configuration in much more detail in Part 2. We have more failures to talk about before we get there.

For this stage, it's sufficient to know that the PWM duty cycle duration is controlled by the CCR (Capture / Compare Register). CCR1 for CH1 for a given timer. Yes, a single timer can have multiple channels, or no channels at all, if you don't want them.

The approach for DMA-writing to CCR1 is different from the DMA approach used for DAC, and I learnt that even if you specifically set up a timer to trigger a non-DAC DMA stream request in CubeMX, you still need to manually add the line

<a id="TIM_ENABLE"></a>
```
__HAL_TIM_ENABLE_DMA(&htim2, TIM_DMA_UPDATE); 
```

to the code to enable the timer to actually be able to perform the DMA requests. I believe the reason I had to do this is because I use `HAL_DMA_Start_IT` to start the timer, rather than `HAL_TIM_Base_Start_DMA` (which itself contains the `__HAL_TIM_ENABLE_DMA` line). I don't need this if only using the timer to trigger DAC (the method the DAC uses is different, apparently).

This version of the repo has the relevant channels and DMAs configured:

https://github.com/raculver/phosphotography/blob/3642c0c9e5e70544de985c7f8d9b74819babce45/stm32/Core/Src/main.c

## Flash Memory vs SRAM
<a id="SRAM"></a>

My initial plan was to create (x,y,z) voltages in Python and send these to the STM32 over USB Serial (via Universal Asynchronous Receiver-Transmitter, UART). One problem I wasn't expecting to run into on this project was that I would struggle fulfil the basic requirement of storing the (x,y,z) data on the board required to display a single image. My test image at this stage was 240 by 180 pixels. I had included a 10% retrace period on each row (I removed this later), then an additional row to slew back up the y axis after working the final row.

The idea of the retrace period is to give the scope time to scan back to the first position on the row, to minimise the analogue trace "overshoot" phenomenon.

<img src="./images/retrace.svg" alt="Image showing the concept of retrace" width="70%"/>

This came to 180 × (240 + 24 retrace) + 24 retrace = 47544 samples in total, which I wanted to store directly in the DMA ring buffers, and use a timer to loop through the 3 ring buffers in a synchronised manner.

Let's just assume that x, y, and z are all 8-bit (1 byte) values. This gives 3 × 47544B = 142.6 kB for a full image. It's fine, I have 512 kB of flash memory on the board, right? Well, apparently this 512 kB is purely for our program itself, and can't be used as RAM during runtime. For this, we need SRAM ("Static" RAM), of which the F446RE has 128 kB. I believe it's possible to read from / write to flash during runtime, but this is much slower than SRAM.

Long story short, I didn't have enough SRAM to store even one image. Bear in mind that I would also need SRAM for other variables in my programme too. 

What to do when you simply don't have enough RAM to store an image? There were several options around this problem:
1) Reduce the image resolution. I didn't want to do this, because the image dimensions were already very small by modern standards, and it felt too easy. Also, the rest of the programme has other variables (for ring buffers and other stuff), so how much headroom would I need to create by trimming a few pixels here and there? There had to be better options.
2) Don't store x and y at all, but generate these during runtime. This was an attractive option, as it instantly reduced my RAM size requirements by a factor of three. I did test this modification - more on this later.
3) Don't use 8-bit values for z. If I used - say - only 8 discrete greyscale values because of my PWM intensity approach, I only actually needed 3-bits per z value. I ended up using this modification also.

If that's storing the image, the buffers presented a slightly separate problem. I had originally expected that I would be able to just store a whole image in my 3 DMA ring buffers. That obviously wouldn't be the case because of the SRAM size, so my design became to use smaller buffers, and constantly repopulate these buffers during runtime, and limit SRAM consumption using options (2) and (3) above. There's an added complexity that the DMA buffers need to be the same bit depth as the destination being written to. For the DAC, this means 16-bit uint (we don't have 12-bit data types), and 32-bit uint for the PWM CCR1 register.

Interestingly, this means my original naive approach of "just store the image in the DMA ring buffers, why store image data twice?" would have actually required 47544 × (2B + 2B + 4B) = 381 kB of data! Hopefully this illustrates the rationale of storing image data separately from the ring buffers.

## Dynamic X-Y Scan Generation

It should be said that the computational expense of computing an x-y scan with retrace logic is significant. The calculation (my calculation, anyway) included several divisions and modulo operations. There will be more efficient ways of doing this, but my Cortex-M4 became significantly consumed by these operations, and this problem would eventually lead me to move away from the F446RE altogether...

I have gone back and forth on the row stepping algorithm used, but to be honest, I think the whole retrace approach was misguided. I'm not displaying images at rates high enough to warrant it, and my 50 MHz Tektronix 2225 seems to handle the raster just fine (although, the 50 MHz bandwidth isn't quite what you get in x-y mode).

Also, all rows were being scanned left-to-right. In everything else I was struggling with on this project, it never occurred to me to raster in a zig-zag pattern, reducing the need for a retrace period. This would have been computationally much simpler, and reduce the need for a retrace period. Eventually, in the latter parts of this project, I implement improved raster patterns.

## 3-Bit Z Values

As mentioned, I decided to use 3-bit greyscale values for my z samples to limit my SRAM usage. Since my Z values were being PWM-driven, I had to DMA the duty cycle of this PWM waveform to vary the intensity. For 3-bit values, this requied enough PWM flexibility to enable 8 unique duty cycles for each x-y sample.

IMPORTANT. At this phase of the project, I got confused and thought for some reason that if I was writing 8 unique duty cycle lengths (3-bit values) at 1 MHz, then I would need to have the timer actually running at 8 MHz to be able to divide the 1 MHz period into 8 elements. This is almost correct, but not quite. In STM32, there is a difference between clocks and timers. PWM waveforms are derived from timers, and timers are derived from clocks. You can have a *timer* running at 1 MHz, PWM'ing at 1 MHz. The number of unique duty cycle lengths you can have depends on the number of *clock* cycles that defines your timer period. In this case, the APB1 bus clock. If the total 1 MHz period is 8 (period = 7) or more clock cycles, then you can have 8 or more unique duty cycles... Forgive me for this confusion, because it takes me all the way until Part 3 to resolve this confusion.

At this point, my PWM frequency was 8 times the DAC frequency, meaning while I might have had 8 (or more) unique intensity values I can play with (equivalent to a 3-bit value per pixel), I also had 8 periods of this waveform for each x-y sample. This was completely unneccesary, but as I say, I was confused.

To store these values, I decided to use an 8-bit array, as there are no native 3-bit datatypes. The length of the 8-bit array that I ended up using was 18750, which came from 50000 (roughly 47544 samples with a bit of headroom) times by 3, divided by 8. 

50000 × 3 / 8 = 18750

This means that a 18750 long 8-bit array will be large enough to store 50k 3-bit samples.

From Python, these functions discretise uint8 values (0-255) to values 0-7 and creates a byte array from these values.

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

At this point, I believed most of the code was basically correct, but an image wasn't being drawn. What was being plotted was a horizontal line that slowly scanned up the screen, then reset every three seconds. When I started debugging things on the oscilloscope and checking my expected waveform frequencies of the ramps from X and steps on Y (back to what I had learnt from tinkering with triangle ramps earlier), I found that both X and Y waveforms were considerably slower than expected... especially the Y channel, that had a total period of about 3 seconds (0.33 Hz)!

After lots of testing to improve the efficiency of my x-scan, I could get my x sawtooth to display at the expected rate of 3.7 kHz (my goal for achieving ~20 Hz at that time). The y-stepping was still only possible at 0.33 Hz or so. I was able to improve this a little bit by using test triangle waveforms again, but I was not able to get both channels firing at rates that made sense. I had given up looking at the z axis at this point... I had no idea what the PWM was doing. I had lowered my ambitions to just drawing a solid square for now.

I spent a lot of time understanding the debugging and Live Expression functionality within STM32CubeIDE, and after a lot of debugging and trying to understand what could be causing the apparently reduction in frequency, two tools became very useful:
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

These symptoms indicated that the ARM Cortex-M4 was being 100% utilised by servicing the DMA requests. Looking back at this part of the project later, I discovered my clock settings for this stage of the project had been 80 MHz across the board. I would have been able to more than double the clock to the Cortex System Timer (max available for this board is 180 MHz). This may have fixed most of my problems, but I had naively assumed up to now that the board is a 180 MHz board, so the CPU is chucking data around at 180 MHz, right?.. nope. I had configured the processor to 80 MHz.

<img src="./images/clocks_80MHz.png" alt="80 MHz clock settings on the Nucleo F446RE. If only I'd known..." width="100%"/>

When I said earlier that I spent far more time than I expected fixing problems in STM32 Cube MX, this is the kind of thing I meant. The configuration of the board is everything. As someone expecting a programming project, I expected most of my problems would be lurking in the code itself. The truth is that a lot of problems can be fixed (and discovered) in CubeMX. If the STM32 learning curve is a cliff face, people new to the STM32 should know that CubeMX is your preparation for the climb.

I believed that I was out of options with the STM32 Nucleo F446RE, so reached out to the other board I had on my shelf... The much more capable (and more expensive) STM32 Nucleo H753ZI, with its 480 MHz Cortex M7.

The story continues in [Part 2: Getting More Serious with the STM32 Nucleo H753ZI](part02_serious_design.md).

# References
1. <a id="RM0390"></a>https://www.st.com/resource/en/reference_manual/rm0390-stm32f446xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf "RM0390 Reference manual")