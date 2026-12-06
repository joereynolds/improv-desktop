#include "theory.h"

#include <QHash>

namespace theory {

QString noteName(int pc, bool preferSharps)
{
    static const char* flats[] = {"C", "D♭", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"};
    static const char* sharps[] = {"C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"};
    return QString::fromUtf8((preferSharps ? sharps : flats)[mod12(pc)]);
}

namespace {

const ScaleInfo kIonian{"Ionian (major)", {0, 2, 4, 5, 7, 9, 11}};
const ScaleInfo kLydian{"Lydian", {0, 2, 4, 6, 7, 9, 11}};
const ScaleInfo kDorian{"Dorian", {0, 2, 3, 5, 7, 9, 10}};
const ScaleInfo kAeolian{"Aeolian (natural minor)", {0, 2, 3, 5, 7, 8, 10}};
const ScaleInfo kMixolydian{"Mixolydian", {0, 2, 4, 5, 7, 9, 10}};
const ScaleInfo kBebopDom{"Bebop dominant", {0, 2, 4, 5, 7, 9, 10, 11}};
const ScaleInfo kLocrianNat2{"Locrian ♮2", {0, 2, 3, 5, 6, 8, 10}};
const ScaleInfo kLocrian{"Locrian", {0, 1, 3, 5, 6, 8, 10}};
const ScaleInfo kDimWH{"Diminished (whole–half)", {0, 2, 3, 5, 6, 8, 9, 11}};
const ScaleInfo kDimHW{"Diminished (half–whole)", {0, 1, 3, 4, 6, 7, 9, 10}};
const ScaleInfo kMajPent{"Major pentatonic", {0, 2, 4, 7, 9}};
const ScaleInfo kMinPent{"Minor pentatonic", {0, 3, 5, 7, 10}};
const ScaleInfo kMelMinor{"Melodic minor", {0, 2, 3, 5, 7, 9, 11}};
const ScaleInfo kHarmMinor{"Harmonic minor", {0, 2, 3, 5, 7, 8, 11}};
const ScaleInfo kAltered{"Altered (super-Locrian)", {0, 1, 3, 4, 6, 8, 10}};
const ScaleInfo kPhrygian{"Phrygian", {0, 1, 3, 5, 7, 8, 10}};
const ScaleInfo kPhrygDom{"Phrygian dominant", {0, 1, 4, 5, 7, 8, 10}};
const ScaleInfo kLydDom{"Lydian dominant", {0, 2, 4, 6, 7, 9, 10}};
const ScaleInfo kWholeTone{"Whole tone", {0, 2, 4, 6, 8, 10}};
const ScaleInfo kBlues{"Blues", {0, 3, 5, 6, 7, 10}};

QVector<QualityInfo> buildQualities()
{
    return {
        {"maj7", "maj7", "Major 7", {0, 4, 7, 11}, {"1", "3", "5", "7"}, {kIonian, kLydian, kMajPent}},
        {"m7", "m7", "Minor 7", {0, 3, 7, 10}, {"1", "♭3", "5", "♭7"}, {kDorian, kAeolian, kMinPent}},
        {"7", "7", "Dominant 7", {0, 4, 7, 10}, {"1", "3", "5", "♭7"}, {kMixolydian, kBebopDom, kBlues}},
        {"m7b5", "m7♭5", "Half-diminished", {0, 3, 6, 10}, {"1", "♭3", "♭5", "♭7"}, {kLocrianNat2, kLocrian}},
        {"dim7", "°7", "Diminished 7", {0, 3, 6, 9}, {"1", "♭3", "♭5", "°7"}, {kDimWH}},
        {"6", "6", "Major 6", {0, 4, 7, 9}, {"1", "3", "5", "6"}, {kMajPent, kIonian}},
        {"m6", "m6", "Minor 6", {0, 3, 7, 9}, {"1", "♭3", "5", "6"}, {kMelMinor, kDorian}},
        {"mMaj7", "m(maj7)", "Minor-major 7", {0, 3, 7, 11}, {"1", "♭3", "5", "7"}, {kMelMinor, kHarmMinor}},
        {"7alt", "7alt", "Altered dominant", {0, 4, 10, 15, 20}, {"1", "3", "♭7", "♯9", "♭13"}, {kAltered}},
        {"7b9", "7♭9", "Dominant 7♭9", {0, 4, 7, 10, 13}, {"1", "3", "5", "♭7", "♭9"}, {kDimHW, kPhrygDom}},
        {"7#11", "7♯11", "Lydian dominant", {0, 4, 10, 14, 18}, {"1", "3", "♭7", "9", "♯11"}, {kLydDom}},
        {"7sus4", "7sus4", "Dominant 7 sus4", {0, 5, 7, 10}, {"1", "4", "5", "♭7"}, {kMixolydian, kDorian}},
        {"maj7#11", "maj7♯11", "Lydian major 7", {0, 4, 7, 11, 18}, {"1", "3", "5", "7", "♯11"}, {kLydian}},
        {"maj", "", "Major triad", {0, 4, 7}, {"1", "3", "5"}, {kIonian, kMajPent}},
        {"min", "m", "Minor triad", {0, 3, 7}, {"1", "♭3", "5"}, {kAeolian, kDorian, kMinPent}},
        {"aug", "+", "Augmented triad", {0, 4, 8}, {"1", "3", "♯5"}, {kWholeTone}},
        {"dim", "°", "Diminished triad", {0, 3, 6}, {"1", "♭3", "♭5"}, {kDimWH, kLocrian}},
        {"m9", "m9", "Minor 9", {0, 3, 7, 10, 14}, {"1", "♭3", "5", "♭7", "9"}, {kDorian}},
        {"maj9", "maj9", "Major 9", {0, 4, 7, 11, 14}, {"1", "3", "5", "7", "9"}, {kIonian, kLydian}},
        {"9", "9", "Dominant 9", {0, 4, 7, 10, 14}, {"1", "3", "5", "♭7", "9"}, {kMixolydian, kBebopDom}},
        // The modal-jazz Phrygian chord: a sus4 with the ♭9, so the ♭2 is in the harmony without a 3rd to clash with it.
        {"7sus4b9", "7sus♭9", "Sus ♭9 (Phrygian)", {0, 5, 7, 10, 13}, {"1", "4", "5", "♭7", "♭9"}, {kPhrygian, kPhrygDom}},
        // Phrygian with its minor 3rd: darker than sus♭9, the ♭9 rubbing against the ♭3.
        {"m7b9", "m7♭9", "Minor 7♭9 (Phrygian)", {0, 3, 7, 10, 13}, {"1", "♭3", "5", "♭7", "♭9"}, {kPhrygian}},
    };
}

// Suffix aliases. Matched exactly first, then case-insensitively (except entries whose case matters).
const QHash<QString, QString>& suffixAliases()
{
    static const QHash<QString, QString> aliases = {
        {"maj7", "maj7"}, {"M7", "maj7"}, {"ma7", "maj7"}, {"Δ7", "maj7"}, {"Δ", "maj7"}, {"^7", "maj7"},
        {"m7", "m7"}, {"min7", "m7"}, {"mi7", "m7"},
        {"7", "7"}, {"dom7", "7"}, {"dom", "7"},
        {"m7b5", "m7b5"}, {"ø", "m7b5"}, {"ø7", "m7b5"}, {"min7b5", "m7b5"}, {"h7", "m7b5"},
        {"dim7", "dim7"}, {"°7", "dim7"}, {"o7", "dim7"},
        {"6", "6"}, {"maj6", "6"}, {"M6", "6"},
        {"m6", "m6"}, {"min6", "m6"},
        {"mmaj7", "mMaj7"}, {"mMaj7", "mMaj7"}, {"m(maj7)", "mMaj7"}, {"mM7", "mMaj7"}, {"minmaj7", "mMaj7"},
        {"m^7", "mMaj7"}, {"mΔ7", "mMaj7"}, {"mΔ", "mMaj7"},
        {"7alt", "7alt"}, {"alt", "7alt"}, {"7#9", "7alt"}, {"7b13", "7alt"}, {"7#5", "7alt"}, {"7b9#9", "7alt"},
        {"7b9", "7b9"},
        {"7#11", "7#11"}, {"9#11", "7#11"},
        {"7sus4", "7sus4"}, {"7sus", "7sus4"}, {"sus", "7sus4"}, {"sus4", "7sus4"}, {"9sus4", "7sus4"}, {"9sus", "7sus4"},
        {"maj7#11", "maj7#11"}, {"M7#11", "maj7#11"}, {"Δ#11", "maj7#11"},
        {"", "maj"}, {"maj", "maj"}, {"M", "maj"},
        {"m", "min"}, {"min", "min"}, {"mi", "min"},
        {"+", "aug"}, {"aug", "aug"},
        {"dim", "dim"}, {"°", "dim"}, {"o", "dim"},
        {"m9", "m9"}, {"min9", "m9"},
        {"maj9", "maj9"}, {"M9", "maj9"}, {"Δ9", "maj9"},
        {"9", "9"},
        {"7sus4b9", "7sus4b9"}, {"7susb9", "7sus4b9"}, {"sus4b9", "7sus4b9"}, {"susb9", "7sus4b9"}, {"7sus4(b9)", "7sus4b9"},
        {"phryg", "7sus4b9"},
        {"m7b9", "m7b9"}, {"min7b9", "m7b9"}, {"mi7b9", "m7b9"}, {"m7(b9)", "m7b9"},
    };
    return aliases;
}

} // namespace

const QVector<QualityInfo>& qualities()
{
    static const QVector<QualityInfo> q = buildQualities();
    return q;
}

int qualityIndex(const QString& id)
{
    const auto& q = qualities();
    for (int i = 0; i < q.size(); ++i)
        if (q[i].id == id)
            return i;
    return -1;
}

QString chordName(const Chord& chord, int transpose, bool preferSharps)
{
    const auto& q = qualities();
    QString suffix = (chord.quality >= 0 && chord.quality < q.size()) ? q[chord.quality].symbol : QString();
    return noteName(chord.root + transpose, preferSharps) + suffix;
}

std::optional<Chord> parseChord(const QString& input)
{
    QString s = input.trimmed();
    s.replace(QString::fromUtf8("♭"), "b").replace(QString::fromUtf8("♯"), "#");
    int slash = s.indexOf('/');
    if (slash > 0)
        s = s.left(slash);
    if (s.isEmpty())
        return std::nullopt;

    static const int letterPc[] = {9, 11, 0, 2, 4, 5, 7}; // A..G
    QChar letter = s[0].toUpper();
    if (letter < 'A' || letter > 'G')
        return std::nullopt;
    int root = letterPc[letter.unicode() - 'A'];
    int i = 1;
    while (i < s.size() && (s[i] == 'b' || s[i] == '#')) {
        // "Cb" is C-flat, but "Cb5"-style suffixes don't exist, so any b/# right after the letter is an accidental.
        root += (s[i] == '#') ? 1 : -1;
        ++i;
    }
    QString suffix = s.mid(i);
    // "-" as minor: C-7, C-, C-maj7. Don't touch a "-" later in the suffix.
    if (suffix.startsWith('-'))
        suffix = "m" + suffix.mid(1);
    suffix.remove('(').remove(')');
    if (suffix == "mmaj7" || suffix == "mMaj7")
        suffix = "mMaj7";

    const auto& aliases = suffixAliases();
    QString id;
    auto it = aliases.find(suffix);
    if (it != aliases.end()) {
        id = it.value();
    } else {
        const QString lower = suffix.toLower();
        for (auto a = aliases.begin(); a != aliases.end(); ++a) {
            // Case-sensitive single-letter keys ("M", "M7", "M6", "M9") must not swallow minor chords.
            if (a.key().startsWith('M'))
                continue;
            if (a.key().toLower() == lower) {
                id = a.value();
                break;
            }
        }
    }
    if (id.isEmpty())
        return std::nullopt;
    int qi = qualityIndex(id);
    if (qi < 0)
        return std::nullopt;
    return Chord{mod12(root), qi};
}

QVector<int> chordPitchClasses(const Chord& chord)
{
    QVector<int> pcs;
    for (int iv : qualities()[chord.quality].intervals)
        pcs.push_back(mod12(chord.root + iv));
    return pcs;
}

} // namespace theory

namespace theory {

QString spellChordTone(int rootPc, int interval, const QString& degreeLabel, bool preferSharps)
{
    QString digits;
    for (QChar c : degreeLabel)
        if (c.isDigit())
            digits += c;
    bool ok = false;
    const int degree = digits.toInt(&ok);
    const QString rootName = noteName(rootPc, preferSharps);
    if (!ok || degree < 1 || rootName.isEmpty())
        return noteName(rootPc + interval, preferSharps);

    static const QString letters = "CDEFGAB";
    static const int naturalPc[] = {0, 2, 4, 5, 7, 9, 11};
    const int rootLetter = letters.indexOf(rootName[0]);
    const int letter = (rootLetter + degree - 1) % 7;
    const int target = mod12(rootPc + interval);
    int diff = mod12(target - naturalPc[letter]);
    if (diff > 6)
        diff -= 12;
    if (diff < -2 || diff > 2)
        return noteName(target, preferSharps);
    static const char* acc[] = {"𝄫", "♭", "", "♯", "𝄪"};
    return QString(letters[letter]) + QString::fromUtf8(acc[diff + 2]);
}

} // namespace theory

namespace theory {

bool isGuideToneLabel(const QString& label)
{
    static const QStringList guides = {"3", "♭3", "7", "♭7", "°7", "4"};
    return guides.contains(label);
}

} // namespace theory
