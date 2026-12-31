# Part 4: Imrpoving the Contrast through Z Amplification

The Tektronix Z modulation accepts 0-5V. This voltage is inversely related to the intensity, so 0V corresponds to max brightness, while 5V corresponds to minimum brightness.

The problem with the STM32 Nucleo is that the DAC and PWM channels are only capable of a maximum of 3.3V at their output. This means the board is not able to fully turn off the beam through the Z modulation.

For this reason, I wanted to test methods to amplify the Z channel, to improve contrast. 

There are two approaches I tested:
- Operational Amplifers. These are mostly used for amplification in analogue circuitry. They can also be used to invert analogue signals or perform differential amplification. The problem is that they are slow.
- Level shifters. These are for digital signals and simply convert logic at one voltage to a different voltage.

## Op Amp Approach: LT1632CN8 (Analog Devices)

My future aspirations are to eventually drive the Z axis from a the DAC of a second STM32 board (this will teach me about external boards and comms between boards). Even though I'm still using the PWM for this phase of the project, it means that I'm generally interested in analogue amplification, so wanted to try out op amps anyway...

From my reading, op amps are specified by a gain-bandwidth. This means you trade-off gain for bandwdith,

$$
\mbox{BW}_{out} = \frac{\mbox{GBW}}{\mbox{Gain}}
$$

To convert from 3.3 V to 5V, I would need a gain of 1.5. The op amp I had selected was a rail-to-rail LT1632CN8, which has a gain-bandwidth of 45 MHz, meaning a bandwidth of 30 MHz. Seemed fine... great, actually. My pixels were being drawn at 1.875 MHz, so 30 MHz should have been no problem, right?

Well, it turns out that slew rate is also part of the spec, and the LT1632CN8 has a typical slew rate of 22 V/µs. This means to get from 0 to 5 V it will require 4.4 µs (VERY different to what I expected from the bandwidth spec). For my 1.875 MHz pixels, this means it will take ~8 pixels to span the full contrast range (about 3% of the width of the image). Unfortunately I didn't understand this prior to this experiment, and as you'll see... the results look BAAAD.

### Looking at Results in the Time Domain

The setup is shown below. R1 was a 10 kΩ resistor and R2 was a 10 kΩ potentiometer, configured to 5.06 kΩ.  The "decoupling" capacitors used were 0.1 µF and 10 µF for the electrolytic. These were connected over Vcc+ and Vcc-.  The LT1632CN8 contains two channels, so the second channel was terminated using a voltage-follower setup. The +5 V was gained from the STM32 5V supply pin.

<img src="./images/z_amp/LT1632_application.jpeg" alt="LT1632 Setup" width="40%"/>

Looking at an LT1632-friendly signal first, the triangle wave for the x channel is shown below. The reason I'm showing this is to prove that it can amplify signals with a gain of 1.5 (the voltage per division settings are equal for both channels). Both channels are being measured through x10 probes, so the scale is weird. Also, note my scope time calibration is a factor of 2 out... it measures half the real period. The signals are being connected via x10 probes, so the voltage scale is strange.Looking at an LT1632-friendly signal first, the x triangle wave is shown below.

<img src="./images/z_amp/LT1632_gain_x.jpeg" alt="Op amp gain on x channel" width="40%"/>

It was clear that the op amp was able to amplify 3.3 V to 5 V. The question now was whether or not it could do so at the rates required for the z axis.

Now looking at the actual signal that I wanted to amplify - the PWM on the z channel - this means zooming in a LOT on the time axis. I sent a homogenous mid-grey image to be displayed. This should correspond to a regular square wave on the z channel. The amplified z signal looked very ugly, had a notable phase shift and the max amplitude was WORSE (the voltage per division settings are equal for both channels). Tweaking the potentiometer helped the amplitude a little bit, but I was never able to get Vz' to surpass 3.3 V. (note my scope time calibration is a factor of 2 out... it measures half the real period).

<img src="./images/z_amp/LT1632_gain_z_ttl.jpeg" alt="Op amp gain on z PWM channel" width="40%"/>

The third trace I looked at is a bit of a confusing to explain.... I was interested to see whether the op amp would be applicable to a future DAC-driven Z channel that I proposed earlier. To phrase this as a question: if I modulated a DAC output at the rate that I would need to to drive pixel intensity, would this op amp setup be able to amplify the signal from 3.3 V to 5 V at the required rate? I think from the earlier discussion of slew rate, you can guess the answer, but I wanted to see. 

For this experiment, I converted the CCR1 register values from 7-bit to 12-bit and temporarily fed these into the buffer for the one of the DAC channels. Then, I UART'ed a grey picture with alternating white-black stripes to create a square wave in the CCR1 register values. Think of this as a DAC-driven square wave, at 1.875 MHz. The conversion between the square wave and CCR register values is a bit confusing, because of the PWM polarity. Large CCR values means long PWM-low periods (avering to high scope intensity). It's confusing so I've added markers between period boundaries, and drawn on the CCR1. Anyway, here are the results. What I didn't do was plot the raw DAC output, which would have been more interesting.

<img src="./images/z_amp/LT1632_gain_y_as_z.jpeg" alt="Op amp gain on analogue z mock-up" width="40%"/>

The PWM channel shows that each stripe is 2 pixels wide (I tried with 1 pixel wide and the results were bad...). The PWM trace also shows that the duty cycle isn't spanning the full range for some reason. I haven't debugged this at the time of writing, but I expect this is the contrast auto rescaling. I need to look at this again in more detail. The ringing on the PWM trace was due to dodgy grounding on the oscilloscope probe.

For fun, I calculated the slope on Vz', and I estimated it's approximately 3.6 V/µs. The slew rate specified to be around 22 V/µs typical (11 V/µs minimum), but this is for unity gain. I seem to be getting much slower slew than expected for some reason.

### Effects on Image Quality

Configuring back to the normal x,y,z setup, the effect on the rastered image was somewhat surprising... the image was overall much brighter with the amplifier (it was basically attenuating the Z voltage), but the darks did seem better too... It's possible that in the dark parts of the image, the op amp actually does bring Vz' closer to 5 V than without. It's hard to pick out on camera, but the spatial resolution of high contrast features (around the landing gear struts, for example) is much worse with the op amp.

<img src="./images/z_amp/LT1632_contrast_without.jpeg" alt="LT1632 Setup" width="70%"/>
<img src="./images/z_amp/LT1632_contrast_with.jpeg" alt="LT1632 Setup" width="70%"/>

Overall the inclusion of the op amp on image quality improved the contrast but saturated at high greyscale value, and produced noticable artefacts and loss of spatial resolution. The image without the op amp looked better overall, even though the photos here look worse.

## Level Sifter Approach: SN74AHCT125 Buffer

## Op Amp Approach 2: ADA4851-1 Plus SOIC-DIP Adapter 

Slew rate: 375 V/µs

...
