#pragma once

#include <QString>
#include <QVector>

#include "theory.h"

struct ProgressionStep {
    int offset = 0;     // semitones above the key (or absolute pitch class for custom progressions)
    int quality = 0;    // index into theory::qualities()
    double bars = 1.0;  // length in bars; fractions split a bar (rounded to whole beats)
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
