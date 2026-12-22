#include "melody.h"

#include <QRegularExpression>
#include <QStringList>
#include <cmath>

#include "theory.h"

namespace melody {

namespace {

const int kNatural[7] = {0, 2, 4, 5, 7, 9, 11}; // C D E F G A B

int letterIndex(QChar c) { return QString("CDEFGAB").indexOf(c.toUpper()); }

} // namespace

QString parse(const QString& text, int keyRoot, int keyLetter, double barQuarters, QVector<Bar>& out)
{
    // Pitch: letter, accidental, octave (C4 is middle C). Rest: r. Then the value (w h q e s), dots,
    // 3 for a triplet (5, 6 or 7 for those tuplets), and ~ to tie into the next note.
    static const QRegularExpression token("^(?:([A-G])(##|bb|#|b|♯|♭|𝄪|𝄫)?(\\d)|(r))([whqes])(\\.{0,2})([3567]?)(~?)$");
    QString body = text.trimmed();
    if (!body.endsWith('|'))
        body += '|';
    const QStringList bars = body.split('|');
    for (int b = 0; b + 1 < bars.size(); ++b) {
        const QString barText = bars[b].trimmed();
        if (barText.isEmpty())
            return QString("bar %1 of the melody line is empty").arg(b + 1);
        Bar bar;
        double pos = 0;
        for (const QString& t : barText.split(' ', Qt::SkipEmptyParts)) {
            const auto m = token.match(t);
            if (!m.hasMatch())
                return QString("melody note \"%1\" isn't like E4q, F#4e., Bb3h~ or rq").arg(t);
            Note n;
            const QChar v = m.captured(5)[0];
            n.value = v == 'w' ? 1 : v == 'h' ? 2 : v == 'q' ? 4 : v == 'e' ? 8 : 16;
            n.dots = int(m.captured(6).size());
            n.tuplet = m.captured(7).isEmpty() ? 0 : m.captured(7).toInt();
            n.triplet = n.tuplet != 0;
            n.tie = !m.captured(8).isEmpty();
            n.length = 4.0 / n.value * (n.dots == 2 ? 1.75 : n.dots == 1 ? 1.5 : 1.0) * (n.tuplet == 3 ? 2.0 / 3.0 : n.tuplet ? 4.0 / n.tuplet : 1.0);
            n.start = pos;
            n.rest = !m.captured(4).isEmpty();
            if (!n.rest) {
                const int letter = letterIndex(m.captured(1)[0]);
                const QString a = m.captured(2);
                const int acc = a == "#" || a == "♯" ? 1 : a == "##" || a == "𝄪" ? 2 : a == "b" || a == "♭" ? -1
                                : a == "bb" || a == "𝄫"                       ? -2
                                                                                : 0;
                const int octave = m.captured(3).toInt();
                const int midi = 12 * (octave + 1) + kNatural[letter] + acc;
                n.semis = midi - (60 + keyRoot);
                n.steps = (7 * octave + letter) - (7 * 4 + keyLetter);
            }
            pos += n.length;
            bar << n;
        }
        if (std::abs(pos - barQuarters) > 1e-6)
            return QString("bar %1 of the melody line has %2 quarter notes, not %3")
                .arg(b + 1)
                .arg(pos, 0, 'g', 4)
                .arg(barQuarters, 0, 'g', 4);
        out << bar;
    }
    return {};
}

QVector<Sounding> sounding(const QVector<Bar>& bars, double barQuarters)
{
    QVector<Sounding> out;
    bool tied = false;
    for (int b = 0; b < bars.size(); ++b)
        for (const Note& n : bars[b]) {
            if (n.rest) {
                tied = false;
                continue;
            }
            if (tied && !out.isEmpty() && out.last().semis == n.semis)
                out.last().length += n.length;
            else
                out << Sounding{b * barQuarters + n.start, n.length, n.semis};
            tied = n.tie;
        }
    return out;
}

int shiftTo(int songKey, int key)
{
    int d = theory::mod12(key - songKey);
    if (d > 6)
        d -= 12;
    return d;
}

Spelled spell(const Note& note, int songKey, int songKeyLetter, const QString& tonicName, int shift)
{
    Spelled s;
    s.midi = 60 + songKey + note.semis + shift;
    // Move the letter by as many letters as the tonic moved, in the same direction as the pitch.
    const int newLetter = std::max(0, letterIndex(tonicName.isEmpty() ? QChar('C') : tonicName[0]));
    // Of the letter moves that land on the new tonic's letter, the one nearest the pitch move.
    const int base = ((newLetter - songKeyLetter) % 7 + 7) % 7;
    const double want = shift * 7.0 / 12.0;
    int dSteps = base + 7 * int(std::floor((want - base) / 7.0));
    if (std::abs(dSteps + 7 - want) < std::abs(dSteps - want))
        dSteps += 7;
    const int abs = 7 * 4 + songKeyLetter + note.steps + dSteps;
    const int letter = ((abs % 7) + 7) % 7;
    const int octave = int(std::floor(abs / 7.0));
    const int natural = 12 * (octave + 1) + kNatural[letter];
    const int acc = s.midi - natural;
    if (acc < -2 || acc > 2) {
        s.name = theory::noteName(theory::mod12(s.midi), false);
        return s;
    }
    static const char* const accs[] = {"𝄫", "♭", "", "♯", "𝄪"};
    s.name = QString(QChar("CDEFGAB"[letter])) + QString::fromUtf8(accs[acc + 2]);
    return s;
}

} // namespace melody
