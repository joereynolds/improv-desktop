#include <QtTest>

#include <cmath>

#include "synth.h"
#include "theory.h"

namespace {

constexpr int kRate = 48000;

struct Render {
    std::vector<float> mono; // left channel
    std::vector<EngineEvent> events;
};

QAudioFormat floatStereo()
{
    QAudioFormat f;
    f.setSampleRate(kRate);
    f.setChannelCount(2);
    f.setSampleFormat(QAudioFormat::Float);
    return f;
}

Render render(SynthDevice& synth, double seconds)
{
    Render r;
    const qint64 totalFrames = qint64(seconds * kRate);
    std::vector<float> buf(1024 * 2);
    for (qint64 done = 0; done < totalFrames;) {
        const qint64 frames = std::min<qint64>(1024, totalFrames - done);
        const qint64 got = synth.read(reinterpret_cast<char*>(buf.data()), frames * 2 * sizeof(float));
        Q_ASSERT(got == frames * 2 * qint64(sizeof(float)));
        for (qint64 i = 0; i < frames; ++i)
            r.mono.push_back(buf[size_t(i * 2)]);
        done += frames;
    }
    r.events = synth.takeDueEvents(std::chrono::steady_clock::time_point::max());
    return r;
}

double rms(const std::vector<float>& v, size_t from, size_t to)
{
    double sum = 0;
    for (size_t i = from; i < to; ++i)
        sum += double(v[i]) * v[i];
    return std::sqrt(sum / double(to - from));
}

struct Fixture {
    SynthDevice synth;
    Fixture()
    {
        synth.configure(floatStereo(), 0);
        synth.open(QIODevice::ReadOnly);
    }
};

} // namespace

class TestSynth : public QObject {
    Q_OBJECT
private slots:
    void beatsAndChordsLineUp()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = 0; // Dm7 G7 Cmaj7(2 bars)
        TimingSettings t;
        t.bpm = 120;
        t.countInBars = 1;
        fx.synth.startPlayback(p, t, MixSettings{}, TrainerSettings{});
        Render r = render(fx.synth, 9.75); // beats at 0, 0.5 .. 9.5 s -> 20 beats

        int countIn = 0, beats = 0;
        QStringList chords;
        bool sawPreview = false;
        for (const auto& e : r.events) {
            if (e.type == EngineEventType::Beat)
                (e.countIn ? countIn : beats)++;
            if (e.type == EngineEventType::ChordChange) {
                if (e.preview) {
                    sawPreview = true;
                    QCOMPARE(theory::chordName(e.upcoming.first().chord), QString("Dm7"));
                } else {
                    chords << theory::chordName(e.current.chord);
                }
            }
        }
        QCOMPARE(countIn, 4);
        QCOMPARE(beats, 16);
        QVERIFY(sawPreview);
        QCOMPARE(chords, (QStringList{"Dm7", "G7", "Cmaj7"}));

