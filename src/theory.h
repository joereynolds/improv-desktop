#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace theory {

// Pitch class name, 0 = C. Flats by default (jazz convention), sharps on request.
QString noteName(int pitchClass, bool preferSharps = false);

struct ScaleInfo {
    QString name;
    QVector<int> intervals; // semitones from root, within one octave
};

struct QualityInfo {
    QString id;                 // stable key used in settings and progression tables
    QString symbol;             // suffix after the root, e.g. "m7"
    QString displayName;        // e.g. "Minor 7"
    QVector<int> intervals;     // voicing intervals from the root (may exceed 12)
    QStringList degreeLabels;   // one label per interval, e.g. "♭3"
    QVector<ScaleInfo> scales;  // suggested scales, best first
};

const QVector<QualityInfo>& qualities();
int qualityIndex(const QString& id); // -1 if unknown

struct Chord {
    int root = 0;    // pitch class
    int quality = 0; // index into qualities()
    bool operator==(const Chord& o) const { return root == o.root && quality == o.quality; }
    bool operator!=(const Chord& o) const { return !(*this == o); }
};

// transpose shifts the displayed root only (for B♭/E♭/F instruments).
QString chordName(const Chord& chord, int transpose = 0, bool preferSharps = false);

// Accepts things like "Dm7", "G7alt", "B♭maj7", "F#ø", "C-7", "Ebmaj7/G" (slash bass ignored).
std::optional<Chord> parseChord(const QString& text);

// Pitch classes of the chord tones, in voicing order.
QVector<int> chordPitchClasses(const Chord& chord);

inline int mod12(int v) { return ((v % 12) + 12) % 12; }

} // namespace theory

namespace theory {
// Spells a chord tone from the root's letter name, e.g. root E + "3" -> "G♯", root D♭ + "♭7" -> "C♭".
// degreeLabel is one of QualityInfo::degreeLabels; falls back to noteName() if it can't be parsed.
QString spellChordTone(int rootPc, int interval, const QString& degreeLabel, bool preferSharps = false);
} // namespace theory

namespace theory {
// The 3rd and 7th define a chord's sound ("guide tones"); the 4th stands in for the 3rd on sus chords.
bool isGuideToneLabel(const QString& degreeLabel);
} // namespace theory
