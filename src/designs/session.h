#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QRandomGenerator>
#include <QStringList>

#include <array>

#include "generator.h"
#include "practicelog.h"
#include "synth.h"

class AudioEngine;
class QSettings;

// UI-agnostic practice session shared by the alternative designs: owns the audio engine, tracks
// what's playing, logs sessions, and turns engine events into display-ready facts.
class Session : public QObject {
    Q_OBJECT
public:
    explicit Session(QObject* parent = nullptr);
    ~Session() override;

    // Editable settings. Call apply() after changing them (live while playing).
    PracticeSettings practice;
    TimingSettings timing;
    MixSettings mix;
    TrainerSettings trainer;
    int transpose = 0; // written = concert + transpose
    bool sharps = false;
    bool bassClef = false; // scale practice: write the staff in bass clef
    int lookAhead = 3; // chords pencilled in ahead in the exercise modes (0 = only in the last bar)

    void apply();
    void start();
    void stop();
    void toggle() { playing_ ? stop() : start(); }
    // Play on to the end of the form (or the current chord), then stop and emit finished().
    void finishAtEnd();
    bool isPlaying() const { return playing_; }

    // Dealer's choice: randomise mode/progression/key/meter/tempo. Restarts if playing.
    void deal(int minBpm = 80, int maxBpm = 220);
    QString dealDescription() const;

    // Live state
    bool hasChord() const { return hasChord_; }
    bool isCountIn() const { return countIn_; }
    const ChordEvent& current() const { return current_; }
    const QVector<ChordEvent>& upcoming() const { return upcoming_; }
    const GuideTone& guideTone() const { return guide_; }
    int beatInBar() const { return beat_; }
    int bar() const { return bar_; }
    int beatsPerBar() const { return beatsPerBar_; }
    QVector<int> grouping() const { return grouping_; }
    int beatsIntoChord() const { return beatsIntoChord_; }
    int callPhase() const { return callPhase_; }
    bool muted() const { return muted_; }
    double bpm() const { return liveBpm_; }
    int elapsedSeconds() const { return playing_ ? int(clock_.elapsed() / 1000) : 0; }
    qint64 msSinceBeat() const { return beatClock_.isValid() ? beatClock_.elapsed() : 0; }
    std::array<bool, 12> keysDone() const { return keysDone_; }
    int currentKey() const { return currentKey_; }
    int chordSerial() const { return chordSerial_; } // increments on every real chord change

    // How many upcoming chords to show in the exercise modes (random changes, one chord, …).
    int visibleUpcoming() const;

    // The next chord, but only once it should be revealed: always in progressions, otherwise during
    // the final bar of the current chord (or the count-in).
    bool nextRevealed() const;

    // Display helpers (written pitch).
    QString name(const theory::Chord& c) const { return theory::chordName(c, transpose, sharps); }
    QString note(int pc) const { return theory::noteName(pc + transpose, sharps); }
    struct Tone {
        QString name, degree;
        bool guide = false;
    };
    QVector<Tone> tones(const theory::Chord& c) const;
    QStringList scales(const theory::Chord& c) const;
    QString guideToneText() const; // e.g. "B (3)"
    QString roman(const ChordEvent& e) const;
    QString materialName() const;   // "Major ii–V–I", "Dm7", "Random chords" …

    PracticeLog& log() { return log_; }

    // Persist the editable settings (not live state).
    void save(QSettings& st) const;
    void load(QSettings& st);

    static QStringList modeNames();

signals:
    void chordChanged();
    void beat();
    void tempoChanged(double bpm);
    void started();
    void stopped(const QString& message); // message: e.g. "Logged 12m of practice"
    void finished();                      // after finishAtEnd(), once playback has stopped
    void error(const QString& message);

private:
    void onBeat(const EngineEvent& ev);
    void onChord(const EngineEvent& ev);
    void logSession();

    AudioEngine* engine_;
    PracticeLog log_;
    QRandomGenerator rng_;
    DealtSession dealt_;
    bool hasDeal_ = false;

    bool playing_ = false;
    bool hasChord_ = false;
    bool countIn_ = false;
    ChordEvent current_;
    QVector<ChordEvent> upcoming_;
    GuideTone guide_;
    int beat_ = -1, bar_ = 0, beatsPerBar_ = 4, beatsIntoChord_ = 0, callPhase_ = 0;
    QVector<int> grouping_;
    bool muted_ = false;
    double liveBpm_ = 120;
    int startBpm_ = 120;
    QElapsedTimer clock_, beatClock_;
    std::array<bool, 12> keysDone_{}, keysTouched_{};
    int currentKey_ = -1;
    int chordSerial_ = 0;
};
