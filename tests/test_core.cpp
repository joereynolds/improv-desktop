#include <QtTest>

#include "generator.h"
#include "practicelog.h"
#include "rhythm.h"
#include "scales.h"
#include "setlist.h"
#include "songs.h"
#include "progressions.h"
#include "theory.h"

using theory::Chord;
using theory::parseChord;
using theory::qualityIndex;

class TestCore : public QObject {
    Q_OBJECT
private slots:
    void parsesChordSymbols_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<int>("root");
        QTest::addColumn<QString>("quality");
        QTest::newRow("Dm7") << "Dm7" << 2 << "m7";
        QTest::newRow("G7") << "G7" << 7 << "7";
        QTest::newRow("Cmaj7") << "Cmaj7" << 0 << "maj7";
        QTest::newRow("CM7") << "CM7" << 0 << "maj7";
        QTest::newRow("Bb unicode") << "B♭7" << 10 << "7";
        QTest::newRow("F#ø") << "F#ø" << 6 << "m7b5";
        QTest::newRow("C-7") << "C-7" << 0 << "m7";
        QTest::newRow("Eb7b9") << "Eb7b9" << 3 << "7b9";
        QTest::newRow("slash") << "Ebmaj7/G" << 3 << "maj7";
        QTest::newRow("triad") << "A" << 9 << "maj";
        QTest::newRow("minor triad") << "Am" << 9 << "min";
        QTest::newRow("Cb") << "Cb" << 11 << "maj";
        QTest::newRow("alt") << "G7alt" << 7 << "7alt";
        QTest::newRow("mMaj7") << "Cm(maj7)" << 0 << "mMaj7";
        QTest::newRow("case insensitive") << "DMIN7" << 2 << "m7";
    }
    void parsesChordSymbols()
    {
        QFETCH(QString, text);
        QFETCH(int, root);
        QFETCH(QString, quality);
        auto c = parseChord(text);
        QVERIFY2(c.has_value(), qPrintable(text));
        QCOMPARE(c->root, root);
        QCOMPARE(theory::qualities()[c->quality].id, quality);
    }

    void rejectsGarbage()
    {
        QVERIFY(!parseChord("H7").has_value());
        QVERIFY(!parseChord("Cxyz").has_value());
        QVERIFY(!parseChord("").has_value());
    }

    void chordNamesRoundTrip()
    {
        for (int r = 0; r < 12; ++r) {
            for (int q = 0; q < theory::qualities().size(); ++q) {
                Chord c{r, q};
                auto back = parseChord(theory::chordName(c));
                QVERIFY2(back.has_value(), qPrintable(theory::chordName(c)));
                QCOMPARE(*back, c);
            }
        }
    }

    void parsesProgressionWithBars()
    {
        ParseResult r = parseProgression("Dm7 G7 | Cmaj7 | % |");
        QVERIFY(r.error.isEmpty());
        QCOMPARE(r.steps.size(), 4);
        QCOMPARE(r.steps[0].bars, 0.5);
        QCOMPARE(r.steps[1].bars, 0.5);
        QCOMPARE(r.steps[2].bars, 1.0);
        QCOMPARE(r.steps[3].offset, 0);
    }

    void parsesProgressionWithoutBars()
    {
        ParseResult r = parseProgression("Dm7 G7 Cmaj7");
        QVERIFY(r.error.isEmpty());
        QCOMPARE(r.steps.size(), 3);
        QVERIFY(!parseProgression("Dm7 Q7").error.isEmpty());
    }

    void templatesAreValid()
    {
        for (const auto& t : progressionTemplates()) {
            QVERIFY(!t.steps.isEmpty());
            for (const auto& s : t.steps) {
                QVERIFY(s.quality >= 0);
                QVERIFY(s.bars > 0);
            }
        }
    }

    void fixedProgressionLoopsInKey()
    {
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = 0; // ii-V-I
        p.key = 3;         // Eb
        Generator g(p, 4, 1);
        QCOMPARE(g.next().chord, (Chord{5, qualityIndex("m7")}));
        QCOMPARE(g.next().chord, (Chord{10, qualityIndex("7")}));
        ChordEvent i = g.next();
        QCOMPARE(i.chord, (Chord{3, qualityIndex("maj7")}));
        QCOMPARE(i.beats, 8);
        QCOMPARE(g.next().chord.root, 5); // loops, same key
    }

    void cycledProgressionTransposes()
    {
        PracticeSettings p;
        p.mode = Mode::CycledProgression;
        p.progression = 0;
        p.key = 0;
        p.cycleInterval = 2;
        Generator g(p, 4, 1);
        for (int i = 0; i < 3; ++i)
            g.next();
        ChordEvent e = g.next();
        QCOMPARE(e.chord.root, 4); // ii of D
        QCOMPARE(e.keyRoot, 2);
    }

    void halfBarsSplitOddMeters()
    {
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = kCustomProgression;
        p.customProgression = "Dm7 G7 | C |";
        Generator g(p, 5, 1);
        int a = g.next().beats;
        int b = g.next().beats;
        QCOMPARE(a + b, 5);
        QVERIFY(a >= 2 && b >= 2);
        QCOMPARE(g.next().beats, 5);
    }

    void cycledChordMoves()
    {
        PracticeSettings p;
        p.mode = Mode::CycledChord;
        p.key = 0;
        p.quality = qualityIndex("m7");
        p.cycleInterval = 5;
        p.barsPerChord = 1;
        Generator g(p, 4, 1);
        QCOMPARE(g.next().chord.root, 0);
        QCOMPARE(g.next().chord.root, 5);
        QCOMPARE(g.next().chord.root, 10);
    }

    void randomChordsUseAllowedQualities()
    {
        PracticeSettings p;
        p.mode = Mode::RandomChord;
        p.randomQualities = {qualityIndex("m7"), qualityIndex("7")};
        Generator g(p, 4, 42);
        theory::Chord prev{-1, -1};
        for (int i = 0; i < 200; ++i) {
            ChordEvent e = g.next();
            QVERIFY(p.randomQualities.contains(e.chord.quality));
            QVERIFY(e.chord != prev);
            prev = e.chord;
        }
    }

    void customErrorFallsBack()
    {
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = kCustomProgression;
        p.customProgression = "nonsense";
        Generator g(p, 4, 1);
        QVERIFY(!g.error().isEmpty());
        QCOMPARE(g.next().chord.quality, qualityIndex("m7"));
    }

    void spellsChordTones()
    {
        QCOMPARE(theory::spellChordTone(4, 4, "3"), QString("G♯"));          // E7 3rd
        QCOMPARE(theory::spellChordTone(1, 10, "♭7"), QString("C♭"));        // D♭7 ♭7
        QCOMPARE(theory::spellChordTone(0, 9, "°7"), QString("B𝄫"));         // C°7
        QCOMPARE(theory::spellChordTone(7, 15, "♯9"), QString("A♯"));        // G7alt ♯9
        QCOMPARE(theory::spellChordTone(7, 20, "♭13"), QString("E♭"));       // G7alt ♭13
        QCOMPARE(theory::spellChordTone(2, 3, "♭3"), QString("F"));          // Dm7
        QCOMPARE(theory::spellChordTone(6, 0, "1", true), QString("F♯"));
    }

    void romanNumerals()
    {
        QCOMPARE(romanNumeral(2, qualityIndex("m7")), QString("ii7"));
        QCOMPARE(romanNumeral(7, qualityIndex("7")), QString("V7"));
        QCOMPARE(romanNumeral(0, qualityIndex("maj7")), QString("Imaj7"));
        QCOMPARE(romanNumeral(11, qualityIndex("m7b5")), QString("viiø7"));
        QCOMPARE(romanNumeral(6, qualityIndex("dim7")), QString("♯iv°7"));
        QCOMPARE(romanNumeral(10, qualityIndex("maj")), QString("♭VII"));
    }

    void progressionAttachedToEvents()
    {
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = 0;
        Generator g(p, 4, 1);
        ChordEvent a = g.next();
        ChordEvent b = g.next();
        QCOMPARE(a.progressionName, QString("Major ii–V–I"));
        QCOMPARE(a.progression.size(), 3);
        QCOMPARE(a.step, 0);
        QCOMPARE(b.step, 1);
        p.mode = Mode::FixedChord;
        QCOMPARE(Generator(p, 4, 1).next().step, -1);
    }

    void guideToneLineIsSmooth()
    {
        // ii–V–I in C: F (♭3 of Dm7) -> F (♭7 of G7) -> E (3 of Cmaj7), or the 7th-3rd-7th version.
        QVector<Chord> chords{{2, qualityIndex("m7")}, {7, qualityIndex("7")}, {0, qualityIndex("maj7")}};
        QVector<GuideTone> line = guideToneLine(chords, 64);
        QCOMPARE(line.size(), 3);
        for (int i = 0; i < line.size(); ++i) {
            QVERIFY(line[i].midi >= 57 && line[i].midi <= 76);
            const auto& q = theory::qualities()[chords[i].quality];
            QVERIFY(theory::isGuideToneLabel(q.degreeLabels[line[i].intervalIndex]));
            QCOMPARE(theory::mod12(line[i].midi), theory::mod12(chords[i].root + q.intervals[line[i].intervalIndex]));
            if (i > 0)
                QVERIFY(std::abs(line[i].midi - line[i - 1].midi) <= 2);
        }
        // ♭13 is not a guide tone; triads fall back to other chord tones.
        QVERIFY(!theory::isGuideToneLabel("♭13"));
        QVERIFY(nearestGuideTone({0, qualityIndex("maj")}, 64).midi > 0);
        QVERIFY(nearestGuideTone({0, qualityIndex("7sus4")}, 64).midi > 0);
    }

    void sectionsInCustomProgressions()
    {
        ParseResult r = parseProgression("A: Dm7 G7 | Cmaj7 | B: % | Fmaj7 |");
        QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
        QCOMPARE(r.steps.size(), 5); // Dm7 G7 | Cmaj7 | (Cmaj7) | Fmaj7
        QCOMPARE(r.steps[0].section, QString("A"));
        QCOMPARE(r.steps[1].section, QString());
        QCOMPARE(r.steps[2].section, QString());
        QCOMPARE(r.steps[3].section, QString("B"));
        QCOMPARE(r.steps[3].quality, qualityIndex("maj7"));
        ParseResult flat = parseProgression("A: C F B: G C");
        QCOMPARE(flat.steps.size(), 4);
        QCOMPARE(flat.steps[2].section, QString("B"));
        QCOMPARE(flat.steps[2].bars, 1.0);
    }

    void formsAre32Bars()
    {
        for (const auto& t : progressionTemplates()) {
            if (!t.name.startsWith("Form:"))
                continue;
            double bars = 0;
            for (const auto& s : t.steps)
                bars += s.bars;
            QVERIFY2(bars == 32.0 || bars == 16.0, qPrintable(t.name));
            QVERIFY(!t.steps.first().section.isEmpty());
            PracticeSettings p;
            p.mode = Mode::FixedProgression;
            p.progression = int(&t - progressionTemplates().data());
            QVERIFY(Generator(p, 4, 1).next().context.startsWith("Chorus 1"));
        }
    }

    void savedProgressionName()
    {
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = kCustomProgression;
        p.customProgression = "C F";
        p.customName = "My tune";
        QCOMPARE(Generator(p, 4, 1).next().progressionName, QString("My tune"));
    }

    void rhythmsArePlayable()
    {
        QRandomGenerator rng(3);
        for (int bpb : {2, 3, 4, 5, 7, 12}) {
            for (int i = 0; i < 200; ++i) {
                QVector<RhythmCell> r = randomRhythm(rng, bpb);
                QCOMPARE(r.size(), bpb * 2);
                QVERIFY(std::count(r.begin(), r.end(), RhythmCell::Attack) >= 2);
                QVERIFY(r.first() != RhythmCell::Hold);
                for (int k = 1; k < r.size(); ++k)
                    if (r[k] == RhythmCell::Hold)
                        QVERIFY(r[k - 1] != RhythmCell::Rest);
            }
        }
    }

    void practiceLogRoundTripAndSummary()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("log.json");
        const QDate today(2026, 12, 2);
        {
            PracticeLog log(path);
            QVERIFY(log.sessions().isEmpty());
            auto mk = [&](int daysAgo, int secs, QVector<int> keys) {
                PracticeSession s;
                s.start = QDateTime(today.addDays(-daysAgo), QTime(18, 0));
                s.seconds = secs;
                s.mode = "Fixed progression";
                s.material = "Major ii–V–I";
                s.keys = keys;
                return s;
            };
            QVERIFY(log.add(mk(0, 600, {0, 5})));
            QVERIFY(log.add(mk(1, 300, {7})));
            QVERIFY(log.add(mk(2, 120, {})));
            QVERIFY(log.add(mk(4, 60, {2})));  // breaks the streak (day 3 missing)
            QVERIFY(log.add(mk(10, 900, {3}))); // outside the week
        }
        PracticeLog reloaded(path);
        QCOMPARE(reloaded.sessions().size(), 5);
        QCOMPARE(reloaded.sessions().first().keys, (QVector<int>{0, 5}));
        QCOMPARE(reloaded.sessions().first().material, QString("Major ii–V–I"));

        PracticeSummary s = summarize(reloaded.sessions(), today);
        QCOMPARE(s.totalSeconds, 1980);
        QCOMPARE(s.weekSeconds, 1080);
        QCOMPARE(s.weekSessions, 4);
        QCOMPARE(s.streakDays, 3);
        QCOMPARE(s.weekKeySeconds[0], 300);
        QCOMPARE(s.weekKeySeconds[7], 300);
        QCOMPARE(s.weekKeySeconds[3], 0);
        // No practice yet today: the streak still counts from yesterday.
        QCOMPARE(summarize(reloaded.sessions(), today.addDays(1)).streakDays, 3);
        QCOMPARE(summarize(reloaded.sessions(), today.addDays(2)).streakDays, 0);

        QVERIFY(reloaded.clear());
        QVERIFY(PracticeLog(path).sessions().isEmpty());
        QCOMPARE(formatDuration(45), QString("45s"));
        QCOMPARE(formatDuration(720), QString("12m"));
        QCOMPARE(formatDuration(3900), QString("1h 05m"));
    }

    void groupings()
    {
        QCOMPARE(defaultGrouping(5, 8), (QVector<int>{3, 2}));
        QCOMPARE(defaultGrouping(7, 8), (QVector<int>{2, 2, 3}));
        QCOMPARE(defaultGrouping(12, 8), (QVector<int>{3, 3, 3, 3}));
        QCOMPARE(defaultGrouping(11, 8), (QVector<int>{3, 3, 3, 2}));
        QCOMPARE(defaultGrouping(4, 4), (QVector<int>{4}));
        QCOMPARE(parseGrouping("2+3", 5), (QVector<int>{2, 3}));
        QVERIFY(parseGrouping("2+2", 5).isEmpty());
        QVERIFY(parseGrouping("a+b", 5).isEmpty());
    }

    // Scales: spelling, patterns, and how a pass fits the vamp.
    void scalePractice()
    {
        auto names = [](const QVector<scales::Note>& notes) {
            QStringList out;
            for (const auto& n : notes)
                out << n.name;
            return out.join(" ");
        };
        const auto& dorian = scales::all()[scales::indexOf("dorian")];
        QCOMPARE(names(scales::spell(dorian, 2)), QString("D E F G A B C"));
        QCOMPARE(names(scales::spell(scales::all()[scales::indexOf("major")], 3)), QString("E♭ F G A♭ B♭ C D"));
        // A root that would need double flats is spelled the other way: F♯ Locrian, not G♭.
        const auto& locrian = scales::all()[scales::indexOf("locrian")];
        QCOMPARE(scales::rootName(locrian, 6), QString("F♯"));
        QCOMPARE(names(scales::spell(locrian, 6)), QString("F♯ G A B C D E"));
        QCOMPARE(names(scales::spell(scales::all()[scales::indexOf("altered")], 0)), QString("C D♭ D♯ E F♯ A♭ B♭"));
        QCOMPARE(names(scales::spell(scales::all()[scales::indexOf("blues")], 0)), QString("C E♭ F G♭ G B♭"));
        // B♭ instruments read concert C major as D major.
        QCOMPARE(names(scales::spell(scales::all()[scales::indexOf("major")], 0, 2)), QString("D E F♯ G A B C♯"));
        // Every scale spells with one name per note and matching degrees.
        for (const auto& s : scales::all()) {
            QCOMPARE(s.degrees.size(), s.intervals.size());
            QVERIFY(theory::qualityIndex(s.quality) >= 0);
            for (int root = 0; root < 12; ++root)
                for (const auto& n : scales::spell(s, root))
                    QVERIFY(!n.name.isEmpty());
        }

        // Patterns on a 7-note scale.
        auto steps = [](const char* id) { return scales::patternSteps(scales::patternIndex(id), 7); };
        QCOMPARE(steps("up-down"), (QVector<int>{0, 1, 2, 3, 4, 5, 6, 7, 6, 5, 4, 3, 2, 1, 0}));
        QCOMPARE(steps("thirds").mid(0, 6), (QVector<int>{0, 2, 1, 3, 2, 4}));
        QCOMPARE(steps("thirds").size(), 26);
        QCOMPARE(steps("fours").size(), 40);
        QCOMPARE(steps("1235").mid(0, 4), (QVector<int>{0, 1, 2, 4}));
        QCOMPARE(steps("triads").mid(0, 6), (QVector<int>{0, 2, 4, 1, 3, 5}));
        QCOMPARE(steps("sevenths").mid(0, 4), (QVector<int>{0, 2, 4, 6}));

        // A pass is padded with rests to whole bars; notes past the octave go up.
        const auto pass = scales::pass(dorian, scales::patternIndex("up-down"), 2, 8);
        QCOMPARE(pass.size(), 16);
        QVERIFY(pass.last().name.isEmpty());
        QCOMPARE(pass[7].name, QString("D"));
        QCOMPARE(pass[7].midi, pass[0].midi + 12);

        // The vamp follows the scale: Dorian over m7, one pass per chord.
        PracticeSettings p;
        p.mode = Mode::CycledChord;
        p.scale = scales::indexOf("dorian");
        p.scalePattern = scales::patternIndex("thirds");
        p.scaleApplyBars = 0;
        scales::sync(p, 4);
        QCOMPARE(p.quality, theory::qualityIndex("m6"));
        QVERIFY(p.drone); // a drone on the root, not a chord vamp
        QCOMPARE(p.barsPerChord, 4); // 26 eighths
        p.scaleNotesPerBeat = 1;
        scales::sync(p, 4);
        QCOMPARE(p.barsPerChord, 7); // 26 quarters
        p.scaleApplyBars = 4; // then four bars to improvise
        scales::sync(p, 4);
        QCOMPARE(p.barsPerChord, 11);
        p.mode = Mode::FixedProgression;
        QVERIFY(!scales::active(p)); // only alongside the chord modes

        // Phrygian drones on m7♭9 (E G B D F), minor 3rd and all. sus♭9 is still a chord you can write.
        const int susb9 = theory::qualityIndex("7sus4b9");
        const int m7b9 = theory::qualityIndex("m7b9");
        QCOMPARE(scales::all()[scales::indexOf("phrygian")].quality, QString("m7b9"));
        for (const char* text : {"Em7♭9", "E-7b9", "Emin7b9", "Em7(b9)"}) {
            const auto c = theory::parseChord(QString::fromUtf8(text));
            QVERIFY2(c && c->root == 4 && c->quality == m7b9, text);
        }
        QCOMPARE(theory::chordName({2, m7b9}), QString("Dm7♭9"));
        QCOMPARE(theory::chordPitchClasses({4, m7b9}), (QVector<int>{4, 7, 11, 2, 5}));
        QCOMPARE(scales::all()[scales::indexOf("dorian")].quality, QString("m6"));
        for (const char* text : {"E7sus♭9", "E7susb9", "Esusb9", "E7sus4(b9)"}) {
            const auto c = theory::parseChord(QString::fromUtf8(text));
            QVERIFY2(c && c->root == 4 && c->quality == susb9, text);
        }
        QCOMPARE(theory::chordName({4, susb9}), QString("E7sus♭9"));
        QCOMPARE(theory::chordPitchClasses({4, susb9}), (QVector<int>{4, 9, 11, 2, 5}));
    }

    // The setlist: add/remove, reorder, and it survives a save and load.
    void setlist()
    {
        Setlist s;
        QVERIFY(s.toggle("autumn-leaves"));
        QVERIFY(s.toggle("giant-steps"));
        QVERIFY(s.toggle("inner-urge"));
        QVERIFY(!s.toggle("giant-steps")); // second time takes it out
        QCOMPARE(s.songs, (QStringList{"autumn-leaves", "inner-urge"}));
        s.move(1, 0);
        QCOMPARE(s.songs, (QStringList{"inner-urge", "autumn-leaves"}));
        s.move(0, 99); // clamped
        QCOMPARE(s.songs, (QStringList{"autumn-leaves", "inner-urge"}));
        s.choruses = 3;

        QTemporaryDir dir;
        const QString path = dir.filePath("sub/setlist.json");
        QVERIFY(saveSetlist(s, path));
        const Setlist back = loadSetlist(path);
        QCOMPARE(back.songs, s.songs);
        QCOMPARE(back.choruses, 3);
        QVERIFY(loadSetlist(dir.filePath("missing.json")).songs.isEmpty());
    }

    // Every file in songs/ must load: a typo in a contributed song fails the build's tests.
    void builtInSongsLoad()
    {
        QStandardPaths::setTestModeEnabled(true); // ignore the developer's own songs folder
        reloadSongs();
        for (const QString& e : songErrors())
            qWarning("%s", qPrintable(e));
        QVERIFY(songErrors().isEmpty());
        QVERIFY(songLibrary().size() >= 15);
        for (const Song& s : songLibrary()) {
            QVERIFY2(!s.title.isEmpty() && !s.composer.isEmpty(), qPrintable(s.id));
            QVERIFY2(s.bpm > 0, qPrintable(s.id));
            QVERIFY2(songBars(s) >= 8, qPrintable(s.id));
            // Every bar is filled exactly: no fractional bar at the end.
            QVERIFY2(qFuzzyCompare(songBars(s), std::round(songBars(s))), qPrintable(s.id));
        }
        const Song* giant = findSong("giant-steps");
        QVERIFY(giant);
        QCOMPARE(songBars(*giant), 16.0);
        QCOMPARE(giant->key, 11); // B
        QCOMPARE(findSong("all-the-things-you-are") ? songBars(*findSong("all-the-things-you-are")) : 0.0, 36.0);
        QVERIFY(!findSong("autumn-leaves")->minor);
        QCOMPARE(findSong("autumn-leaves")->key, 7); // G
        QVERIFY(findSong("blue-bossa")->minor);
        // Sorted by title, ignoring a leading "A", "An" or "The".
        auto sortKey = [](QString t) { return t.remove(QRegularExpression("^[^[:alnum:]]*")).remove(QRegularExpression("^(The|An|A) ")); };
        for (int i = 1; i < songLibrary().size(); ++i)
            QVERIFY2(QString::localeAwareCompare(sortKey(songLibrary()[i - 1].title), sortKey(songLibrary()[i].title)) <= 0,
                     qPrintable(songLibrary()[i].title));
        QVERIFY(songLibrary().size() >= 200);
    }

    void songFormat()
    {
        const Song s = parseSong("# a comment line\n"
                                 "title: Test Tune\n"
                                 "composer: Nobody\n"
                                 "key: F# minor\n"
                                 "tempo: 140\n"
                                 "time: 5/4\n"
                                 "grouping: 3+2\n"
                                 "feel: Bossa\n"
                                 "\n"
                                 "A: F#m7 B7 | %\n" // no closing bar line
                                 "Bridge: Gmaj7 |\n",
                                 "test-tune");
        QVERIFY2(s.error.isEmpty(), qPrintable(s.error));
        QCOMPARE(s.title, QString("Test Tune"));
        QCOMPARE(s.key, 6);
        QVERIFY(s.minor);
        QCOMPARE(s.bpm, 140);
        QCOMPARE(s.beatsPerBar, 5);
        QCOMPARE(s.grouping, (QVector<int>{3, 2}));
        QCOMPARE(s.feel, QString("Bossa"));
        QCOMPARE(songBars(s), 3.0);
        QCOMPARE(s.steps.size(), 5); // F#m7 B7 | F#m7 B7 | Gmaj7
        QCOMPARE(s.steps[0].offset, 0); // relative to F#
        QCOMPARE(s.steps[1].offset, 5); // B
        QCOMPARE(s.steps[4].offset, 1); // G
        QCOMPARE(s.steps[0].section, QString("A"));
        QCOMPARE(s.steps[4].section, QString("Bridge"));

        // No key: the first chord is home.
        QCOMPARE(parseSong("Dm7 G7 | Cmaj7 |", "x").key, 2);
        QCOMPARE(parseSong("Dm7 G7 | Cmaj7 |", "x").title, QString("x"));

        // Mistakes are reported, not guessed at.
        QVERIFY(!parseSong("key: H\nC |", "x").error.isEmpty());
        QVERIFY(!parseSong("Cmaj7 | Xyz7 |", "x").error.isEmpty());
        QVERIFY(!parseSong("time: 4/3\nC |", "x").error.isEmpty());
        QVERIFY(!parseSong("time: 5/4\ngrouping: 2+2\nC |", "x").error.isEmpty());
        QVERIFY(!parseSong("title: Empty\n", "x").error.isEmpty());
    }

    // A song plays in whatever key you choose, and round the keys moves it.
    void songsPlayInAnyKey()
    {
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = kSongProgression;
        p.song = "autumn-leaves";
        p.key = 7; // as written: G
        Generator g(p, 4, 1);
        ChordEvent e = g.next();
        QCOMPARE(theory::chordName(e.chord), QString("Am7"));
        QCOMPARE(e.progressionName, QString("Autumn Leaves"));
        QCOMPARE(e.step, 0);
        QCOMPARE(e.progression.first().section, QString("A"));

        p.key = 2; // moved to D
        Generator d(p, 4, 1);
        QCOMPARE(theory::chordName(d.next().chord), QString("Em7"));
        QCOMPARE(theory::chordName(d.next().chord), QString("A7"));

        p.song = "no-such-song";
        Generator missing(p, 4, 1);
        QVERIFY(!missing.error().isEmpty());
        QVERIFY(missing.next().beats > 0); // still plays something
    }

    // Melody lines: parsed per bar, checked against the meter and the chords, spelled in any key.
    void songMelody()
    {
        const Song s = parseSong("key: C\n"
                                 "A: C | Dm7 G7 | C |\n"
                                 "melody: E4q. F#4e G4h~ | G4e3 A4e3 Bb4e3 rq C5h | rw\n",
                                 "x");
        QVERIFY2(s.error.isEmpty(), qPrintable(s.error));
        QCOMPARE(s.melody.size(), 3);
        const melody::Bar& b = s.melody[0];
        QCOMPARE(b.size(), 3);
        QCOMPARE(b[0].semis, 4);    // E above C
        QCOMPARE(b[0].length, 1.5); // dotted quarter
        QCOMPARE(b[1].start, 1.5);
        QCOMPARE(b[1].semis, 6);    // F♯
        QVERIFY(b[2].tie);
        QVERIFY(s.melody[1][0].triplet);
        QCOMPARE(s.melody[1][0].tuplet, 3);
        {
            // Quintuplets: five sixteenths in one beat.
            const Song q = parseSong("A: C |\nmelody: C5s5 D5s5 E5s5 F5s5 G5s5 C5q C5h |", "x");
            QVERIFY2(q.error.isEmpty(), qPrintable(q.error));
            QCOMPARE(q.melody[0][4].tuplet, 5);
            QVERIFY(qAbs(q.melody[0][5].start - 1.0) < 1e-9);
        }
        QCOMPARE(s.melody[1][0].length, 1.0 / 3);
        QCOMPARE(s.melody[1][2].semis, 10); // B♭
        QVERIFY(s.melody[1][3].rest);
        QVERIFY(s.melody[2][0].rest);

        // The tie joins G4h into the next bar's first G (a triplet eighth).
        const auto sounding = melody::sounding(s.melody, 4);
        QCOMPARE(sounding[2].start, 2.0);
        QCOMPARE(sounding[2].length, 2.0 + 1.0 / 3);
        QCOMPARE(sounding.size(), 6); // E F♯ G~G A B♭ C, less the tied G

        // Spelling: the melody moves the shortest way and keeps its letters.
        QCOMPARE(melody::shiftTo(0, 3), 3);   // C → E♭: up a minor 3rd
        QCOMPARE(melody::shiftTo(0, 7), -5);  // C → G: down a 4th
        QCOMPARE(melody::shiftTo(0, 6), 6);   // a tritone goes up
        QCOMPARE(melody::spell(b[0], 0, 0, "E♭", 3).name, QString("G"));
        QCOMPARE(melody::spell(b[0], 0, 0, "E♭", 3).midi, 67);
        QCOMPARE(melody::spell(b[1], 0, 0, "E♭", 3).name, QString("A"));
        QCOMPARE(melody::spell(s.melody[1][2], 0, 0, "E♭", 3).name, QString("D♭"));
        QCOMPARE(melody::spell(b[0], 0, 0, "F♯", 6).name, QString("A♯"));
        QCOMPARE(melody::spell(b[1], 0, 0, "G♭", 6).name, QString("C"));
        QCOMPARE(melody::spell(b[0], 0, 0, "G", -5).midi, 59); // B3

        // Mistakes are reported.
        QVERIFY(parseSong("A: C | C |\nmelody: C4w | C4h |", "x").error.contains("bar 2"));
        QVERIFY(!parseSong("A: C | C |\nmelody: C4w |", "x").error.isEmpty()); // too few bars
        QVERIFY(!parseSong("A: C |\nmelody: H4w |", "x").error.isEmpty());
        QVERIFY(!parseSong("A: C |\nmelody: C4x |", "x").error.isEmpty());
        QVERIFY(!parseSong("time: 3/4\nA: C |\nmelody: C4w |", "x").error.isEmpty());
        QVERIFY(parseSong("time: 3/4\nA: C |\nmelody: C4h. |", "x").error.isEmpty());

        // A song's chords carry their notes, in beats from the chord, at sounding pitch in the chosen key.
        const Song* blues = findSong("birth-of-the-blues");
        QVERIFY(blues && !blues->melody.isEmpty());
        PracticeSettings p;
        p.mode = Mode::FixedProgression;
        p.progression = kSongProgression;
        p.song = "birth-of-the-blues";
        p.key = 0;
        Generator g(p, 4, 1);
        ChordEvent c = g.next(); // C: E4h
        QCOMPARE(c.melody.size(), 1);
        QCOMPARE(c.melody[0].midi, 64);
        QCOMPARE(c.melody[0].length, 2.0);
        ChordEvent dim = g.next(); // C♯°7: F4e G4q G4e
        QCOMPARE(dim.melody.size(), 3);
        QCOMPARE(dim.melody[1].start, 0.5);
        QCOMPARE(dim.melody[1].midi, 67);
        p.key = 3; // E♭: everything up a minor 3rd
        Generator up(p, 4, 1);
        QCOMPARE(up.next().melody[0].midi, 67);
        // Songs without a melody have none.
        p.song = "autumn-leaves";
        Generator none(p, 4, 1);
        QVERIFY(none.next().melody.isEmpty());
    }

    void dealerProducesValidSessions()
    {
        QRandomGenerator rng(7);
        for (int i = 0; i < 500; ++i) {
            DealtSession d = dealSession(rng, 80, 200);
            QVERIFY(d.practice.mode != Mode::DealersChoice);
            QVERIFY(d.practice.quality >= 0);
            int sum = 0;
            for (int v : d.grouping)
                sum += v;
            QCOMPARE(sum, d.beatsPerBar);
            QVERIFY(d.bpm >= 80 && d.bpm <= 360);
            Generator g(d.practice, d.beatsPerBar, 1);
            for (int k = 0; k < 20; ++k)
                QVERIFY(g.next().beats >= 1);
            QVERIFY(!describeDeal(d, 0, false).isEmpty());
        }
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "test_core.moc"
