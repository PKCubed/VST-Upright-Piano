# Upright Piano

I sampled my family's upright piano. I recorded everything with my Zoom H5, including different note intensities, different mic positions, using the quiet pedal to put felt in front of the strings, as well as the intimate sounds of the mechanics of the piano, and the sound of fingers tapping and hitting the keys.

I'm making this free and open source for anyone to use!

<img width="908" height="545" alt="image" src="https://github.com/user-attachments/assets/4993c457-84fc-4d28-a447-9c7bd20abd82" />

## Controls
- Knock - An adjustment of the amount of hammer and wood knock is added under each note.  
- Mechanics - The level of the mechanical sounds of the piano: key taps, key releases, and pedal noises.  
- Tone - just a brightness/darkness EQ placed on the piano, but not the mechanical sounds.  
- Soften - This adds an attack time to the ADSR envelope of the sounds played.  
- Release - This is the release time of the ADSR envelope of the sounds. At 0.7s, it sounds the most natural to the actual dampers in the real piano.  
- Drift - This adds a pitch warble to the piano.  
- Tuning - This knob selects between in tune and as recorded. Because the original recorded piano hadn't been tuned in around 10 years, I tuned the samples in post as the detune caused it to sound worse than it actually is with only every 4th key being sampled and interpolating between them.  
- Room - Introduces a nice room reverb to give the piano a space.  
- Volume - Adjusts the overall output volume of the plugin.  
---
- Quiet Pedal - Turning this on switches to the samples recorded with the quiet pedal on. These include recordings from above, and from behind the piano, as they have a very different sound.  
- Sustain Pedal - Holds the notes until you release the pedal. The advantage of this control is that it plays the recorded sustain pedal noises (mechanics). In your DAW, you may want to link your MIDI pedal to this control and disable "Foot pedal controls note off".  

## Details
This plugin runs as a 64-bit VST3 on Windows, Linux, and Mac, and also as an Audio Unit on Mac (for Logic and GarageBand). It's been tested standalone and in FL Studio so far. The Mac version is new and hasn't been tried in a music program yet. I built it upon the DPF framework, which of course uses Pugl for windowing, and PlutoVG for graphics.

## Requirements
Right now, this plugin requires about 175MB of memory while open, and 110MB of disk space (about twice that on Mac, which gets both the VST3 and the Audio Unit).

## Installation Instructions
1. Download the zip for your system from the [Releases page](../../releases) and unzip it.
2. On Windows and Linux, copy the whole `UprightPiano.vst3` folder into your VST3 folder, replacing the older one if you have it:
   - **Windows:** `C:\Program Files\Common Files\VST3`
   - **Linux:** `~/.vst3` (create it if it doesn't exist)

   On **Mac**, double-click `Install Upright Piano.pkg` instead. If macOS blocks it, go to System Settings > Privacy & Security and click "Open Anyway".
3. Rescan plugins in your music program. In FL Studio, that's Options > Manage plugins > Find installed plugins.

Full instructions are included in each download.


## Credits
FreeType Project - Fonts (Cardo and Fira Sans)

## License
- Code: MIT, see [LICENSE](LICENSE)
- Recordings and samples: CC BY 4.0, see [LICENSE-CC-BY-4.0](LICENSE-CC-BY-4.0). You can use them for anything, including commercial work, as long as you credit PKCubed.
- Built with DPF, Pugl and PlutoVG. Portions of this software are copyright (C) The FreeType Project (www.freetype.org). Fonts: Cardo and Fira Sans. Their licenses are in [packaging/third-party-licenses.txt](packaging/third-party-licenses.txt).

Music you make with this plugin is yours. No credit needed.
