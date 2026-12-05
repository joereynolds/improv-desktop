# Songs

Each file here is one tune: its chord changes and a few details. They're built into the app and show up
under **Songs** in the lead sheet's tune picker. You can play any song in any key.

Corrections and new songs are welcome. Fix a chord, add a file, open a pull request. These are
chord changes only: no melodies or lyrics.

## Format

```
title: Autumn Leaves
composer: Joseph Kosma
key: G
tempo: 132
feel: Swing

A: Am7 | D7 | Gmaj7 | Cmaj7 | F#m7b5 | B7b9 | Em6 | % |
A: Am7 | D7 | Gmaj7 | Cmaj7 | F#m7b5 | B7b9 | Em6 | % |
B: F#m7b5 | B7b9 | Em6 | % | Am7 | D7 | Gmaj7 | Cmaj7 |
C: F#m7b5 | B7b9 | Em7 Eb7 | Dm7 Db7 | Cmaj7 | F#m7b5 B7b9 | Em6 | % |
```

**Details** go at the top, one per line. Only `key` matters much; the rest are optional.

| Line | Meaning |
|---|---|
| `title:` | The name shown in the app. Defaults to the file name. |
| `composer:` | Who wrote it. |
| `key:` | The home key, e.g. `Bb`, `Gm`, `F# minor`. Chords are stored relative to it, so the app can move the song to any key. Defaults to the first chord. |
| `tempo:` | A starting tempo in BPM. |
| `time:` | The meter, e.g. `3/4` or `5/4`. Defaults to `4/4`. |
| `grouping:` | How the beats are felt in odd meters, e.g. `3+2`. |
| `feel:` | `Swing`, `Ballad`, `Bossa`, `Funk`, `Straight 8s` or `Waltz`. |

**Chords** follow, one bar between each `|`:

- Two or more chords in a bar share it evenly: `Dm7 G7 |` is two beats each in 4/4.
- `%` repeats the previous bar.
- Start a line with `A:`, `B:`, `Bridge:` and so on to mark a section. The label shows on the chart.
- Lines can hold any number of bars. A line that doesn't end with `|` is closed for you.
- Lines starting with `#` are comments. (`#` elsewhere means sharp, as in `F#m7`.)
- Spellings: `Cmaj7`, `CΔ`, `Cm7`, `C-7`, `C7`, `Cm7b5`, `Cø`, `Cdim7`, `C°7`, `C6`, `Cm6`,
  `CmMaj7`, `C7alt`, `C7b9`, `C7#11`, `C7sus4`, `Cmaj7#11`, `C9`, `Cm9`, `Cmaj9`, `C`, `Cm`, `C+`.
  Flats and sharps can be `b`/`#` or `♭`/`♯`. Slash bass notes (`Ebmaj7/G`) are accepted but not played.

## Your own songs

Put `.txt` files in your own songs folder, too. The tune picker's **Open my songs folder…** link opens it.
A file there with the same name as one here replaces the built-in version. Restart the app (or use
**Reload songs**) after editing.

If a file can't be read, it's left out of the menu, and **Reload songs** shows what's wrong with it.
`test_core` fails for any broken file in this folder, so mistakes are caught before they ship.
