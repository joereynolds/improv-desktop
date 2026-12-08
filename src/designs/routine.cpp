#include "routine.h"

#include <algorithm>
#include <climits>
#include <functional>

#include "common.h"
#include "scales.h"

namespace designs {
namespace {

const char* const kGoals[] = {
    "Land on a chord tone on every downbeat.",
    "Use only three notes per chord. Make them sing.",
    "Leave a bar of space after every phrase.",
    "Start each phrase on the &-of-1.",
    "Play the 3rd of each chord the moment it arrives.",
    "Keep everything inside one octave.",
    "Repeat a short motif, then move it to fit each new chord.",
    "Approach every target note from a half step below.",
};

int weakestKey(const PracticeSummary& sum, QRandomGenerator& rng)
{
    int best = -1, bestSecs = INT_MAX;
    const int start = int(rng.bounded(12)); // random tie-break
    for (int i = 0; i < 12; ++i) {
        const int k = (start + i * 7) % 12;
        if (sum.weekKeySeconds[k] < bestSecs) {
            bestSecs = sum.weekKeySeconds[k];
            best = k;
        }
    }
    return best < 0 ? 0 : best;
}

// The scale you've spent least time on this week, from the ones most worth knowing.
int weakestScale(const PracticeSummary& sum, QRandomGenerator& rng)
{
    static const char* const core[] = {"major", "dorian", "mixolydian", "lydian", "aeolian", "locrian", "melodic-minor",
                                       "harmonic-minor", "altered", "lydian-dominant", "half-whole", "minor-pentatonic",
                                       "major-pentatonic", "blues", "bebop-dominant"};
    const int n = int(std::size(core));
    int best = -1, bestSecs = INT_MAX;
    const int start = int(rng.bounded(n)); // random tie-break
    for (int i = 0; i < n; ++i) {
        const int idx = scales::indexOf(core[(start + i) % n]);
        const QString prefix = scales::all()[idx].name + " scale";
        int secs = 0;
        for (auto it = sum.weekMaterialSeconds.begin(); it != sum.weekMaterialSeconds.end(); ++it)
            if (it.key().startsWith(prefix))
                secs += it.value();
        if (secs < bestSecs) {
            bestSecs = secs;
            best = idx;
        }
    }
    return std::max(0, best);
}

} // namespace

QString randomGoal(QRandomGenerator& rng) { return QString::fromUtf8(kGoals[rng.bounded(int(std::size(kGoals)))]); }

namespace {

int templateIndex(const QString& name, int fallback)
{
    const auto& t = progressionTemplates();
    for (int i = 0; i < t.size(); ++i)
        if (t[i].name == name)
            return i;
    return fallback;
}

// The exercises that fill the rest of a routine, in no particular order. Each is built for the
// weakest key (or a key near it, so a long routine doesn't stay in one place).
using Builder = std::function<Exercise(int key, QRandomGenerator& rng)>;

QVector<Builder> extraExercises()
{
    QVector<Builder> b;
    b << [](int, QRandomGenerator&) {
        Exercise e;
        e.id = "trade-twos";
        e.title = "Trade twos on random chords";
        e.focus = "Ears";
        e.goal = "Listen to the phrase, then answer it: same rhythm, your notes.";
        e.practice.mode = Mode::RandomChord;
        e.practice.barsPerChord = 2;
        e.callResponse = true;
        e.bpm = 100;
        e.feel = 2;
        return e;
    };
    b << [](int key, QRandomGenerator&) {
        Exercise e;
        e.id = "odd-meter";
        e.title = "Odd meter: 7/8 vamp";
        e.focus = "Time";
        e.goal = "Feel it as 2+2+3. Keep going through the silent bars.";
        e.practice.mode = Mode::FixedChord;
        e.practice.key = theory::mod12(key + 2);
        e.practice.quality = std::max(0, theory::qualityIndex("m7"));
        e.beatsPerBar = 7;
        e.beatUnit = 8;
        e.bpm = 140;
        e.feel = 4;
        e.gap = true;
        return e;
    };
    b << [](int key, QRandomGenerator& rng) {
        Exercise e;
        e.id = "jazz-blues";
        e.title = "Jazz blues";
        e.focus = "Tunes";
        e.goal = randomGoal(rng);
        e.practice.mode = Mode::FixedProgression;
        e.practice.progression = templateIndex("12-bar jazz blues", 0);
        e.practice.key = theory::mod12(key + 5);
        e.bpm = 130;
        e.feel = 0;
        return e;
    };
    b << [](int key, QRandomGenerator&) {
        Exercise e;
        e.id = "minor-ii-v-i";
        e.title = "Minor ii–V–i, slowly";
        e.focus = "Harmony";
        e.goal = "Find the ♭9 on the V chord and resolve it down by a half step.";
        e.practice.mode = Mode::FixedProgression;
        e.practice.progression = templateIndex("Minor ii–V–i", 1);
        e.practice.key = theory::mod12(key + 9);
        e.bpm = 80;
        e.feel = 1;
        return e;
    };
    b << [](int, QRandomGenerator&) {
        Exercise e;
        e.id = "chromatic-dominants";
        e.title = "Chromatic dominants";
        e.focus = "Keys";
        e.goal = "A 7th chord that slides up a half step. Find the nearest 3rd each time.";
        e.practice.mode = Mode::CycledChord;
        e.practice.quality = std::max(0, theory::qualityIndex("7"));
        e.practice.cycleInterval = 1;
        e.practice.barsPerChord = 2;
        e.bpm = 120;
        e.feel = 3;
        return e;
    };
    b << [](int key, QRandomGenerator&) {
        Exercise e;
        e.id = "gaps";
        e.title = "Internal time: ii–V–I with gaps";
        e.focus = "Time";
        e.goal = "The band drops out. Keep the form going and come back in on beat one.";
        e.practice.mode = Mode::FixedProgression;
        e.practice.progression = 0;
        e.practice.key = theory::mod12(key + 7);
        e.bpm = 110;
        e.feel = 0;
        e.gap = true;
        return e;
    };
    b << [](int key, QRandomGenerator&) {
        Exercise e;
        e.id = "rhythm-changes";
        e.title = "Rhythm changes";
        e.focus = "Tunes";
        e.goal = "Keep it simple on the A sections. Guide tones carry you through the bridge.";
        e.practice.mode = Mode::FixedProgression;
        e.practice.progression = templateIndex("Form: Rhythm changes (AABA, 32 bars)", 0);
        e.practice.key = theory::mod12(key + 10);
        e.bpm = 150;
        e.feel = 0;
        return e;
    };
    b << [](int key, QRandomGenerator&) {
        Exercise e;
        e.id = "waltz";
        e.title = "Waltz: turnaround in 3/4";
        e.focus = "Time";
        e.goal = "Phrase across the bar line: let a line start on beat 3.";
        e.practice.mode = Mode::FixedProgression;
        e.practice.progression = templateIndex("Turnaround I–vi–ii–V", 0);
        e.practice.key = theory::mod12(key + 3);
        e.beatsPerBar = 3;
        e.bpm = 140;
        e.feel = 5;
        return e;
    };
    b << [](int key, QRandomGenerator& rng) {
        Exercise e;
        e.id = "dorian-funk";
        e.title = "Dorian vamp, funk feel";
        e.focus = "Time";
        e.goal = randomGoal(rng);
        e.practice.mode = Mode::FixedProgression;
        e.practice.progression = templateIndex("Dorian vamp", 0);
        e.practice.key = theory::mod12(key + 4);
        e.bpm = 100;
        e.feel = 3;
        return e;
    };
    b << [](int, QRandomGenerator&) {
        Exercise e;
        e.id = "half-step-ii-v-i";
        e.title = "ii–V–Is a half step apart";
        e.focus = "Keys";
        e.goal = "Move the same idea down a half step each time the key changes.";
        e.practice.mode = Mode::CycledProgression;
        e.practice.progression = 0;
        e.practice.cycleInterval = 11;
        e.bpm = 120;
        e.feel = 2;
        return e;
    };
    b << [](int, QRandomGenerator&) {
        Exercise e;
        e.id = "dealers-choice";
        e.title = "Dealer's choice";
        e.focus = "Reading";
        e.goal = "Whatever comes up, play it. Read the meter before the count-in ends.";
        e.practice.mode = Mode::DealersChoice;
        e.bpm = 120;
        return e;
    };
    return b;
}

} // namespace

int stepMinutes(int minutes, bool up)
{
    if (up)
        return std::min(kMaxRoutineMinutes, (minutes / 5 + 1) * 5);
    return minutes <= 5 ? minutes : (minutes - 1) / 5 * 5;
}

QString formatMinutes(int minutes)
{
    if (minutes < 60)
        return QString("%1 min").arg(minutes);
    const int h = minutes / 60, m = minutes % 60;
    return m ? QString("%1 h %2 min").arg(h).arg(m) : QString("%1 h").arg(h);
}

namespace {

Exercise warmUp(int key)
{
    Exercise warm;
    warm.id = "warm-up";
    warm.title = "Guide-tone warm-up";
    warm.focus = "Harmony";
    warm.goal = "Play only 3rds and 7ths. Follow the soft line you hear: it barely moves.";
    warm.practice.mode = Mode::FixedProgression;
    warm.practice.progression = 0; // major ii–V–I
    warm.practice.key = key;
    warm.bpm = 90;
    warm.feel = 1;
    warm.guideTones = true;
    return warm;
}

Exercise roundTheKeys(int key, int prog, QRandomGenerator& rng)
{
    Exercise main;
    main.id = "round-the-keys:" + progressionTemplates()[prog].name;
    main.title = "Round the keys: " + progressionTemplates()[prog].name;
    main.focus = "Keys";
    main.goal = randomGoal(rng) + " The tempo creeps up as you go.";
    main.practice.mode = Mode::CycledProgression;
    main.practice.progression = prog;
    main.practice.key = key;
    main.practice.cycleInterval = 5;
    main.bpm = 110;
    main.feel = 0;
    main.ramp = true;
    return main;
}

// One of the common cadences.
Exercise roundTheKeys(int key, QRandomGenerator& rng)
{
    const int prog = int(rng.bounded(5));
    return roundTheKeys(key, prog, rng);
}

Exercise scaleExercise(int scale, int pattern, int key)
{
    Exercise sc;
    sc.practice.mode = Mode::CycledChord;
    sc.practice.scale = scale;
    sc.practice.scaleNotesPerBeat = 2;
    sc.practice.key = key;
    sc.practice.cycleInterval = 5;
    sc.focus = "Scales";
    sc.id = "scales:" + scales::all()[scale].id;
    sc.goal = scales::all()[scale].about + " Keep the eighths even, and know the next key before you get there.";
    sc.bpm = 90;
    sc.feel = 0;
    setScalePattern(sc, pattern);
    return sc;
}

// The scale you've practised least this week, round the keys from your weakest key.
Exercise scalePractice(const PracticeSummary& sum, int key, QRandomGenerator& rng)
{
    const int scale = weakestScale(sum, rng);
    return scaleExercise(scale, int(rng.bounded(int(scales::patterns().size()))), key);
}

} // namespace

void setScalePattern(Exercise& e, int pattern)
{
    if (e.practice.scale < 0)
        return;
    e.practice.scalePattern = std::clamp(pattern, 0, int(scales::patterns().size()) - 1);
    e.title = QString("Scales: %1, %2")
                  .arg(scales::all()[e.practice.scale].name, scales::patterns()[e.practice.scalePattern].name.toLower());
}

QVector<Exercise> exerciseCatalog(const PracticeSummary& sum, QRandomGenerator& rng)
{
    const int key = weakestKey(sum, rng);
    QVector<Exercise> c;
    c << warmUp(key);
    for (const auto& make : extraExercises())
        c << make(key, rng);
    // Round the keys with every progression and form.
    for (int p = 0; p < progressionTemplates().size(); ++p)
        c << roundTheKeys(key, p, rng);
    // Every scale; the pattern is picked in the picker (up and down to start with).
    for (int sc = 0; sc < scales::all().size(); ++sc)
        c << scaleExercise(sc, 0, key);
    for (auto& e : c)
        e.minutes = 5;
    return c;
}

QVector<Exercise> buildRoutine(const PracticeSummary& sum, QRandomGenerator& rng, int totalMinutes)
{
    totalMinutes = std::clamp(totalMinutes, kMinRoutineMinutes, kMaxRoutineMinutes);
    QVector<Exercise> r;
    const int key = weakestKey(sum, rng);
    r << warmUp(key);
    r << roundTheKeys(key, rng);

    // One exercise per ~6 minutes: 5 min → 2, 15 min → 3, 1 h → 10, 2 h → 12.
    const int count = std::clamp((totalMinutes + 3) / 6, 2, 12);
    if (count >= 3)
        r << scalePractice(sum, key, rng);

    QVector<Builder> pool = extraExercises();
    for (int i = pool.size() - 1; i > 0; --i) // shuffle
        std::swap(pool[i], pool[int(rng.bounded(i + 1))]);
    for (int i = 0; r.size() < count; ++i)
        r << pool[i % pool.size()](key, rng);

    // Share out the time: the warm-up is short, round the keys is long, the rest are equal.
    QVector<double> weight(r.size(), 5.0);
    weight[0] = 4;
    weight[1] = 6;
    double totalWeight = 0;
    for (double w : weight)
        totalWeight += w;
    int given = 0;
    for (int i = 0; i < r.size(); ++i) {
        r[i].minutes = std::max(1, int(totalMinutes * weight[i] / totalWeight));
        given += r[i].minutes;
    }
    // Rounding leftovers go to round the keys first, then the rest in turn, so the plan adds up exactly.
    for (int i = 1; given < totalMinutes; i = (i + 1) % r.size(), ++given)
        ++r[i].minutes;
    return r;
}

QStringList describeExercise(const Exercise& e, const std::function<QString(int)>& noteName)
{
    const PracticeSettings& p = e.practice;
    auto intervalName = [](int semis) {
        switch (semis) {
        case 1: return QString("up a half step");
        case 11: return QString("down a half step");
        case 2: return QString("up a whole step");
        case 3: return QString("up a minor 3rd");
        case 4: return QString("up a major 3rd");
        case 5: return QString("in 4ths");
        case 7: return QString("in 5ths");
        case kRandomInterval: return QString("to random keys");
        default: return QString("by %1 half steps").arg(semis);
        }
    };
    auto progName = [&] {
        const auto& t = progressionTemplates();
        return p.progression >= 0 && p.progression < t.size() ? t[p.progression].name : QString("Progression");
    };
    auto chordName = [&] {
        const auto& q = theory::qualities();
        return p.quality >= 0 && p.quality < q.size() ? q[p.quality].symbol : QString();
    };

    QStringList d;
    switch (p.mode) {
    case Mode::FixedChord:
        d << QString("%1%2 vamp").arg(noteName(p.key), chordName());
        break;
    case Mode::CycledChord:
        if (p.scale >= 0)
            d << QString("%1 scale from %2, round the keys %3")
                     .arg(scales::all()[p.scale].name, noteName(p.key), intervalName(p.cycleInterval));
        else
            d << QString("%1 chords moving %2, %3 bars each").arg(chordName(), intervalName(p.cycleInterval)).arg(p.barsPerChord);
        break;
    case Mode::FixedProgression:
        d << QString("%1 in %2").arg(progName(), noteName(p.key));
        break;
    case Mode::CycledProgression:
        d << QString("%1, round the keys %2").arg(progName(), intervalName(p.cycleInterval));
        break;
    case Mode::RandomChord:
        d << QString("Random chords, %1 bars each").arg(p.barsPerChord);
        break;
    case Mode::DealersChoice:
        d << "A surprise mode, key, meter and tempo";
        break;
    }
    if (p.mode != Mode::DealersChoice) {
        d << QString("%1/%2").arg(e.beatsPerBar).arg(e.beatUnit);
        d << QString("%1 BPM%2").arg(e.bpm).arg(e.ramp ? QString(", speeding up") : QString());
        if (p.scale >= 0)
            d << "chord drone and click";
        else
            d << QString::fromUtf8(feels().value(e.feel, feels().first()).name).toLower() + " feel";
    }
    if (e.guideTones)
        d << "guide tones played";
    if (e.callResponse)
        d << "call and response";
    if (e.gap)
        d << "silent bars";
    return d;
}

void loadExercise(Session& session, const Exercise& e)
{
    session.practice = e.practice;
    const int countIn = session.timing.countInBars;
    session.timing = TimingSettings{};
    session.timing.countInBars = countIn;
    session.timing.bpm = e.bpm;
    session.timing.beatsPerBar = e.beatsPerBar;
    session.timing.beatUnit = e.beatUnit;
    applyFeel(session, e.feel);
    session.trainer = TrainerSettings{};
    session.trainer.playGuideTones = e.guideTones;
    session.trainer.callResponse = e.callResponse;
    session.trainer.enabled = e.ramp;
    session.mix.gapEnabled = e.gap;
    if (e.practice.mode == Mode::DealersChoice)
        session.deal(80, 200);
}

} // namespace designs
