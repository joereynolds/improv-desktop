#include "progressions.h"

#include <QHash>
#include <QRegularExpression>

namespace {

ProgressionStep st(int offset, const char* quality, double bars = 1.0)
{
    int q = theory::qualityIndex(QString::fromLatin1(quality));
    Q_ASSERT(q >= 0);
    return {offset, q, bars, {}};
}

// Joins named sections into a song form, e.g. form({{"A", a}, {"A", a}, {"B", b}, {"A", a}}).
QVector<ProgressionStep> form(const QVector<QPair<QString, QVector<ProgressionStep>>>& sections)
{
    QVector<ProgressionStep> out;
    for (const auto& [name, steps] : sections) {
        QVector<ProgressionStep> s = steps;
        s.first().section = name;
        out += s;
    }
    return out;
}

QVector<ProgressionTemplate> build()
{
    // Song forms. Sections are tagged so the display can show where you are in the tune.
    const QVector<ProgressionStep> rhythmA = {
        st(0, "maj7", .5), st(9, "7", .5), st(2, "m7", .5), st(7, "7", .5),
        st(0, "maj7", .5), st(9, "7", .5), st(2, "m7", .5), st(7, "7", .5),
        st(0, "maj7", .5), st(0, "7", .5), st(5, "maj7", .5), st(6, "dim7", .5),
        st(0, "maj7", .5), st(7, "7", .5), st(0, "maj7", .5), st(7, "7", .5)};
    const QVector<ProgressionStep> rhythmB = {st(4, "7", 2), st(9, "7", 2), st(2, "7", 2), st(7, "7", 2)};
    const QVector<ProgressionStep> standardA = {st(0, "maj7"), st(9, "m7"), st(2, "m7"), st(7, "7"),
                                                st(4, "m7"), st(9, "7alt"), st(2, "m7"), st(7, "7")};
    const QVector<ProgressionStep> standardB = {st(5, "maj7", 2), st(5, "m7"), st(10, "7"),
                                                st(4, "m7"), st(9, "7alt"), st(2, "m7"), st(7, "7")};
    const QVector<ProgressionStep> minorA = {st(0, "m7", 2), st(5, "m7", 2), st(10, "7"), st(3, "maj7"),
                                             st(2, "m7b5"), st(7, "7alt")};
    const QVector<ProgressionStep> minorB = {st(8, "maj7", 2), st(2, "m7b5"), st(7, "7alt"),
                                             st(0, "m7", 2), st(2, "m7b5"), st(7, "7alt")};

    return {
        {"Major ii–V–I", "iim7 – V7 – Imaj7", {st(2, "m7"), st(7, "7"), st(0, "maj7", 2)}},
        {"Minor ii–V–i", "iiø – V7alt – im6", {st(2, "m7b5"), st(7, "7alt"), st(0, "m6", 2)}},
        {"Short ii–V–I", "iim7 V7 (½ bar each) – Imaj7", {st(2, "m7", .5), st(7, "7", .5), st(0, "maj7")}},
        {"Turnaround I–vi–ii–V", "Imaj7 – vim7 – iim7 – V7", {st(0, "maj7"), st(9, "m7"), st(2, "m7"), st(7, "7")}},
        {"iii–vi–ii–V–I", "iiim7 – vim7 – iim7 – V7 – Imaj7",
         {st(4, "m7"), st(9, "m7"), st(2, "m7"), st(7, "7"), st(0, "maj7", 2)}},
        {"Tritone sub ii–♭II–I", "iim7 – ♭II7 – Imaj7", {st(2, "m7"), st(1, "7"), st(0, "maj7", 2)}},
        {"Backdoor ii–V", "ivm7 – ♭VII7 – Imaj7", {st(5, "m7"), st(10, "7"), st(0, "maj7", 2)}},
        {"Cycle of 4ths (minor key)", "iim7 – V7 – Imaj7 – IVmaj7 – viiø – III7alt – vim6",
         {st(2, "m7"), st(7, "7"), st(0, "maj7"), st(5, "maj7"), st(11, "m7b5"), st(4, "7alt"), st(9, "m6", 2)}},
        {"12-bar blues (basic)", "I7 ×4 – IV7 ×2 – I7 ×2 – V7 – IV7 – I7 – V7",
         {st(0, "7", 4), st(5, "7", 2), st(0, "7", 2), st(7, "7"), st(5, "7"), st(0, "7"), st(7, "7")}},
        {"12-bar jazz blues", "I7 IV7 I7 vm7–I7 | IV7 ♯iv° I7 VI7 | iim7 V7 I7–VI7 ii–V",
         {st(0, "7"), st(5, "7"), st(0, "7"), st(7, "m7", .5), st(0, "7", .5),
          st(5, "7"), st(6, "dim7"), st(0, "7"), st(9, "7alt"),
          st(2, "m7"), st(7, "7"), st(0, "7", .5), st(9, "7alt", .5), st(2, "m7", .5), st(7, "7", .5)}},
        {"Minor blues", "im7 ×4 – ivm7 ×2 – im7 ×2 – ♭VI7 – V7alt – im7 ×2",
         {st(0, "m7", 4), st(5, "m7", 2), st(0, "m7", 2), st(8, "7"), st(7, "7alt"), st(0, "m7", 2)}},
        {"Rhythm changes (A section)", "I vi ii V | iii vi ii V | I I7 IV iv | iii VI ii V",
         {st(0, "maj7", .5), st(9, "m7", .5), st(2, "m7", .5), st(7, "7", .5),
          st(4, "m7", .5), st(9, "7", .5), st(2, "m7", .5), st(7, "7", .5),
          st(0, "maj7", .5), st(0, "7", .5), st(5, "maj7", .5), st(5, "m6", .5),
          st(4, "m7", .5), st(9, "7", .5), st(2, "m7", .5), st(7, "7", .5)}},
        {"Coltrane changes", "iim7 ♭III7 | ♭VImaj7 VII7 | IIImaj7 V7 | Imaj7",
         {st(2, "m7", .5), st(3, "7", .5), st(8, "maj7", .5), st(11, "7", .5),
          st(4, "maj7", .5), st(7, "7", .5), st(0, "maj7")}},
        {"Dorian vamp", "im7 – IV7", {st(0, "m7"), st(5, "7")}},
        {"Pop I–V–vi–IV", "I – V – vi – IV", {st(0, "maj"), st(7, "maj"), st(9, "min"), st(5, "maj")}},
        {"Andalusian cadence", "i – ♭VII – ♭VI – V7", {st(0, "min"), st(10, "maj"), st(8, "maj"), st(7, "7b9")}},
        {"Modal: Lydian / Mixolydian", "Imaj7♯11 ×2 – ♭VII7sus4 ×2",
         {st(0, "maj7#11", 2), st(10, "7sus4", 2)}},
        {"Form: Rhythm changes (AABA, 32 bars)", "A: I VI7 ii V … | B: III7 VI7 II7 V7 (2 bars each)",
         form({{"A", rhythmA}, {"A", rhythmA}, {"B", rhythmB}, {"A", rhythmA}})},
        {"Form: 32-bar AABA standard", "A: I vi ii V iii VI ii V | B: IV iv ♭VII iii VI ii V",
         form({{"A", standardA}, {"A", standardA}, {"B", standardB}, {"A", standardA}})},
        {"Form: 16-bar minor (AB)", "A: i iv ♭VII ♭III iiø V | B: ♭VI iiø V i iiø V",
         form({{"A", minorA}, {"B", minorB}})},
    };
}

} // namespace

