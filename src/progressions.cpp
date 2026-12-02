#include "progressions.h"

#include <QHash>
#include <QRegularExpression>

namespace {

ProgressionStep st(int offset, const char* quality, double bars = 1.0)
{
    int q = theory::qualityIndex(QString::fromLatin1(quality));
    Q_ASSERT(q >= 0);
    return {offset, q, bars};
}

QVector<ProgressionTemplate> build()
{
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

    auto parseTokens = [&](const QString& segment, double barLength, QVector<ProgressionStep>& out) -> bool {
        const QStringList tokens = segment.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
        if (tokens.isEmpty())
            return true;
        for (const QString& tok : tokens) {
            auto chord = theory::parseChord(tok);
            if (!chord) {
                result.error = QString("Unrecognised chord: \"%1\"").arg(tok);
                return false;
            }
            out.push_back({chord->root, chord->quality, barLength / tokens.size()});
        }
        return true;
    };

    if (!trimmed.contains('|')) {
        const QStringList tokens = trimmed.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
        for (const QString& tok : tokens) {
            if (!parseTokens(tok, 1.0, result.steps))
                return result;
        }
        return result;
    }

    QVector<ProgressionStep> lastBar;
    for (const QString& rawBar : trimmed.split('|')) {
        const QString bar = rawBar.trimmed();
        if (bar.isEmpty())
            continue;
        if (bar == "%") {
            if (lastBar.isEmpty()) {
                result.error = "\"%\" has no previous bar to repeat";
                return result;
            }
            result.steps += lastBar;
            continue;
        }
        QVector<ProgressionStep> barSteps;
        if (!parseTokens(bar, 1.0, barSteps))
            return result;
        result.steps += barSteps;
        lastBar = barSteps;
    }
    if (result.steps.isEmpty())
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
