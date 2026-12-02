# Improv Toolkit

A desktop practice companion for improvisers on any instrument. It plays chords, bass and a click
through a built-in synth, shows you what's coming, and gives you exercises to push your playing.

Written in C++17 with Qt 6 (Widgets + Multimedia). The audio runs on its own real-time thread.

## Practice modes

| Mode | What it does |
|---|---|
| **Fixed chord** | One chord that never changes. Pick the root and quality. |
| **Cycled chord** | One chord quality whose root moves by an interval (4ths, 5ths, half steps, … or random) every N bars. |
| **Fixed progression** | A progression looping in one key: ii–V–I, minor ii–V–i, blues, rhythm changes, Coltrane changes and more, or type your own. |
| **Cycled progression** | The same, but the key moves by your chosen interval after each pass. |
| **Random chords** | Random roots, with chord qualities picked from the ones you allow. |
| **Dealer's choice** | Picks a mode, progression, key, meter (5/8, 7/8, 11/8, 5/4 …), grouping and tempo for you, plus a constraint card. Can re-deal automatically every N minutes. |

Custom progressions use chord symbols: `Dm7 G7 | Cmaj7 | % |` (`|` separates bars, chords in a bar share it,
`%` repeats a bar). Common spellings work: `C-7`, `F#ø`, `B♭maj7`, `G7alt`, `Ebmaj7/G` …

## Extras

- **Quick-start presets:** one click to set up, e.g. "Beginner: slow ii–V–I", "Jazz blues in F", "Odd-meter workout (7/8)", "Tempo builder" or "Internal time (gap trainer)".
- **Built-in help:** a help screen (F1 or the Help button, shown on first launch), plus plain-English tooltips on every control.
- **Tap tempo** (button or T), and volume sliders that show their level.
- **Live display:** big current chord, the next three chords, a beat indicator grouped for odd meters, and the bar count.
- **Chord tones and scales:** chord tones with correct spelling and degree labels, suggested scales, plus the whole progression in Roman numerals with the current chord highlighted.
- **Target notes:** for each chord you get a note to land on as the chord changes, usually a 3rd or 7th.
- **Constraint cards:** improv challenges such as "three notes only", "start phrases on beat 2" or "enclosures".
- **Transposing instruments:** chords can be shown for B♭, E♭ and F instruments. Audio stays at concert pitch.
- **Time:** any meter with x/2, x/4, x/8 or x/16, custom accent groupings (`2+2+3`), swing, and a 0–4 bar count-in.
- **Backing:** comping styles (sustained, quarters, Charleston, random) and bass lines (root, root and 5th, walking with chromatic approach notes).
- **Tempo ramp:** raises the tempo by X BPM every N bars, up to a maximum you set.
- **Gap trainer:** plays N bars, then goes silent for M bars. Keep playing through the gap and check you come back in on time.
- **Session timer:** stops after N minutes.
- All settings are saved between runs.

### Keyboard shortcuts

| Key | Action |
|---|---|
| Space | Play / stop |
| D | Deal (switches to Dealer's choice) |
| C | New constraint card |
| T | Tap tempo |
| F1 | Help |
| + / − | Tempo ±2 |

Harmony changes take effect at the next chord. Tempo and mix changes take effect immediately. A meter change waits for the next chord, so bars stay intact.

## Build

Requires Qt ≥ 6.5 (Core, Gui, Widgets, Multimedia, and Test if you build the tests), CMake ≥ 3.21 and a C++17 compiler.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/improv-toolkit
```

Arch/Manjaro: `pacman -S qt6-base qt6-multimedia cmake ninja`.
Debian/Ubuntu: `apt install qt6-base-dev qt6-multimedia-dev cmake ninja-build`.

### Tests

```sh
ctest --test-dir build --output-on-failure
```

- `test_core`: chord parsing and spelling, progression parsing, generators and dealer.
- `test_synth`: renders audio headless and checks beat and chord timing, odd meters, the gap and tempo trainers, and meter changes, then runs every mode and style combination looking for clipping or NaNs.
- `test_ui`: drives the real window offscreen through every mode. Set `IMPROV_SCREENSHOT_DIR` to save screenshots.

## Layout

```
src/theory.*         notes, chord qualities, scales, chord-symbol parser, spelling
src/progressions.*   progression templates + custom progression parser
src/generator.*      chord stream for each mode, meter groupings, dealer's choice
src/synth.*          real-time sequencer + FM electric piano / bass / click synth (QIODevice)
src/audioengine.*    audio thread, QAudioSink, latency-compensated UI events
src/beatwidget.*     beat indicator
src/mainwindow.*     UI
```
