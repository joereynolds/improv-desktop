#include "scales.h"

#include <algorithm>
#include <cmath>

#include "generator.h"
#include "theory.h"

namespace scales {

const QVector<Scale>& all()
{
    static const QVector<Scale> list = {
        {"major", "Major (Ionian)", {0, 2, 4, 5, 7, 9, 11}, {"1", "2", "3", "4", "5", "6", "7"}, "maj7",
         "The home scale: major 7th chords, and the I chord of a ii–V–I."},
        {"dorian", "Dorian", {0, 2, 3, 5, 7, 9, 10}, {"1", "2", "♭3", "4", "5", "6", "♭7"}, "m6",
         "Minor with a bright 6th: the ii chord, and modal tunes like So What and Impressions."},
        {"phrygian", "Phrygian", {0, 1, 3, 5, 7, 8, 10}, {"1", "♭2", "♭3", "4", "5", "♭6", "♭7"}, "m7b9",
         "Dark minor with a ♭2: Spanish and flamenco colour, the ♭2 right against the root."},
        {"lydian", "Lydian", {0, 2, 4, 6, 7, 9, 11}, {"1", "2", "3", "♯4", "5", "6", "7"}, "maj7#11",
         "Major with a ♯4: the floating sound of maj7♯11 chords."},
        {"mixolydian", "Mixolydian", {0, 2, 4, 5, 7, 9, 10}, {"1", "2", "3", "4", "5", "6", "♭7"}, "7",
         "The dominant scale: V chords, blues and funk vamps."},
        {"aeolian", "Natural minor (Aeolian)", {0, 2, 3, 5, 7, 8, 10}, {"1", "2", "♭3", "4", "5", "♭6", "♭7"}, "m7",
         "Plain minor, with a ♭6: minor keys and the vi chord."},
        {"locrian", "Locrian", {0, 1, 3, 5, 6, 8, 10}, {"1", "♭2", "♭3", "4", "♭5", "♭6", "♭7"}, "m7b5",
         "For half-diminished chords: the ii of a minor ii–V–i."},
        {"melodic-minor", "Melodic minor", {0, 2, 3, 5, 7, 9, 11}, {"1", "2", "♭3", "4", "5", "6", "7"}, "mMaj7",
         "Jazz minor: minor-major chords, and the parent of the altered and Lydian dominant scales."},
        {"harmonic-minor", "Harmonic minor", {0, 2, 3, 5, 7, 8, 11}, {"1", "2", "♭3", "4", "5", "♭6", "7"}, "mMaj7",
         "Minor with a raised 7th: the leading tone of minor keys."},
        {"lydian-dominant", "Lydian dominant", {0, 2, 4, 6, 7, 9, 10}, {"1", "2", "3", "♯4", "5", "6", "♭7"}, "7#11",
         "Dominant with a ♯11: tritone subs and 7♯11 chords."},
        {"altered", "Altered (super-Locrian)", {0, 1, 3, 4, 6, 8, 10}, {"1", "♭2", "♯2", "3", "♯4", "♭6", "♭7"}, "7alt",
         "Every tension altered: the V7alt that pulls hard to a minor or major I."},
        {"locrian-2", "Locrian ♮2", {0, 2, 3, 5, 6, 8, 10}, {"1", "2", "♭3", "4", "♭5", "♭6", "♭7"}, "m7b5",
         "A smoother half-diminished sound, with a natural 9th."},
        {"phrygian-dominant", "Phrygian dominant", {0, 1, 4, 5, 7, 8, 10}, {"1", "♭2", "3", "4", "5", "♭6", "♭7"}, "7b9",
         "The V7♭9 of a minor key (harmonic minor from the 5th)."},
        {"half-whole", "Diminished (half–whole)", {0, 1, 3, 4, 6, 7, 9, 10}, {"1", "♭2", "♯2", "3", "♯4", "5", "6", "♭7"}, "7b9",
         "Symmetrical: for 7♭9 chords. Repeats every minor 3rd."},
        {"whole-half", "Diminished (whole–half)", {0, 2, 3, 5, 6, 8, 9, 11}, {"1", "2", "♭3", "4", "♭5", "♯5", "6", "7"}, "dim7",
         "Symmetrical: for diminished 7th chords."},
        {"whole-tone", "Whole tone", {0, 2, 4, 6, 8, 10}, {"1", "2", "3", "♯4", "♯5", "♭7"}, "aug",
         "All whole steps: augmented and 7♯5 chords, dreamy and unresolved."},
        {"major-pentatonic", "Major pentatonic", {0, 2, 4, 7, 9}, {"1", "2", "3", "5", "6"}, "6",
         "Five notes, no clashes: major and 6 chords."},
        {"minor-pentatonic", "Minor pentatonic", {0, 3, 5, 7, 10}, {"1", "♭3", "4", "5", "♭7"}, "m7",
         "Five notes: minor chords, blues and rock."},
        {"blues", "Blues", {0, 3, 5, 6, 7, 10}, {"1", "♭3", "4", "♭5", "5", "♭7"}, "7",
         "Minor pentatonic plus the ♭5 blue note."},
        {"bebop-dominant", "Bebop dominant", {0, 2, 4, 5, 7, 9, 10, 11}, {"1", "2", "3", "4", "5", "6", "♭7", "7"}, "7",
         "Mixolydian plus a passing major 7th, so chord tones land on the beat in eighth notes."},
    };
    return list;
}

int indexOf(const QString& id)
{
    const auto& list = all();
    for (int i = 0; i < list.size(); ++i)
        if (list[i].id == id)
            return i;
    return -1;
}

const QVector<Pattern>& patterns()
{
    static const QVector<Pattern> list = {
        {"up-down", "Up and down", "Root to octave and back."},
        {"thirds", "In 3rds", "1‑3, 2‑4, 3‑5 … up, then back down the same way."},
        {"fours", "Groups of 4", "1‑2‑3‑4, 2‑3‑4‑5 … up, then 8‑7‑6‑5, 7‑6‑5‑4 … down."},
        {"1235", "1‑2‑3‑5 cells", "The Coltrane cell from every step, up and back."},
        {"triads", "Triads", "Up the scale in 3‑note chords: 1‑3‑5, 2‑4‑6 …"},
        {"sevenths", "7th arpeggios", "Up the scale in 4‑note chords: 1‑3‑5‑7, 2‑4‑6‑8 …"},
    };
    return list;
}

int patternIndex(const QString& id)
{
    const auto& list = patterns();
    for (int i = 0; i < list.size(); ++i)
        if (list[i].id == id)
            return i;
    return -1;
}

QVector<int> patternSteps(int pattern, int n)
{
    QVector<int> out;
    if (n < 2)
        return {0};
    const QString id = patterns().value(std::clamp(pattern, 0, int(patterns().size()) - 1)).id;
    if (id == "up-down") {
        for (int i = 0; i <= n; ++i)
            out << i;
        for (int i = n - 1; i >= 0; --i)
            out << i;
    } else if (id == "thirds") {
        for (int i = 0; i < n; ++i)
            out << i << i + 2;
        for (int i = n; i >= 2; --i)
            out << i << i - 2;
    } else if (id == "fours") {
        for (int i = 0; i + 3 <= n; ++i)
            out << i << i + 1 << i + 2 << i + 3;
        for (int i = n; i - 3 >= 0; --i)
            out << i << i - 1 << i - 2 << i - 3;
    } else if (id == "1235") {
        for (int i = 0; i < n; ++i)
            out << i << i + 1 << i + 2 << i + 4;
        for (int i = n; i - 4 >= 0; --i)
            out << i << i - 1 << i - 2 << i - 4;
        out << 0;
    } else if (id == "triads") {
        for (int i = 0; i < n; ++i)
            out << i << i + 2 << i + 4;
        out << n;
    } else { // sevenths
        for (int i = 0; i < n; ++i)
            out << i << i + 2 << i + 4 << i + 6;
        out << n;
    }
    return out;
}

QString rhythmName(int notesPerBeat)
{
    switch (notesPerBeat) {
    case 1: return "quarter notes";
    case 3: return "triplets";
    case 4: return "sixteenths";
    default: return "eighth notes";
    }
}

namespace {

int accidentals(const QString& name)
{
    int n = 0;
    for (QChar c : name)
        n += c == QChar(0x266D) || c == QChar(0x266F); // ♭ ♯
    n += 2 * name.count(QString::fromUtf8("𝄫")) + 2 * name.count(QString::fromUtf8("𝄪"));
    return n;
}

QVector<Note> spellWith(const Scale& s, int writtenRoot, bool sharps)
{
    QVector<Note> out;
    for (int i = 0; i < s.intervals.size(); ++i)
        out.push_back({theory::spellChordTone(writtenRoot, s.intervals[i], s.degrees[i], sharps), s.degrees[i],
                       60 + theory::mod12(writtenRoot) + s.intervals[i]});
    return out;
}

int score(const QVector<Note>& notes)
{
    int n = 0;
    for (const Note& note : notes)
        n += accidentals(note.name);
    return n;
}

bool useSharps(const Scale& s, int writtenRoot, bool preferSharps)
{
    const int a = score(spellWith(s, writtenRoot, preferSharps));
    const int b = score(spellWith(s, writtenRoot, !preferSharps));
    return b < a ? !preferSharps : preferSharps;
}

} // namespace

QVector<Note> spell(const Scale& s, int root, int transpose, bool preferSharps)
{
    const int written = theory::mod12(root + transpose);
    return spellWith(s, written, useSharps(s, written, preferSharps));
}

QString rootName(const Scale& s, int root, int transpose, bool preferSharps)
{
    const int written = theory::mod12(root + transpose);
    return theory::noteName(written, useSharps(s, written, preferSharps));
}

int passBars(int noteCount, int notesPerBar)
{
    notesPerBar = std::max(1, notesPerBar);
    return std::max(1, (noteCount + notesPerBar - 1) / notesPerBar);
}

QVector<Note> pass(const Scale& s, int pattern, int root, int notesPerBar, int transpose, bool preferSharps)
{
    const QVector<Note> one = spell(s, root, transpose, preferSharps);
    const int n = int(one.size());
    QVector<Note> out;
    for (int step : patternSteps(pattern, n)) {
        const int octave = step >= 0 ? step / n : -((-step + n - 1) / n);
        Note note = one[step - octave * n];
        note.midi += 12 * octave;
        out << note;
    }
    const int total = passBars(int(out.size()), notesPerBar) * std::max(1, notesPerBar);
    while (out.size() < total)
        out << Note{};
    return out;
}

bool active(const PracticeSettings& p)
{
    return p.scale >= 0 && p.scale < all().size() && (p.mode == Mode::FixedChord || p.mode == Mode::CycledChord);
}

void sync(PracticeSettings& p, int beatsPerBar)
{
    if (!active(p))
        return;
    const Scale& s = all()[p.scale];
    p.quality = std::max(0, theory::qualityIndex(s.quality));
    p.scaleNotesPerBeat = std::clamp(p.scaleNotesPerBeat, 1, 4);
    p.scalePattern = std::clamp(p.scalePattern, 0, int(patterns().size()) - 1);
    const int notes = int(patternSteps(p.scalePattern, int(s.intervals.size())).size());
    p.scaleApplyBars = std::clamp(p.scaleApplyBars, 0, 16);
    p.barsPerChord = passBars(notes, std::max(1, beatsPerBar) * p.scaleNotesPerBeat) + p.scaleApplyBars;
    p.drone = true;
}

} // namespace scales
