# GRAVEDRIFT, the plugin

**Play with Nola's machine.**

![The GRAVEDRIFT plugin: Nola Drift's own FM-1, with a live screen, seven knobs, fourteen buttons and twenty-seven keys](docs/plugin.png)

GRAVEDRIFT is a haunted dungeon synth: ghost choirs, old horns, an accordion, a bone flute, and Nola Drift's own voice, in a cathedral
that blooms. It began as [free firmware](https://github.com/SammiBabe666/gravedrift) for a small synth, the M-VAVE FM-1. This is the same synth inside
your music software, or on its own as an app. The code that makes the sound is the firmware's own, and a test checks that it plays the same,
sample for sample.

**This is an early test version.**

## Where it runs

| | Plugin | App |
| --- | --- | --- |
| Mac (Apple silicon and Intel, macOS 10.13 and later) | AU, VST3 | yes |
| Windows | VST3 | yes |
| Linux | VST3 | yes |

## Playing it

You need nothing but a computer.

- **With a mouse:** click the keys and buttons, and drag the knobs up or down, or use the wheel. Hold HOME for the menu. Right-click a button to keep it held.
- **With the computer's keyboard, in the app:** the letters are on the keys. **Z** and **X** move lower and higher, **space** plays and stops, **1 to 4** pick
  the voice, **up** and **down** change its sound, **Return** is REC, and **Esc** is HOME. In Logic and GarageBand, use their own Musical Typing.
- **With a MIDI keyboard or a sequencer:** plug it in and play.

- **MIDI: one voice.** Whatever you play goes to the voice picked on the screen. Click it for **four voices**: channels 1 to 4 play voices 1 to 4.
- **Follows the song.** Your song sets the tempo and starts and stops the sequencer. Click it for its own tempo.
- **Patterns.** MIDI program changes 0 to 63 load patterns A01 to D16 (channel 9, HOME menu › MIDI › PATTERN CH), where your software passes them on.
- **Everything is saved with your song:** all 64 patterns, the projects and the sounds.
- **The app** also follows a MIDI clock from a sequencer you plug in. Choose your keyboard in Options › Audio/MIDI Settings.

## Installing on a Mac

It is not checked by Apple, so macOS needs a hand. Unzip it, open Terminal, type `bash` and a space, drag `install_mac.sh` into the window, and press
Return. Then open Logic, GarageBand or Ableton again.

## Building it

CMake 3.22 or later and a C++17 compiler: `cmake -S . -B build && cmake --build build --config Release`. JUCE is fetched for you.
`tools/make_engine.sh` remakes the engine from the firmware.

## Credits and licence

GPL-3.0. Made from [GHOULBOX](https://github.com/jasonpersinger/ghoulbox-fm1-dungeon-synth) by **Jason Persinger**, built on
[Felucca](https://github.com/hugelton/Felucca) by **Leo Kuroshita** (Hügelton Instruments): most of its engines and sounds are their work. Please support
the originals. All of it in [LICENSING.md](LICENSING.md). Unofficial, and not affiliated with M-VAVE.
