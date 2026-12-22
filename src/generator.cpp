#include "generator.h"

#include <QStringList>
#include <algorithm>
#include <cmath>

#include "songs.h"

using theory::Chord;

Generator::Generator(const PracticeSettings& settings, int beatsPerBar, quint32 seed)
    : s_(settings), beatsPerBar_(qMax(1, beatsPerBar)), rng_(seed)
{
    s_.barsPerChord = qMax(1, s_.barsPerChord);
    baseKey_ = s_.key;

    if (s_.mode == Mode::FixedProgression || s_.mode == Mode::CycledProgression) {
        const auto& templates = progressionTemplates();
        if (s_.progression == kSongProgression) {
            if (const Song* song = findSong(s_.song)) {
                steps_ = song->steps; // relative to the song's key, so it plays in any key
                progressionName_ = song->title;
                songKey_ = song->key;
                barQuarters_ = song->barQuarters();
                beatsPerQuarter_ = beatsPerBar_ / barQuarters_;
                for (const auto& n : melody::sounding(song->melody, barQuarters_))
                    melody_.push_back({n.start, {n.length, n.semis}});
            } else {
                error_ = QString("Song not found: \"%1\"").arg(s_.song);
                steps_ = templates.first().steps;
                progressionName_ = templates.first().name;
            }
        } else if (s_.progression == kCustomProgression) {
            ParseResult parsed = parseProgression(s_.customProgression);
            if (!parsed.error.isEmpty() || parsed.steps.isEmpty()) {
                error_ = parsed.error.isEmpty() ? QString("Progression is empty") : parsed.error;
                // Fall back to a ii–V–I so playback never stalls.
                steps_ = templates.first().steps;
                progressionName_ = templates.first().name;
            } else {
                steps_ = parsed.steps;
                progressionName_ = s_.customName.isEmpty() ? QString("Custom progression") : s_.customName;
                baseKey_ = 0; // custom chords are absolute
            }
        } else {
            const auto& t = templates.value(qBound(0, s_.progression, int(templates.size()) - 1));
            steps_ = t.steps;
            progressionName_ = t.name;
        }
    }

    if (s_.randomQualities.isEmpty()) {
        for (int i = 0; i < theory::qualities().size(); ++i)
            s_.randomQualities.push_back(i);
    }
}

QVector<LeadNote> Generator::melodyBetween(double fromBar, double bars, int key) const
{
    // Notes that start under this chord, moved to the key being played.
    QVector<LeadNote> out;
    const double from = fromBar * barQuarters_, to = (fromBar + bars) * barQuarters_;
    const int shift = melody::shiftTo(songKey_, theory::mod12(key));
    for (const auto& [start, rest] : melody_)
        if (start >= from - 1e-6 && start < to - 1e-6)
            out.push_back({(start - from) * beatsPerQuarter_, rest.first * beatsPerQuarter_, 60 + songKey_ + rest.second + shift});
    return out;
}

int Generator::nextInterval()
{
    if (s_.cycleInterval == kRandomInterval)
        return 1 + int(rng_.bounded(11));
    return s_.cycleInterval;
}

int Generator::beatsFor(double startBar, double bars) const
{
    long a = std::lround(startBar * beatsPerBar_);
    long b = std::lround((startBar + bars) * beatsPerBar_);
    return int(qMax(1L, b - a));
}

