#include <QtTest>

#include "generator.h"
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
