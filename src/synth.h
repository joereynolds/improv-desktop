#pragma once

#include <QAudioFormat>
#include <QIODevice>
#include <QMutex>
#include <QVector>

#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

#include "generator.h"

struct TimingSettings {
    double bpm = 120.0;
    int beatsPerBar = 4;
    int beatUnit = 4;
    QVector<int> grouping;  // empty = default for meter
    double swing = 0.5;     // fraction of the beat taken by the first eighth (0.5 straight .. 0.75 hard swing)
    int countInBars = 1;
};

enum class CompStyle { Sustain = 0, Quarters, Charleston, Random, Off, Bossa, Funk, Waltz };
enum class BassStyle { Root = 0, RootFifth, Walking, Off };
enum class DrumStyle { Off = 0, Swing, Straight, Bossa, Funk };

struct MixSettings {
    float master = 0.8f;
    float chords = 0.7f;
    float bass = 0.7f;
    float click = 0.6f;
    float drums = 0.6f;
    float melody = 0.6f;   // call-and-response phrases, guide tones and songs' melodies
    bool playMelody = false; // play songs' melodies (lead lines), where a song has one
    DrumStyle drumStyle = DrumStyle::Off;
    CompStyle comp = CompStyle::Sustain;
    BassStyle bassStyle = BassStyle::RootFifth;
    bool gapEnabled = false; // gap trainer: play N bars, then silence M bars
    int gapPlayBars = 3;
    int gapMuteBars = 1;
};

struct TrainerSettings {
    bool enabled = false;
    int everyBars = 8;
    int step = 4;
    int maxBpm = 240;
    bool callResponse = false; // the app plays a phrase for callBars, then you answer for callBars
    int callBars = 2;
    bool playGuideTones = false;
};

enum class EngineEventType { Beat, ChordChange, Tempo, Stopped };

struct EngineEvent {
    EngineEventType type = EngineEventType::Beat;
    std::chrono::steady_clock::time_point due;
    // Beat
    int bar = 0;          // 0-based bar since the first chord (negative during count-in)
    int beat = 0;         // beat within bar
    int beatsPerBar = 4;
    QVector<int> grouping;
    bool countIn = false;
    bool muted = false;   // gap trainer silence
    int callPhase = 0;    // call-and-response: 0 off, 1 the app is playing (listen), 2 your turn
    // ChordChange
    bool preview = false; // count-in: only "upcoming" is filled
    ChordEvent current;
    QVector<ChordEvent> upcoming;
    QString generatorError;
    GuideTone guideTone;  // guide tone for the current chord
    // Tempo
    double bpm = 0.0;
};

// Real-time synthesiser + sequencer. Pull-mode QIODevice: the audio sink calls readData() for samples.
// All public setters are thread-safe and may be called from the UI thread while audio is running.
class SynthDevice : public QIODevice {
    Q_OBJECT
public:
    explicit SynthDevice(QObject* parent = nullptr);

    void configure(const QAudioFormat& format, int latencyFrames);

    void startPlayback(const PracticeSettings& practice, const TimingSettings& timing, const MixSettings& mix,
                       const TrainerSettings& trainer);
    void stopPlayback();
    // Keep playing to the end of the form (or, without a progression, the end of the current chord on a
    // bar line), then stop and post a Stopped event.
    void finishAtEnd();
    bool isPlaying() const;

    void setTiming(const TimingSettings& timing);     // tempo/swing now, meter at the next chord
    void setMix(const MixSettings& mix);
    void setTrainer(const TrainerSettings& trainer);
    void setPractice(const PracticeSettings& practice); // applied at the next chord change

    // Events whose audio has reached the speakers by `until` (defaults to now).
    std::vector<EngineEvent> takeDueEvents(std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now());

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return std::numeric_limits<qint32>::max(); }

protected:
    qint64 readData(char* data, qint64 maxlen) override;
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    enum class VoiceKind { Piano, Bass, Click, Lead, Guide, Kick, Snare, Hat, Ride, Rim, Drone, Tune };
    struct Voice {
        bool active = false;
        VoiceKind kind = VoiceKind::Piano;
        double freq = 440.0;
        double phase = 0.0;
        double modPhase = 0.0;
        double t = 0.0;            // seconds since note on
        double releaseT = -1.0;    // seconds at which release started, -1 = held
        double holdSeconds = -1.0; // auto-release after this long, -1 = until told
        float velocity = 1.0f;
        double filter = 0.0;       // one-pole filter state for noise-based drums
    };

    void tick(int frameOffset);
    void onBeat(int frameOffset);
    void onOffbeat(int frameOffset);
    void startNextChord(int frameOffset);
    void refillQueue();
    void rebuildGenerator();
    void playClick(int beatInBar, bool countIn);
    void playBass(int frameOffset);
    void playComp(bool onBeatTick);
    void playDrums(bool onBeatTick);
    void playLead(bool onBeatTick);
    void playGuideTone();
    void scheduleMelody(int frameOffset);
    void noteOn(VoiceKind kind, int midi, float velocity, double holdSeconds);
    void releaseKind(VoiceKind kind);
    float renderSample();
    void postEvent(EngineEvent ev, int frameOffset);
    bool isGroupStart(int beatInBar) const;
    double secondsPerBeat() const { return 60.0 / timing_.bpm; }
    double tickLengthSamples(bool offbeat) const;
    int placeNear(int pc, int reference, int lo, int hi) const;

    mutable QMutex mutex_;
    QAudioFormat format_;
    int sampleRate_ = 48000;
    int channels_ = 2;
    int bytesPerSample_ = 4;
    std::atomic<int> latencyFrames_{2048};
    std::chrono::steady_clock::time_point blockStart_;

    // Settings
    PracticeSettings practice_;
    int droneRoot_ = -1; // chord the drone is holding (root * 100 + quality), or -1
    TimingSettings timing_;
    std::optional<TimingSettings> pendingTiming_; // meter changes wait for a chord boundary
    MixSettings mix_;
    TrainerSettings trainer_;
    bool pendingRebuild_ = false;

    // Sequencer state
    bool playing_ = false;
    bool finishing_ = false; // finishAtEnd() was asked for
    double samplesToTick_ = 0.0;
    bool nextTickOffbeat_ = false;
    int countInBeatsLeft_ = 0;
    int countInTotal_ = 0;
    int beatInBar_ = 0;
    int barIndex_ = 0;
    int beatsLeftInChord_ = 0;
    int beatInChord_ = 0;
    bool muted_ = false;
    float gain_ = 1.0f;
    QVector<int> grouping_;
    std::unique_ptr<Generator> generator_;
    std::deque<ChordEvent> queue_;
    ChordEvent current_;
    bool hasCurrent_ = false;
    int lastBassMidi_ = 40;
    int leadMidi_ = 72;
    int leadDirection_ = 1;
    int callPhase_ = 0;
    int lastGuideMidi_ = 64;
    GuideTone currentGuide_;
    float noise();
    quint32 rngState_ = 0x9e3779b9u;
    quint32 nextRandom();
    double random01() { return (nextRandom() >> 8) * (1.0 / 16777216.0); }

    std::array<Voice, 64> voices_;

    // Melody notes waiting to sound later in the current beat.
    struct PendingNote {
        double samplesLeft = 0;
        int midi = 60;
        double holdSeconds = 0.5;
    };
    std::vector<PendingNote> pendingMelody_;

    QMutex eventMutex_;
    std::vector<EngineEvent> events_;
};
