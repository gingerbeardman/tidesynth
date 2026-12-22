# TideSynth
SoundFont2 synthesizer library in a single C/C++ file

## Overview

TideSynth is a software synthesizer using SoundFont2 sound bank files. It's my fork of [TinySoundFont](https://github.com/schellingb/TinySoundFont) by Bernhard Schelling, changed to play SoundFonts more accurately and to run well on slow machines. I made it for the music in my game Stuntopia, which runs on the Nintendo Wii.

The library is a single C header file so it is extremely simple to integrate in your C/C++ projects.

```c++
#define TIDESYNTH_IMPLEMENTATION
#include "tidesynth.h"

...

tidesynth* synth = tidesynth_load_filename("soundfont.sf2");
tidesynth_set_output(synth, TIDESYNTH_MONO, 44100, 0); //sample rate
tidesynth_note_on(synth, 0, 60, 1.0f); //preset 0, middle C
short HalfSecond[22050]; //synthesize 0.5 seconds
tidesynth_render_short(synth, HalfSecond, 22050, 0);
```

## What's different from TinySoundFont

The starting point is TinySoundFont as of November 2026 ([a3621a1](https://github.com/schellingb/TinySoundFont/commit/a3621a1)). The links below go to the TinySoundFont issues and pull requests where each problem was reported or a fix was proposed.

### More accurate

- **Instrument levels:** a font's attenuation is applied at 0.04 dB per centibel, as Sound Blaster hardware and FluidSynth do, so instruments balance the way the font's author intended. ([#96](https://github.com/schellingb/TinySoundFont/issues/96))
- **Filter resonance:** half of the resonance is taken off the note's level, so resonant sounds are no longer too loud. ([#95](https://github.com/schellingb/TinySoundFont/issues/95))
- **Modulators:** the velocity, key and mod wheel modulators in instruments and presets are played, along with the SoundFont specification's default ones. They're worked out once, as each note starts. ([#105](https://github.com/schellingb/TinySoundFont/issues/105))
- **Velocity:** the default curve is the specification's, and a font can replace it. ([#97](https://github.com/schellingb/TinySoundFont/issues/97))
- **Mod wheel:** it adds vibrato, by the amount it's at when a note starts. (also proposed in [PR #125](https://github.com/schellingb/TinySoundFont/pull/125))
- **Volume and expression:** controllers 7 and 11 follow General MIDI's curve, squared rather than cubed. ([#53](https://github.com/schellingb/TinySoundFont/issues/53))
- **Modulation envelope:** the attack has the right curve, and lasts as long as the font says whatever the velocity. ([#94](https://github.com/schellingb/TinySoundFont/issues/94))
- **Volume envelope:** decay and release fall 96 dB over their time rather than 80 dB, so notes don't ring on too long. ([#73](https://github.com/schellingb/TinySoundFont/issues/73))
- **Interpolation:** each output sample is made from four samples of the sound rather than two, for brighter highs and less aliasing.
- **Exclusive classes:** a closed hi-hat only cuts off an open one on its own channel.

### Fixes

- **Voice limit:** when every voice is in use, a new note takes over the oldest one instead of being dropped. ([#117](https://github.com/schellingb/TinySoundFont/issues/117))
- **Reset all controllers:** the pitch wheel, mod wheel, sustain pedal and expression are reset, and volume, pan and bank are left alone, as MIDI's RP-015 says. ([PR #119](https://github.com/schellingb/TinySoundFont/pull/119))
- **`tidesynth_channel_get_pan`:** it returns the right value. ([#120](https://github.com/schellingb/TinySoundFont/issues/120))
- **Undefined behaviour:** negative sample offsets are no longer left-shifted. ([#108](https://github.com/schellingb/TinySoundFont/issues/108), [PR #110](https://github.com/schellingb/TinySoundFont/pull/110))
- **Custom maths functions:** the square root macro has the name the code uses, `TIDESYNTH_SQRTF`. ([PR #124](https://github.com/schellingb/TinySoundFont/pull/124))

### Faster and smaller

- **Half the sample memory:** samples stay as the 16-bit PCM in the font rather than being converted to floats.
- **Fixed-point resampling:** done a block at a time, without converting between integers and floats for every sample.
- **Fewer slow maths calls:** the powers and tangents needed for every block are kept until they change, or come from quick table and series versions.
- **Silent voices end early:** a note that has faded 88 dB below its peak gives up its voice. ([#73](https://github.com/schellingb/TinySoundFont/issues/73))
- **Big-endian support:** fonts load on machines like the Wii. (also proposed in [PR #125](https://github.com/schellingb/TinySoundFont/pull/125))

On an Apple silicon Mac, playing three songs with the GeneralUser GS font takes about the same CPU time as TinySoundFont (1 to 5% less) with all of the accuracy work included, and 36 MB of memory rather than 65 MB.

### New

- **Reverb send:** `tidesynth_set_send` fills a mono buffer with each instrument's share, from the font and controller 91, for you to run through your own reverb. ([#24](https://github.com/schellingb/TinySoundFont/issues/24))

### Not done yet

- Chorus, and a built-in reverb. ([#24](https://github.com/schellingb/TinySoundFont/issues/24))
- Modulators driven by other controllers, or that change a note already sounding. ([#105](https://github.com/schellingb/TinySoundFont/issues/105))
- Checks for damaged or malicious SoundFont files, so only load fonts you trust. ([#123](https://github.com/schellingb/TinySoundFont/issues/123))

## Moving from TinySoundFont

The API is the same with new names: `tsf_` becomes `tidesynth_`, `TSF_` becomes `TIDESYNTH_`, and `tsf.h` becomes `tidesynth.h`. Expect the balance between instruments to change, so check your levels.

TideSynth is a separate project. Please report any problems [here](https://github.com/gingerbeardman/tidesynth/issues), not to TinySoundFont.

## Documentation

The API documentation can be found on [top of the library source code](tidesynth.h).

There are also [examples available](examples) which come with a sample SoundFont file and build and play sound on Windows, Linux and macOS with no further dependencies. `tml.h`, TinySoundFont's MIDI file loader, is included unchanged.

## Dependencies

C standard libraries for fopen, math and malloc (can be removed by providing custom functions with #defines).

## Credits

- [TinySoundFont](https://github.com/schellingb/TinySoundFont) by Bernhard Schelling, which almost all of this code comes from.
- [SFZero](https://github.com/stevefolta/SFZero) by Steve Folta, which TinySoundFont is based on.
- The people who reported and investigated the problems linked above, especially [mrbumpy409](https://github.com/mrbumpy409), whose detailed accuracy reports guided much of this.

## License

TideSynth is available under the [MIT license](LICENSE), the same as TinySoundFont.