const QVector<ProgressionTemplate>& progressionTemplates()
{
    static const QVector<ProgressionTemplate> t = build();
    return t;
}

ParseResult parseProgression(const QString& text)
{
    ParseResult result;
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        result.error = "Progression is empty";
        return result;
    }

    // "A:" style tokens mark the start of a section and apply to the next chord.
    QString pendingSection;
    auto parseTokens = [&](const QString& segment, double barLength, QVector<ProgressionStep>& out) -> bool {
        const QStringList tokens = segment.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
        QVector<ProgressionStep> chords;
        for (const QString& tok : tokens) {
            if (tok.endsWith(':') && tok.size() > 1) {
                pendingSection = tok.chopped(1);
                continue;
            }
            auto chord = theory::parseChord(tok);
            if (!chord) {
                result.error = QString("Unrecognised chord: \"%1\"").arg(tok);
                return false;
            }
            ProgressionStep step{chord->root, chord->quality, 1.0, {}};
            step.section = pendingSection;
            pendingSection.clear();
            chords.push_back(step);
        }
        for (auto& c : chords)
            c.bars = barLength / chords.size();
        out += chords;
        return true;
    };

    if (!trimmed.contains('|')) {
        // Every chord is one bar.
        const QStringList tokens = trimmed.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
        for (const QString& tok : tokens)
            if (!parseTokens(tok, 1.0, result.steps))
                return result;
    } else {
        QVector<ProgressionStep> lastBar;
        for (const QString& rawBar : trimmed.split('|')) {
            QString bar = rawBar.trimmed();
            if (bar.isEmpty())
                continue;
            // A section marker may precede "%": "B: %".
            QStringList parts = bar.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (parts.last() == "%") {
                for (int i = 0; i + 1 < parts.size(); ++i)
                    if (parts[i].endsWith(':') && parts[i].size() > 1)
                        pendingSection = parts[i].chopped(1);
                if (lastBar.isEmpty()) {
                    result.error = "\"%\" has no previous bar to repeat";
                    return result;
                }
                QVector<ProgressionStep> repeat = lastBar;
                for (auto& s : repeat)
                    s.section.clear();
                repeat.first().section = pendingSection;
                pendingSection.clear();
                result.steps += repeat;
                continue;
            }
            QVector<ProgressionStep> barSteps;
            if (!parseTokens(bar, 1.0, barSteps))
                return result;
            if (!barSteps.isEmpty()) {
                result.steps += barSteps;
                lastBar = barSteps;
            }
        }
    }
    if (result.steps.isEmpty() && result.error.isEmpty())
        result.error = "Progression is empty";
    return result;
}