ChordEvent Generator::next()
{
    ChordEvent ev;
    const bool custom = s_.progression == kCustomProgression && error_.isEmpty();

    switch (s_.mode) {
    case Mode::FixedChord:
        ev.chord = Chord{theory::mod12(s_.key), s_.quality};
        ev.beats = s_.barsPerChord * beatsPerBar_;
        ev.context = "Fixed chord";
        break;

    case Mode::CycledChord: {
        ev.chord = Chord{theory::mod12(s_.key + transpose_), s_.quality};
        ev.beats = s_.barsPerChord * beatsPerBar_;
        ev.context = QString("Cycling: %1").arg(intervalName(s_.cycleInterval));
        transpose_ += nextInterval();
        break;
    }

    case Mode::FixedProgression:
    case Mode::CycledProgression: {
        const ProgressionStep& step = steps_[stepIndex_];
        const int key = baseKey_ + transpose_;
        ev.chord = Chord{theory::mod12(key + step.offset), step.quality};
        ev.beats = beatsFor(barPos_, step.bars);
        ev.keyRoot = theory::mod12(key);
        ev.hasKey = !custom;
        ev.progressionName = progressionName_;
        ev.progression = steps_;
        ev.step = stepIndex_;
        if (!melody_.isEmpty())
            ev.melody = melodyBetween(barPos_, step.bars, key);
        const bool isForm = std::any_of(steps_.begin(), steps_.end(), [](const ProgressionStep& s) { return !s.section.isEmpty(); });
        const QString passWord = isForm ? "Chorus" : "Pass";
        if (s_.mode == Mode::CycledProgression) {
            ev.context = QString("%1 %2 · %3").arg(passWord).arg(pass_).arg(intervalName(s_.cycleInterval));
            if (custom && transpose_ % 12 != 0)
                ev.context += QString(" · %1 semitones from written").arg(theory::mod12(transpose_));
        } else {
            ev.context = QString("%1 %2").arg(passWord).arg(pass_);
        }
        barPos_ += step.bars;
        if (++stepIndex_ >= steps_.size()) {
            stepIndex_ = 0;
            barPos_ = 0.0;
            ++pass_;
            if (s_.mode == Mode::CycledProgression)
                transpose_ += nextInterval();
        }
        break;
    }

    case Mode::RandomChord:
    case Mode::DealersChoice: { // Dealer's choice is resolved before reaching a generator; treat as random.
        Chord c;
        int guard = 0;
        do {
            c.root = int(rng_.bounded(12));
            c.quality = s_.randomQualities[int(rng_.bounded(int(s_.randomQualities.size())))];
        } while (c == lastRandom_ && ++guard < 16);
        lastRandom_ = c;
        ev.chord = c;
        ev.beats = s_.barsPerChord * beatsPerBar_;
        ev.context = "Random chord";
        break;
    }
    }
    return ev;
}

QVector<int> defaultGrouping(int beatsPerBar, int beatUnit)
{
    if (beatUnit < 8 || beatsPerBar <= 3)
        return {beatsPerBar};
    // Compound / odd eighth-note meters: 6 = 3+3, 5 = 3+2, 7 = 2+2+3, 9 = 3+3+3, 11 = 3+3+3+2 ...
    QVector<int> g;
    int n = beatsPerBar;
    if (n % 3 == 0) {
        for (int i = 0; i < n / 3; ++i)
            g.push_back(3);
        return g;
    }
    if (n == 7)
        return {2, 2, 3};
    while (n > 4) {
        g.push_back(3);
        n -= 3;
    }
    if (n == 4) {
        g.push_back(2);
        g.push_back(2);
    } else {
        g.push_back(n);
    }
    return g;
}

QVector<int> parseGrouping(const QString& text, int beatsPerBar)
{
    QVector<int> g;
    int sum = 0;
    for (const QString& part : text.split('+', Qt::SkipEmptyParts)) {
        bool ok = false;
        int v = part.trimmed().toInt(&ok);
        if (!ok || v <= 0)
            return {};
        g.push_back(v);
        sum += v;
    }
    if (sum != beatsPerBar)
        return {};
    return g;
}

QString modeName(Mode m)
{
    switch (m) {
    case Mode::FixedChord: return "Fixed chord";
    case Mode::CycledChord: return "Cycled chord";
    case Mode::FixedProgression: return "Fixed progression";
    case Mode::CycledProgression: return "Cycled progression";
    case Mode::RandomChord: return "Random chords";
    case Mode::DealersChoice: return "Dealer's choice";
    }
    return {};
}

QString intervalName(int semitones)
{
    switch (theory::mod12(semitones)) {
    case 0: return semitones == kRandomInterval ? "random interval" : "no movement";
    case 1: return "up a half step";
    case 2: return "up a whole step";
    case 3: return "up a minor 3rd";
    case 4: return "up a major 3rd";
    case 5: return "up a 4th (circle of 4ths)";
    case 6: return "up a tritone";
    case 7: return "up a 5th (circle of 5ths)";
    case 8: return "down a major 3rd";
    case 9: return "down a minor 3rd";
    case 10: return "down a whole step";
    case 11: return "down a half step";
    }
    return {};
}

