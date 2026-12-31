# Phosphotography

Dec 2026

This is a mostly chronological report of how I carried out this project, and my learnings along the way. For a more succinct description of the finished product, please see [Link].

# Introduction
The motivation behind this project was that I love playing with my Tektronix 2225 oscilloscope, and I just wanted to find an interesting use case for the Z-modulation feature, which, as far as I know is completely absent on all modern, digital oscilloscopes. For this reason, I decided to start this project, with the goal of rendering images on the oscilloscope screen.

<img src="./images/Tek2225.jpeg" alt="Behold, the Tektronix 2225." width="80%"/>

Another motivator for the project was that whilst I had used Arduino microcontrollers before, I had never needed to set up Direct Memory Access (DMA) and DAC buffering with robust hardware timing. These skills would be needed to raster through an image of several 10'000s of pixels at (at least) 30 Hz. The DMA and hardware timing and synchronisations skills are looking increasingly relevant for my job, so this project couldn't have come at a better time, really

I'm not suggesting this is a ground breaking project by any means. Quite the opposite, actually. But I wanted to do it to learn the STM32.

Also, the idea of rendering images on glowing green phosphor is just fucking cool.

# Contents

- [Part 1: Mountaineering with the STM32 Nucleo F446RE](part01_initial_tests.md)
- [Part 2: Getting More Serious with the STM32 Nucleo H753ZI](part02_serious_design.md)
- [Part 3: Optimising The Approach](part03_optimising.md)
- [Part 4: Amplifying the Z axis](part04_z_amplification.md)