QString romanNumeral(int offset, int quality)
{
    static const char* numerals[] = {"I", "♭II", "II", "♭III", "III", "IV", "♯IV", "V", "♭VI", "VI", "♭VII", "VII"};
    const auto& q = theory::qualities();
    const QString id = (quality >= 0 && quality < q.size()) ? q[quality].id : QString();

    // Minor-family chords use lower case; the "m" is then implied by the case.
    static const QHash<QString, QString> minorSuffix = {
        {"m7", "7"}, {"m7b5", "ø7"}, {"min", ""}, {"dim", "°"}, {"dim7", "°7"},
        {"m6", "6"}, {"mMaj7", "(maj7)"}, {"m9", "9"},
    };
    QString numeral = QString::fromUtf8(numerals[theory::mod12(offset)]);
    auto it = minorSuffix.find(id);
    if (it != minorSuffix.end())
        return numeral.toLower() + it.value();
    return numeral + (quality >= 0 && quality < q.size() ? q[quality].symbol : QString());
}

namespace {

// Guide tones are the 3rd and 7th (the 4th stands in for the 3rd on sus chords). Triads fall back to the 5th/6th.
QVector<int> guideIndices(const theory::QualityInfo& q)
{
    QVector<int> idx;
    for (int i = 0; i < q.degreeLabels.size(); ++i)
        if (theory::isGuideToneLabel(q.degreeLabels[i]))
            idx.push_back(i);
    if (idx.size() < 2) {
        for (int i = 1; i < q.degreeLabels.size(); ++i)
            if (!idx.contains(i) && q.degreeLabels[i] != "1")
                idx.push_back(i);
    }
    return idx;
}

constexpr int kGuideLow = 57;  // A3
constexpr int kGuideHigh = 76; // E5

} // namespace

GuideTone nearestGuideTone(const theory::Chord& chord, int reference)
{
    const auto& q = theory::qualities()[chord.quality];
    GuideTone best;
    int bestDistance = 1000;
    for (int i : guideIndices(q)) {
        const int pc = theory::mod12(chord.root + q.intervals[i]);
        for (int m = kGuideLow; m <= kGuideHigh; ++m) {
            if (theory::mod12(m) != pc)
                continue;
            const int d = std::abs(m - reference);
            if (d < bestDistance) {
                bestDistance = d;
                best = {m, i};
            }
        }
    }
    return best;
}

QVector<GuideTone> guideToneLine(const QVector<theory::Chord>& chords, int startMidi)
{
    QVector<GuideTone> line;
    int ref = startMidi;
    for (const auto& c : chords) {
        GuideTone g = nearestGuideTone(c, ref);
        line.push_back(g);
        ref = g.midi;
    }
    return line;
}

QVector<theory::Chord> progressionChords(const QVector<ProgressionStep>& steps, int keyRoot)
{
    QVector<theory::Chord> out;
    out.reserve(steps.size());
    for (const auto& s : steps)
        out.push_back({theory::mod12(keyRoot + s.offset), s.quality});
    return out;
}
