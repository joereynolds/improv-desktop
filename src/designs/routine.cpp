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
        e.title = "Trade twos on random chords";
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
        e.title = "Odd meter: 7/8 vamp";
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
        e.title = "Jazz blues";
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
        e.title = "Minor ii–V–i, slowly";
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
        e.title = "Chromatic dominants";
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
        e.title = "Internal time: ii–V–I with gaps";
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
        e.title = "Rhythm changes";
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
        e.title = "Waltz: turnaround in 3/4";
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
        e.title = "Dorian vamp, funk feel";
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
        e.title = "ii–V–Is a half step apart";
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
        e.title = "Dealer's choice";
        e.goal = "Whatever comes up, play it. Read the meter before the count-in ends.";
        e.practice.mode = Mode::DealersChoice;
        e.bpm = 120;
        return e;
    };
    return b;
}

} // namespace

QString formatMinutes(int minutes)
{
    if (minutes < 60)
        return QString("%1 min").arg(minutes);
    const int h = minutes / 60, m = minutes % 60;
    return m ? QString("%1 h %2 min").arg(h).arg(m) : QString("%1 h").arg(h);
}

QVector<Exercise> buildRoutine(const PracticeSummary& sum, QRandomGenerator& rng, int totalMinutes)
{
    totalMinutes = std::clamp(totalMinutes, kMinRoutineMinutes, kMaxRoutineMinutes);
    QVector<Exercise> r;
    const int key = weakestKey(sum, rng);

    Exercise warm;
    warm.title = "Guide-tone warm-up";
    warm.goal = "Play only 3rds and 7ths. Follow the soft line you hear: it barely moves.";
    warm.practice.mode = Mode::FixedProgression;
    warm.practice.progression = 0; // major ii–V–I
    warm.practice.key = key;
    warm.bpm = 90;
    warm.feel = 1;
    warm.guideTones = true;
    r << warm;

    Exercise main;
    const int prog = int(rng.bounded(5)); // the common cadences
    main.title = "Round the keys: " + progressionTemplates()[prog].name;
    main.goal = randomGoal(rng) + " The tempo creeps up as you go.";
    main.practice.mode = Mode::CycledProgression;
    main.practice.progression = prog;
    main.practice.key = key;
    main.practice.cycleInterval = 5;
    main.bpm = 110;
    main.feel = 0;
    main.ramp = true;
    r << main;

    // One exercise per ~6 minutes: 5 min → 2, 15 min → 3, 1 h → 10, 2 h → 12.
    const int count = std::clamp((totalMinutes + 3) / 6, 2, 12);

    // Scales: the one you've practised least this week, round the keys from your weakest key.
    if (count >= 3) {
        Exercise sc;
        sc.practice.mode = Mode::CycledChord;
        sc.practice.scale = weakestScale(sum, rng);
        sc.practice.scalePattern = int(rng.bounded(int(scales::patterns().size())));
        sc.practice.scaleNotesPerBeat = 2;
        sc.practice.key = key;
        sc.practice.cycleInterval = 5;
        const auto& scale = scales::all()[sc.practice.scale];
        sc.title = QString("Scales: %1, %2").arg(scale.name, scales::patterns()[sc.practice.scalePattern].name.toLower());
        sc.goal = "Eighth notes, round the keys in 4ths. Keep it even, and know the next key before you get there.";
        sc.bpm = 90;
        sc.feel = 0;
        r << sc;
    }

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
