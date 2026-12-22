#pragma once

// Songs: jazz standards and other tunes, one plain-text file each (see songs/README.md for the format).
// The files in the repo's songs/ folder are built into the app; files in the user's songs folder are
// added on top (a file with the same name replaces the built-in one).

#include <QString>
#include <QStringList>
#include <QVector>

#include "melody.h"
#include "progressions.h"

struct Song {
    QString id;        // file name without .txt, e.g. "autumn-leaves"
    QString title;
    QString composer;
    int key = 0;       // pitch class of the home key; chords are stored relative to it
    bool minor = false;
    int bpm = 0;       // 0 = not given
    int beatsPerBar = 4, beatUnit = 4;
    QVector<int> grouping; // e.g. 3+2 for Take Five; empty = default
    QString feel;          // e.g. "Swing", "Bossa", "Ballad"; empty = not given
    int keyLetter = 0;     // the key's letter as written (0 = C … 6 = B), for spelling the melody
    QVector<ProgressionStep> steps; // offsets are semitones above `key`
    QVector<melody::Bar> melody;    // the lead line, one entry per bar; empty = no melody
    double barQuarters() const { return beatsPerBar * 4.0 / beatUnit; }
    QString source;        // where it was loaded from (resource path or file)
    QString error;         // non-empty if the file couldn't be read
};

// Reads one song file. `id` is used when the file has no title.
Song parseSong(const QString& text, const QString& id);

// All readable songs, sorted by title. Loaded once; call reloadSongs() after the files change.
const QVector<Song>& songLibrary();
void reloadSongs();
// Files that failed to load, as "file: error" lines.
QStringList songErrors();

// Index into songLibrary(), or -1.
int songIndex(const QString& id);
const Song* findSong(const QString& id);

// The user's own songs folder (created on demand).
QString userSongsDir();

// Total length in bars.
double songBars(const Song& song);
