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

Song forms are included too: 32-bar AABA rhythm changes, a 32-bar AABA standard and a 16-bar minor AB form. Sections are labelled and a chorus counter shows where you are.

Custom progressions use chord symbols: `Dm7 G7 | Cmaj7 | % |` (`|` separates bars, chords in a bar share it,
`%` repeats a bar). Common spellings work: `C-7`, `F#ø`, `B♭maj7`, `G7alt`, `Ebmaj7/G` …
Mark sections with `A:` or `B:` (e.g. `A: Dm7 G7 | Cmaj7 |`), and **save** your progressions by name so they appear in the list.

## Extras

- **Quick-start presets:** one click to set up, e.g. "Beginner: slow ii–V–I", "Jazz blues in F", "Odd-meter workout (7/8)", "Tempo builder" or "Internal time (gap trainer)".
- **Built-in help:** a help screen (F1 or the Help button, shown on first launch), plus plain-English tooltips on every control.
- **Tap tempo** (button or T), and volume sliders that show their level.
- **Call and response:** the app plays a short melodic phrase (1–4 bars), then leaves the same space for your answer, with a "Listen… / Your turn!" banner.
- **Guide-tone lines:** a smooth line through the 3rds and 7ths, shown under the progression. It can also be played as long notes.
- **Rhythm prompts:** a one-bar rhythm on an eighth-note grid to improvise with, changing every N bars or when you press R.
- **Drums and more feels:** swing ride, straight 8ths, bossa nova and funk grooves, which follow the beat grouping in odd meters. Bossa, funk and waltz comping too.
- **Practice log:** sessions over 30 s are logged automatically, with weekly time, a streak, and a 12-key map showing what you practised and avoided (press L). Sessions are grouped by day with the day's total; click a day to see its sessions.
- **Key coverage:** in cycled modes, keys turn green as you complete them.
- **Full screen (F11):** just the progression, chord and beat, big enough to read across the room.
- **Live display:** big current chord, the next three chords, a beat indicator grouped for odd meters, and the bar count.
- **Chord tones and scales:** chord tones with correct spelling and degree labels, suggested scales, plus the whole progression in Roman numerals with the current chord highlighted.
- **Target notes:** for each chord you get a note to land on as the chord changes, usually a 3rd or 7th.
- **Constraint cards:** improv challenges such as "three notes only", "start phrases on beat 2" or "enclosures".
- **Transposing instruments:** chords can be shown for B♭, E♭ and F instruments. Audio stays at concert pitch.
- **Time:** any meter with x/2, x/4, x/8 or x/16, custom accent groupings (`2+2+3`), swing, and a 0–4 bar count-in.
- **Backing:** comping styles (sustained, quarters, Charleston, random) and bass lines (root, root and 5th (the default), walking with chromatic approach notes).
- **Tempo ramp:** raises the tempo by X BPM every N bars, up to a maximum you set. On the lead sheet it's a "tempo ramp" box on the toolbar; the amounts are in Settings → Trainers.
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
| R | New rhythm prompt |
| L | Practice log |
| F11 / Esc | Full screen on / off |
| F1 | Help |
| + / − | Tempo ±2 |

Harmony changes take effect at the next chord. Tempo and mix changes take effect immediately. A meter change waits for the next chord, so bars stay intact.

## The lead sheet (default window)

`make` opens the lead sheet, a fake-book page you practise from. The bar you’re in is highlighted, guide tones are pencilled under the chords, Roman numerals can be pencilled above them (the "numerals" box; off by default, so you work them out yourself), and you click any bar to rewrite it. Exercise modes write the chart as they go. In the exercise modes, the next chords are pencilled in ahead with their guide tones (Settings → Harmony → "Show what's coming": 1–4 chords, or only in the last bar for sight-reading). The page scrolls to follow the current bar.

