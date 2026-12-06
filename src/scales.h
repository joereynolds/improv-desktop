#pragma once

// Scale practice: the scales, the patterns you play them in, and how a pass lays out in bars.
// It runs on top of the fixed-chord / cycled-chord modes: each "chord" is one pass of the pattern plus
// the bars of free improvising after it, backed by the scale's chord held as a drone. In the cycled mode the key
// moves after each pass.

#include <QString>
#include <QStringList>
#include <QVector>

struct PracticeSettings;

namespace scales {

struct Scale {
    QString id;          // stable, for settings and the log
    QString name;        // "Dorian"
    QVector<int> intervals;
    QStringList degrees; // "1", "2", "♭3" … (spelling follows the degree's letter)
    QString quality;     // chord it's practised over (a theory::qualities() id)
    QString about;       // one line: where you'd use it
};

const QVector<Scale>& all();
int indexOf(const QString& id); // -1 if unknown

struct Pattern {
    QString id;
    QString name;
    QString about;
};

const QVector<Pattern>& patterns();
int patternIndex(const QString& id);

// One pass of a pattern as scale steps: 0 is the root, size() the octave above, and so on.
QVector<int> patternSteps(int pattern, int scaleSize);

// Notes per beat: 1 quarters, 2 eighths, 3 triplets, 4 sixteenths.
QString rhythmName(int notesPerBeat);

struct Note {
    QString name;   // spelled, e.g. "F♯"; empty = rest
    QString degree; // "♭3"
    int midi = -1;  // around middle C, for playing or drawing; -1 = rest
};

// The scale on `root` (concert pitch class), spelled for display: `transpose` moves the written
// pitch, and the root is spelled as sharp or flat, whichever needs fewer accidentals in the scale.
QVector<Note> spell(const Scale& scale, int root, int transpose = 0, bool preferSharps = false);
QString rootName(const Scale& scale, int root, int transpose = 0, bool preferSharps = false);

// A whole pass, padded with rests to fill complete bars.
QVector<Note> pass(const Scale& scale, int pattern, int root, int notesPerBar, int transpose = 0, bool preferSharps = false);
int passBars(int noteCount, int notesPerBar);

// Practising a scale: true when PracticeSettings::scale is set and the mode is a chord mode.
bool active(const PracticeSettings& p);
// Points the backing at the scale: its chord held as a drone, for one pass of the pattern plus the bars
// of free improvising after it. (Sets the chord quality to the scale's chord.)
void sync(PracticeSettings& p, int beatsPerBar);

} // namespace scales
