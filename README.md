# Upright Piano
A VST3 plugin by PK Cubed

I sampled my family's upright piano. I recorded everything with my Zoom H5, including different note intensities, different mic positions, using the quiet pedal to put felt in front of the strings, as well as the intimate sounds of the mechanics of the piano, and the sound of fingers tapping and hitting the keys.

I'm making this free and open source for anyone to use!

## Controls
Knock - An adjustment of the amount of knocking samples to be added.
Mechanics - The level of the mechanical sounds of the piano such as pedal and hammer movements and key taps
Tone - just a brightness/darkness EQ placed on the piano, but not the mechanical sounds.
Soften - This adds an attack time to the ADSR envelope of the sounds played
Release - This is the release time of the ADSR envelope of the sounds. At 0.7s, it sounds the most natural to the actual dampers in the real piano.
Drift - This adds a pitch warble to the piano.
Tuning - This knob selects between in tune and as recorded. Because the original recorded piano hadn't been tuned in around 10 years, I tuned the samples in post as the detune caused it to sound worse than it actually is with only every 4th key being sampled and interpolating between them.
Room - Introduces a nice room reverb to give the piano a space.
Volume - Adjusts the overall output volume of the plugin.

Quiet Pedal - Turning this on switches to the samples recorded with the quiet pedal on. These include recordings from above, and from behind the piano, as they have a very different sound.
Sustain Pedal - This elongates the release of all played notes. It also adds sustain pedal noise, which you may want to link to your midi keyboard to actually achieve. Otherwise, you can just use long notes in your sequencer.

## Details
This plugin runs as a 64-bit VST3 on Windows, Linux, and in the near future, Mac. It's been tested standalone and in FL Studio so far. I built it upon the DPF framework and PlutoVG for graphics.

## Requirements
Right now, this plugin requires nearly 700MBs of memory while open.