- **Tune picker:** the Tune button (or `/`, Ctrl+K) opens a searchable list with tabs for Songs, Setlist, Progressions, Scales and Exercises. Type to search titles, composers and changes; arrows and Enter pick; Tab switches tabs.
- **Songs:** standards such as Autumn Leaves, Giant Steps, All the Things You Are and Take Five. Each song is a text file in `songs/` (format in `songs/README.md`), built into the app, and plays in any key. Your own song files go in the folder opened by **Open my songs folder…**.
- **Melody:** a song file can carry its tune as `melody:` lines (notation in `songs/README.md`). The "melody" box on the toolbar (shown only for songs that have one, on by default, remembered) writes it on a staff under each bar of chords, with the current note in red, and plays it on the lead voice. It moves to any key and is spelled for your instrument. Only public-domain tunes (published in 1930 or earlier) ship with a melody: The Birth of the Blues, Careless Love and Confessin'. Add melodies to other songs in your own songs folder, which isn't shipped.
- **Scales:** the Scales tab in the tune picker has 20 scales: the modes, melodic and harmonic minor, altered, Lydian dominant, both diminished scales, whole tone, pentatonics, blues and bebop dominant. The page shows the scale written out with its degrees, then a pattern on a staff (treble or bass clef, Settings → Display): up and down, in 3rds, groups of 4, 1‑2‑3‑5 cells, triads or 7th arpeggios, in quarters, eighths, triplets or sixteenths, beamed by the beat, with the degrees underneath. The notes of the beat you're on turn red. After each pass come bars of free improvising with the same scale ("then improvise 2/4/8 bars", or pattern only), shown as slashes. The backing is the scale's chord held as a steady drone (m6 for Dorian, m7♭9 for Phrygian, m7♭5 for Locrian, 7alt for Altered …, root low and the rest of the chord above; the Chords volume sets its level), with the click for time. Tick "round the keys" to move key after each pass, with the next key shown. Notes are spelled for your instrument, and the root is spelled sharp or flat, whichever reads more easily (F♯ Locrian, not G♭). Scale sessions are logged by scale, and from 15 minutes Today's routine includes the scale you've practised least this week.
- **Setlist:** the songs you're working on. Click ＋ next to a song in the tune picker (or press Ctrl+Enter) to add it; ✓ marks songs already in. The **Setlist** tab lists them in order: drag or Ctrl+↑/↓ to reorder, × or Delete to remove. **▶ Practise setlist** plays each song in its own key and tempo for the number of choruses you choose, then moves to the next, with a banner showing the song, the chorus and what's next (Skip and End work like the routine). Saved as `setlist.json` in the app data folder.
- **Today’s routine** builds a plan from your practice log, starting with your least-practised key. Choose its length, from 5 minutes to 2 hours (remembered between launches). Longer routines get more exercises: about one per 6 minutes, up to 12. Each exercise has − / + buttons that step its length to the next multiple of 5 minutes (never below 5), ✎ swaps it for a different exercise (keeping its time), and × removes it (at least one stays). **＋ Add exercise…** adds one to the end, 5 minutes to start with. Both open the exercise picker, which lists every exercise: the fixed ones, round the keys with every progression and form, and every scale (with a Pattern box for the selected scale). Each card shows its focus (Harmony, Keys, Time, Ears, Tunes, Scales, Reading), its goal and what you'll hear (key, meter, tempo, feel, trainers), with focus filters and search. The total follows. It runs on the page with a countdown card; when an exercise's time is up it plays on to the end of the form (or the current chord, without a progression), stops there and moves on after a short pause, and your own settings come back when it ends.
- **⚙ Settings** has every option: mix, piano, bass and drum styles, swing, meter and grouping, count-in, trainers, random-chord qualities, writing a tune, and instrument transposition. Changes apply live and are saved between launches.
- **Dark theme:** the ☾ / ☀ button at the right of the top toolbar switches the whole app instantly. **Settings → Display** also offers "Match system", which follows your desktop. Your choice is remembered.
- **Practice log** shows your history and key coverage.

The original window with the settings sidebar is still there: `make classic` (or `improv-toolkit --classic`). It also has presets, tap tempo, rhythm prompts and constraint cards.

## Build

Requires Qt ≥ 6.5 (Core, Gui, Widgets, Multimedia, and Test if you build the tests), CMake ≥ 3.21 and a C++17 compiler.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/improv-toolkit
```

Arch/Manjaro: `pacman -S qt6-base qt6-multimedia cmake ninja`.
Debian/Ubuntu: `apt install qt6-base-dev qt6-multimedia-dev cmake ninja-build`.

### Releases

Run `make release`. It shows what changed since the last release and asks for the next version (patch, minor, major or your own). Then it bumps `CMakeLists.txt`, commits, tags and pushes. The pushed tag runs `.github/workflows/release.yml`. It builds a Linux AppImage and a Windows `.zip`, then publishes them as a GitHub release. Running the workflow by hand builds the files without releasing them. `packaging/` holds the Linux desktop entry and icon.

### Tests

```sh
ctest --test-dir build --output-on-failure
```

- `test_core`: chord parsing and spelling, progression parsing, melody lines (parsing, errors, spelling in any key, notes under each chord), generators and dealer, scale spelling and patterns, and that every file in `songs/` loads.
- `test_synth`: renders audio headless and checks beat and chord timing, a song's melody, odd meters, the gap and tempo trainers, and meter changes, then runs every mode and style combination looking for clipping or NaNs.
- `test_ui`: drives the real window offscreen through every mode. Set `IMPROV_SCREENSHOT_DIR` to save screenshots.
- `test_leadsheet`: plays the lead sheet, picks tunes through the tune picker, shows, plays, transposes and hides a song's melody, practises a scale round the keys, builds and reorders a setlist and plays through it, loads songs, writes a chart from random chords, runs and skips through a routine, switches to the dark theme and screenshots every screen, opens Settings, and checks settings persist.

## Layout

```
src/theory.*         notes, chord qualities, scales, chord-symbol parser, spelling
src/progressions.*   progression templates + custom progression parser
src/generator.*      chord stream for each mode, meter groupings, dealer's choice
src/rhythm.*         rhythm prompt generator
src/practicelog.*    practice history (JSON in the app data folder) and weekly summary
src/songs.*          song files: parser and library (built-in songs/ + the user's folder)
src/melody.*         melody lines in song files: parsing, tied notes, moving and spelling in any key
src/setlist.*      the setlist: songs in order and choruses per song (JSON in the app data folder)
src/scales.*       scales, patterns and spelling for scale practice
src/synth.*          real-time sequencer + FM electric piano / bass / click synth (QIODevice)
src/audioengine.*    audio thread, QAudioSink, latency-compensated UI events
src/beatwidget.*, rhythmwidget.*, keycoveragewidget.*   display widgets
src/historydialog.*  practice log window
src/mainwindow.*     UI
src/designs/session.*  UI-agnostic session: engine, live state, logging, saved settings
src/designs/routine.*  daily routine builder (5 min – 2 h)
src/designs/leadsheet.cpp  the lead-sheet window (default)
songs/               one text file per song (built into the app)
resources/fonts/      Noto Music (SIL OFL 1.1, licence alongside): clefs, rests and accidentals for the staff
```
