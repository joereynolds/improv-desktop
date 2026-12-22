#pragma once

#include <QRandomGenerator>
#include <QString>
#include <QVector>

#include "progressions.h"
#include "theory.h"

enum class Mode {
    FixedChord = 0,
    CycledChord,
    FixedProgression,
    CycledProgression,
    RandomChord,
    DealersChoice,
};

constexpr int kCustomProgression = -1;
constexpr int kSongProgression = -2; // PracticeSettings::song names a song from songLibrary()
constexpr int kRandomInterval = 0; // cycle interval value meaning "pick a random interval each time"

struct PracticeSettings {
    Mode mode = Mode::FixedProgression;
    int key = 0;              // pitch class
    int quality = 0;          // fixed/cycled chord quality
    int progression = 0;      // index into progressionTemplates(), or kCustomProgression or kSongProgression
    QString song;             // song id (file name) when progression == kSongProgression
    QString customProgression = "Dm7 G7 | Cmaj7 | % |";
    QString customName;       // display name for a saved custom progression
    int cycleInterval = 5;    // semitones (5 = up a 4th = circle of 4ths); kRandomInterval = random
    int barsPerChord = 2;     // fixed/cycled/random chord length
    QVector<int> randomQualities; // allowed qualities for random chords; empty = all
    // Scale practice (fixed/cycled chord modes): index into scales::all(), or -1 for none.
    int scale = -1;
    int scalePattern = 0;      // index into scales::patterns()
    int scaleNotesPerBeat = 2; // 1 quarters, 2 eighths, 3 triplets, 4 sixteenths
    int scaleApplyBars = 4;    // "apply it": bars of free improvising after each pass of the pattern (0 = none)
    bool drone = false;        // backing is a drone on the chord root instead of piano, bass and drums
};

// A melody note under a chord: beats from the chord's start, as it sounds (MIDI, concert pitch).
struct LeadNote {
    double start = 0;
    double length = 1;
    int midi = 60;
};

struct ChordEvent {
    theory::Chord chord;
    int beats = 4;
    int keyRoot = 0;      // key centre at the time (for display)
    bool hasKey = false;  // whether keyRoot is meaningful
    QString context;      // short description without note names, e.g. "pass 2"
    // Progression modes only: the whole progression (offsets relative to keyRoot) and where we are in it.
    QString progressionName;
    QVector<ProgressionStep> progression;
    int step = -1;
    QVector<LeadNote> melody; // songs with a melody: the notes that start under this chord
};

class Generator {
public:
    Generator(const PracticeSettings& settings, int beatsPerBar, quint32 seed);

    ChordEvent next();
    QString error() const { return error_; } // non-empty if the custom progression failed to parse

private:
    int nextInterval();
    int beatsFor(double startBar, double bars) const;

    PracticeSettings s_;
    int beatsPerBar_;
    QRandomGenerator rng_;
    QVector<ProgressionStep> steps_;
    QVector<LeadNote> melodyBetween(double fromBar, double bars, int key) const;
    int songKey_ = 0;
    double beatsPerQuarter_ = 1;
    double barQuarters_ = 4;
    QVector<QPair<double, QPair<double, int>>> melody_; // (start, (length, semis)) in quarters, from the song
    QString progressionName_;
    int baseKey_ = 0;
    int transpose_ = 0;
    int stepIndex_ = 0;
    int pass_ = 1;
    double barPos_ = 0.0;
    theory::Chord lastRandom_{-1, -1};
    QString error_;
};

// Default accent grouping for a meter: x/8 meters group in 2s and 3s, x/4 meters accent the downbeat only.
QVector<int> defaultGrouping(int beatsPerBar, int beatUnit);
// "3+2+2" -> {3,2,2}; returns empty if invalid or it doesn't sum to beatsPerBar.
QVector<int> parseGrouping(const QString& text, int beatsPerBar);

struct DealtSession {
    PracticeSettings practice;
    int bpm = 120;
    int beatsPerBar = 4;
    int beatUnit = 4;
    QVector<int> grouping;
    QString description; // pass a transposition/spelling via describe()
};

QString modeName(Mode m);
QString intervalName(int semitones);

// Picks a random mode/progression/key/meter/tempo. bpm range is in quarter notes; x/8 meters count eighths.
DealtSession dealSession(QRandomGenerator& rng, int minBpm, int maxBpm);
QString describeDeal(const DealtSession& d, int transpose, bool sharps);