DealtSession dealSession(QRandomGenerator& rng, int minBpm, int maxBpm)
{
    DealtSession d;
    if (maxBpm < minBpm)
        std::swap(minBpm, maxBpm);

    static const Mode modes[] = {Mode::FixedChord, Mode::CycledChord, Mode::FixedProgression,
                                 Mode::CycledProgression, Mode::CycledProgression, Mode::FixedProgression,
                                 Mode::RandomChord};
    d.practice.mode = modes[rng.bounded(int(std::size(modes)))];
    d.practice.key = int(rng.bounded(12));
    d.practice.progression = int(rng.bounded(int(progressionTemplates().size())));

    // Chord qualities that make sense as a long vamp.
    static const char* vampQualities[] = {"maj7", "m7", "7", "m7b5", "7alt", "7sus4", "maj7#11", "mMaj7", "m6", "7#11", "dim7"};
    d.practice.quality = theory::qualityIndex(vampQualities[rng.bounded(int(std::size(vampQualities)))]);

    static const int intervals[] = {1, 2, 3, 5, 5, 7, 10, 11, 9, kRandomInterval};
    d.practice.cycleInterval = intervals[rng.bounded(int(std::size(intervals)))];
    d.practice.barsPerChord = 1 + int(rng.bounded(4));
    if (d.practice.mode == Mode::FixedChord)
        d.practice.barsPerChord = 4;

    struct Meter { int n, d, weight; };
    static const Meter meters[] = {{4, 4, 6}, {3, 4, 3}, {5, 4, 2}, {6, 8, 2}, {5, 8, 2}, {7, 8, 2},
                                   {7, 4, 1}, {9, 8, 1}, {12, 8, 1}, {11, 8, 1}, {2, 4, 1}};
    int total = 0;
    for (const auto& m : meters)
        total += m.weight;
    int pick = int(rng.bounded(total));
    for (const auto& m : meters) {
        if (pick < m.weight) {
            d.beatsPerBar = m.n;
            d.beatUnit = m.d;
            break;
        }
        pick -= m.weight;
    }
    d.grouping = defaultGrouping(d.beatsPerBar, d.beatUnit);
    if (d.beatUnit == 8 && d.grouping.size() > 1 && rng.bounded(2) == 1) {
        // Shuffle the groups for variety: 7/8 as 3+2+2 instead of 2+2+3, etc.
        for (int i = d.grouping.size() - 1; i > 0; --i)
            std::swap(d.grouping[i], d.grouping[int(rng.bounded(i + 1))]);
    }

    int bpm = minBpm + int(rng.bounded(qMax(1, maxBpm - minBpm + 1)));
    if (d.beatUnit == 8)
        bpm = qMin(bpm * 2, 360); // the click is on eighths
    d.bpm = bpm;
    return d;
}

QString describeDeal(const DealtSession& d, int transpose, bool sharps)
{
    QStringList parts;
    const PracticeSettings& p = d.practice;
    parts << modeName(p.mode);
    const QString key = theory::noteName(p.key + transpose, sharps);
    switch (p.mode) {
    case Mode::FixedChord:
        parts << theory::chordName({p.key, p.quality}, transpose, sharps);
        break;
    case Mode::CycledChord:
        parts << QString("%1, %2 every %3 bar%4")
                     .arg(theory::chordName({p.key, p.quality}, transpose, sharps), intervalName(p.cycleInterval))
                     .arg(p.barsPerChord)
                     .arg(p.barsPerChord == 1 ? "" : "s");
        break;
    case Mode::FixedProgression:
        parts << QString("%1 in %2").arg(progressionTemplates()[p.progression].name, key);
        break;
    case Mode::CycledProgression:
        parts << QString("%1 from %2, %3 each pass")
                     .arg(progressionTemplates()[p.progression].name, key, intervalName(p.cycleInterval));
        break;
    case Mode::RandomChord:
    case Mode::DealersChoice:
        parts << QString("new chord every %1 bar%2").arg(p.barsPerChord).arg(p.barsPerChord == 1 ? "" : "s");
        break;
    }
    QString meter = QString("%1/%2").arg(d.beatsPerBar).arg(d.beatUnit);
    if (d.grouping.size() > 1) {
        QStringList g;
        for (int v : d.grouping)
            g << QString::number(v);
        meter += " (" + g.join('+') + ")";
    }
    parts << meter;
    parts << QString("%1 BPM%2").arg(d.bpm).arg(d.beatUnit == 8 ? " (eighths)" : "");
    return parts.join("  ·  ");
}