        float peak = 0;
        for (float s : r.mono) {
            QVERIFY(std::isfinite(s));
            peak = std::max(peak, std::abs(s));
        }
        QVERIFY(peak > 0.05f);
        QVERIFY(peak <= 1.0f);
    }

    // Asked to finish mid-form, the synth plays to the end of the progression, then stops.
    void finishAtEndCompletesTheForm()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = 0; // Dm7 G7 Cmaj7(2 bars): 4 bars a pass
        TimingSettings t;
        t.bpm = 120;
        t.countInBars = 0;
        fx.synth.startPlayback(p, t, MixSettings{}, TrainerSettings{});
        Render first = render(fx.synth, 2.25); // into bar 2 (G7)
        fx.synth.finishAtEnd();
        Render rest = render(fx.synth, 10.0);
        QVERIFY(!fx.synth.isPlaying());

        int beats = 0, stops = 0, lastBar = -1;
        QStringList chords;
        for (const auto* r : {&first, &rest})
            for (const auto& e : r->events) {
                if (e.type == EngineEventType::Beat) {
                    ++beats;
                    lastBar = e.bar;
                    QCOMPARE(stops, 0);
                } else if (e.type == EngineEventType::ChordChange && !e.preview) {
                    chords << theory::chordName(e.current.chord);
                } else if (e.type == EngineEventType::Stopped) {
                    ++stops;
                }
            }
        QCOMPARE(stops, 1);
        QCOMPARE(chords, (QStringList{"Dm7", "G7", "Cmaj7"}));
        QCOMPARE(beats, 16); // every beat of the 4-bar form, nothing of the next pass
        QCOMPARE(lastBar, 3);
        // The release dies away to silence.
        QVERIFY(rms(rest.mono, rest.mono.size() - kRate, rest.mono.size()) < 1e-4);
    }

    void oddMeterGrouping()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedChord;
        TimingSettings t;
        t.bpm = 240;
        t.beatsPerBar = 5;
        t.beatUnit = 8;
        t.countInBars = 0;
        fx.synth.startPlayback(p, t, MixSettings{}, TrainerSettings{});
        Render r = render(fx.synth, 5.0);
        int expected = 0;
        for (const auto& e : r.events) {
            if (e.type != EngineEventType::Beat)
                continue;
            QCOMPARE(e.beat, expected);
            QCOMPARE(e.grouping, (QVector<int>{3, 2}));
            expected = (expected + 1) % 5;
        }
    }

    void gapTrainerSilencesBars()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedChord;
        TimingSettings t;
        t.bpm = 120; // one bar = 2 s = 96000 frames
        t.countInBars = 0;
        MixSettings m;
        m.gapEnabled = true;
        m.gapPlayBars = 1;
        m.gapMuteBars = 1;
        fx.synth.startPlayback(p, t, m, TrainerSettings{});
        Render r = render(fx.synth, 6.0);
        QVector<bool> mutedByBar(3, false);
        for (const auto& e : r.events)
            if (e.type == EngineEventType::Beat && e.bar < 3)
                mutedByBar[e.bar] = e.muted;
        QCOMPARE(mutedByBar, (QVector<bool>{false, true, false}));
        QVERIFY(rms(r.mono, 0, 90000) > 0.01);
        QVERIFY(rms(r.mono, 104000, 190000) < 1e-6); // after the ~10 ms fade
        QVERIFY(rms(r.mono, 192000, 280000) > 0.01);
    }

    void tempoTrainerRampsAndCaps()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedChord;
        TimingSettings t;
        t.bpm = 120;
        t.countInBars = 0;
        TrainerSettings tr;
        tr.enabled = true;
        tr.everyBars = 1;
        tr.step = 10;
        tr.maxBpm = 150;
        fx.synth.startPlayback(p, t, MixSettings{}, tr);
        Render r = render(fx.synth, 12.0);
        QVector<double> tempos;
        for (const auto& e : r.events)
            if (e.type == EngineEventType::Tempo)
                tempos << e.bpm;
        QCOMPARE(tempos, (QVector<double>{130, 140, 150}));
    }

    void meterChangeAppliesAtChordBoundary()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedChord;
        p.barsPerChord = 1;
        TimingSettings t;
        t.bpm = 240;
        t.countInBars = 0;
        fx.synth.startPlayback(p, t, MixSettings{}, TrainerSettings{});
        render(fx.synth, 0.6); // into the first bar
        TimingSettings t2 = t;
        t2.beatsPerBar = 3;
        fx.synth.setTiming(t2);
        Render r = render(fx.synth, 4.0);
        // The rest of the 4/4 bar finishes before 3/4 kicks in.
        QVector<int> beats;
        for (const auto& e : r.events)
            if (e.type == EngineEventType::Beat)
                beats << e.beatsPerBar;
        QVERIFY(beats.size() > 6);
        QCOMPARE(beats.first(), 4);
        QCOMPARE(beats.last(), 3);
        const int switchAt = beats.indexOf(3);
        for (int i = switchAt; i < beats.size(); ++i)
            QCOMPARE(beats[i], 3);
    }

    void everyModeAndStyleRenders()
    {
        for (int mode = 0; mode <= int(Mode::RandomChord); ++mode) {
            for (int comp = 0; comp <= int(CompStyle::Off); ++comp) {
                for (int bass = 0; bass <= int(BassStyle::Off); ++bass) {
                    Fixture fx;
                    PracticeSettings p;
                    p.mode = Mode(mode);
                    p.progression = 9; // jazz blues: half-bar chords
                    TimingSettings t;
                    t.bpm = 300;
                    t.beatsPerBar = 7;
                    t.beatUnit = 8;
                    t.swing = 0.66;
                    MixSettings m;
                    m.comp = CompStyle(comp);
                    m.bassStyle = BassStyle(bass);
                    fx.synth.startPlayback(p, t, m, TrainerSettings{});
                    Render r = render(fx.synth, 4.0);
                    for (float s : r.mono)
                        QVERIFY(std::isfinite(s) && std::abs(s) <= 1.0f);
                    if (comp != int(CompStyle::Off) || bass != int(BassStyle::Off))
                        QVERIFY(rms(r.mono, 0, r.mono.size()) > 0.005);
                }
            }
        }
    }

    void drumsPlayInEveryStyleAndMeter()
    {
        for (int style = int(DrumStyle::Swing); style <= int(DrumStyle::Funk); ++style) {
            for (int bpb : {3, 4, 5, 7}) {
                Fixture fx;
                PracticeSettings p;
                p.mode = Mode::FixedChord;
                TimingSettings t;
                t.bpm = 160;
                t.beatsPerBar = bpb;
                t.beatUnit = bpb >= 5 ? 8 : 4;
                t.countInBars = 0;
                MixSettings m;
                m.comp = CompStyle::Off;
                m.bassStyle = BassStyle::Off;
                m.click = 0.0f;
                m.drumStyle = DrumStyle(style);
                fx.synth.startPlayback(p, t, m, TrainerSettings{});
                Render r = render(fx.synth, 3.0);
                for (float s : r.mono)
                    QVERIFY(std::isfinite(s) && std::abs(s) <= 1.0f);
                QVERIFY2(rms(r.mono, 0, r.mono.size()) > 0.005,
                         qPrintable(QString("style %1 in %2 beats is silent").arg(style).arg(bpb)));
            }
        }
    }

    void newCompStylesPlay()
    {
        for (CompStyle c : {CompStyle::Bossa, CompStyle::Funk, CompStyle::Waltz}) {
            Fixture fx;
            PracticeSettings p;
            p.mode = Mode::FixedChord;
            TimingSettings t;
            t.countInBars = 0;
            t.beatsPerBar = c == CompStyle::Waltz ? 3 : 4;
            MixSettings m;
            m.comp = c;
            m.bassStyle = BassStyle::Off;
            m.click = 0.0f;
            fx.synth.startPlayback(p, t, m, TrainerSettings{});
            Render r = render(fx.synth, 4.0);
            QVERIFY(rms(r.mono, 0, r.mono.size()) > 0.005);
        }
    }

    void callAndResponseAlternates()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedChord;
        TimingSettings t;
        t.bpm = 120; // 2 s per bar
        t.countInBars = 0;
        MixSettings m; // only the melody is audible
        m.comp = CompStyle::Off;
        m.bassStyle = BassStyle::Off;
        m.click = 0.0f;
        TrainerSettings tr;
        tr.callResponse = true;
        tr.callBars = 1;
        fx.synth.startPlayback(p, t, m, tr);
        Render r = render(fx.synth, 8.0);
        QVector<int> phaseByBar(4, -1);
        for (const auto& e : r.events)
            if (e.type == EngineEventType::Beat && e.bar < 4)
                phaseByBar[e.bar] = e.callPhase;
        QCOMPARE(phaseByBar, (QVector<int>{1, 2, 1, 2}));
        // Call bars have melody; response bars are (nearly) silent once the last note dies away.
        QVERIFY(rms(r.mono, 0, 96000) > 0.005);
        QVERIFY(rms(r.mono, 96000 + 30000, 192000) < 1e-3);
    }

    // A song's melody plays when asked (and only then), in time, without clipping.
    void songMelodyPlays()
    {
        auto play = [](bool on, double seconds) {
            Fixture fx;
            PracticeSettings p;
            p.mode = Mode::FixedProgression;
            p.progression = kSongProgression;
            p.song = "birth-of-the-blues";
            p.key = 0;
            TimingSettings t;
            t.bpm = 120; // 2 s per bar
            t.countInBars = 0;
            MixSettings m; // only the melody is audible
            m.comp = CompStyle::Off;
            m.bassStyle = BassStyle::Off;
            m.click = 0.0f;
            m.playMelody = on;
            fx.synth.startPlayback(p, t, m, TrainerSettings{});
            return render(fx.synth, seconds);
        };
        const Render on = play(true, 12.0);
        for (float s : on.mono) {
            QVERIFY(std::isfinite(s));
            QVERIFY(std::abs(s) <= 1.0f);
        }
        QVERIFY(rms(on.mono, 0, kRate) > 0.005); // E4, a half note
        // Bar 6 opens with a quarter rest after bar 5's half notes, then the line comes back in.
        const double rest = rms(on.mono, size_t(10.3 * kRate), size_t(10.5 * kRate));
        const double after = rms(on.mono, size_t(10.6 * kRate), size_t(11.0 * kRate));
        QVERIFY2(after > 3 * rest, qPrintable(QString("rest %1, after %2").arg(rest).arg(after)));
        QVERIFY(rms(play(false, 2.0).mono, 0, 2 * kRate) < 1e-4); // off: silence
    }

    void guideTonesFollowTheLine()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = 0; // ii–V–I
        TimingSettings t;
        t.countInBars = 0;
        TrainerSettings tr;
        tr.playGuideTones = true;
        MixSettings m;
        m.comp = CompStyle::Off;
        m.bassStyle = BassStyle::Off;
        m.click = 0.0f;
        fx.synth.startPlayback(p, t, m, tr);
        Render r = render(fx.synth, 7.5);
        QVector<GuideTone> heard;
        for (const auto& e : r.events)
            if (e.type == EngineEventType::ChordChange && !e.preview)
                heard << e.guideTone;
        QCOMPARE(heard.size(), 3);
        const auto& steps = progressionTemplates()[0].steps;
        const QVector<GuideTone> line = guideToneLine(progressionChords(steps, 0));
        for (int i = 0; i < 3; ++i)
            QCOMPARE(heard[i].midi, line[i].midi);
        QVERIFY(rms(r.mono, 0, r.mono.size()) > 0.005);
    }

    // Scale practice: a drone on the root that holds steady (no piano decay, no bass or drums), and moves with the key.
    void droneSustains()
    {
        Fixture fx;
        PracticeSettings p;
        p.mode = Mode::CycledChord;
        p.barsPerChord = 2;
        p.quality = theory::qualityIndex("m7b5"); // Locrian's chord
        p.drone = true;
        TimingSettings t;
        t.bpm = 120; // a chord = 2 bars = 4 s
        t.countInBars = 0;
        MixSettings m;
        m.click = 0; // the drone alone
        m.drumStyle = DrumStyle::Swing;
        m.bassStyle = BassStyle::Walking;
        fx.synth.startPlayback(p, t, m, TrainerSettings{});
        Render r = render(fx.synth, 10.0);
        const double early = rms(r.mono, kRate * 1, kRate * 2), late = rms(r.mono, kRate * 3, kRate * 4);
        QVERIFY(early > 0.01);
        QVERIFY(late > early * 0.85); // doesn't fade like the piano
        QVERIFY(rms(r.mono, kRate * 5, kRate * 6) > 0.01); // the next key's drone
        for (float s : r.mono)
            QVERIFY(std::isfinite(s) && std::abs(s) <= 1.0f);
        // It holds the whole chord: C m7♭5 has a G♭ (F♯4 in the voicing), and nothing at A4.
        auto energy = [&](double hz) {
            double re = 0, im = 0;
            for (int i = kRate; i < kRate * 3; ++i) {
                re += r.mono[size_t(i)] * std::cos(2 * M_PI * hz * i / kRate);
                im += r.mono[size_t(i)] * std::sin(2 * M_PI * hz * i / kRate);
            }
            return re * re + im * im;
        };
        QVERIFY(energy(369.99) > 20 * energy(440.0));

        // Without the drone the same chord on piano dies away.
        Fixture fx2;
        p.drone = false;
        m.drumStyle = DrumStyle::Off;
        m.bassStyle = BassStyle::Off;
        m.comp = CompStyle::Sustain;
        fx2.synth.startPlayback(p, t, m, TrainerSettings{});
        Render r2 = render(fx2.synth, 4.0);
        QVERIFY(rms(r2.mono, kRate * 1 + kRate / 2, kRate * 2 - 1000) < rms(r2.mono, 2000, kRate / 2));
    }

    void stopReleasesAndSilences()
    {
        Fixture fx;
        fx.synth.startPlayback(PracticeSettings{}, TimingSettings{}, MixSettings{}, TrainerSettings{});
        render(fx.synth, 3.0);
        fx.synth.stopPlayback();
        QVERIFY(!fx.synth.isPlaying());
        Render r = render(fx.synth, 2.0);
        QVERIFY(rms(r.mono, r.mono.size() - 20000, r.mono.size()) < 1e-4);
        QVERIFY(r.events.empty());
    }
};

QTEST_GUILESS_MAIN(TestSynth)
#include "test_synth.moc"
