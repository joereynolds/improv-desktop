#pragma once

#include <QString>
#include <QVector>

#include "theory.h"

struct ProgressionStep {
    int offset = 0;     // semitones above the key (or absolute pitch class for custom progressions)
    int quality = 0;    // index into theory::qualities()
    double bars = 1.0;  // length in bars; fractions split a bar (rounded to whole beats)
    QString section;    // non-empty on the first chord of a form section ("A", "B" …)
};

struct ProgressionTemplate {
    QString name;
    QString romans;
    QVector<ProgressionStep> steps;
};

const QVector<ProgressionTemplate>& progressionTemplates();

struct ParseResult {
    QVector<ProgressionStep> steps; // absolute roots (key of C = no transposition)
    QString error;                  // empty on success
};

// Custom progression text. "|" separates bars and chords in a bar split it evenly:
//   "Dm7 G7 | Cmaj7 | % |"   -> Dm7 & G7 half a bar each, Cmaj7 for two bars ("%" repeats the last bar)
// Without any "|", every chord gets one bar: "Dm7 G7 Cmaj7 Cmaj7".
ParseResult parseProgression(const QString& text);

// Roman numeral for a chord relative to the key, e.g. (2, m7) -> "ii7", (7, 7) -> "V7", (11, m7b5) -> "viiø7".
QString romanNumeral(int offset, int quality);

// A note from a guide-tone line: the 3rd or 7th (or 4th for sus chords) of a chord.
struct GuideTone {
    int midi = -1;
    int intervalIndex = -1; // index into the chord quality's intervals/degreeLabels
};

// The guide tone of `chord` closest to `reference`, kept in a comfortable middle register.
GuideTone nearestGuideTone(const theory::Chord& chord, int reference);

// A smooth guide-tone line through a sequence of chords, starting near `startMidi`.
QVector<GuideTone> guideToneLine(const QVector<theory::Chord>& chords, int startMidi = 64);

// Chords of a progression in a key.
QVector<theory::Chord> progressionChords(const QVector<ProgressionStep>& steps, int keyRoot);
