#pragma once

// Melodies (lead lines) for song files: a "melody:" line under the chords, one bar between each "|".
// See songs/README.md for the notation. Notes are stored relative to the song's key, so the melody
// moves with the chords into any key and is spelled for the player's instrument.

#include <QString>
#include <QVector>

namespace melody {

struct Note {
    double start = 0;    // quarter notes from the start of the bar
    double length = 1;   // quarter notes (dots and triplets included)
    int value = 4;       // written value: 1 whole, 2 half, 4 quarter, 8 eighth, 16 sixteenth
    int dots = 0;
    bool triplet = false; // any tuplet (see `tuplet`)
    int tuplet = 0;       // notes in the group: 3 (triplet), 5, 6 or 7 in the time of 2 or 4; 0 = none
    bool rest = false;
    bool tie = false;    // tied into the next note
    int semis = 0;       // semitones above the song's tonic in octave 4 (middle C's octave)
    int steps = 0;       // letter names above the tonic's letter (spelling), likewise
};

using Bar = QVector<Note>;

// Parses one "melody:" line into bars. `keyRoot` is the song's tonic pitch class and `keyLetter` its
// letter (0 = C … 6 = B); each bar must add up to `barQuarters`. Returns an error message, or empty.
QString parse(const QString& text, int keyRoot, int keyLetter, double barQuarters, QVector<Bar>& out);

// A note as it sounds: tied notes joined, times in quarter notes from the start of the tune.
struct Sounding {
    double start = 0;
    double length = 1;
    int semis = 0; // above the song's tonic in octave 4
};
QVector<Sounding> sounding(const QVector<Bar>& bars, double barQuarters);

// How far to move the melody to play it in `key` (a pitch class), from a song in `songKey`: the
// smallest move, up to a tritone up or a 4th down.
int shiftTo(int songKey, int key);

// A melody note spelled in a key: `tonicName` is the new tonic as written ("E♭"), and `shift` the move in
// semitones from the song's key (from shiftTo, plus any instrument transposition).
struct Spelled {
    QString name; // "F♯"
    int midi = 60;
};
Spelled spell(const Note& note, int songKey, int songKeyLetter, const QString& tonicName, int shift);

} // namespace melody
