#include "routine.h"

#include <climits>

#include "common.h"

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

} // namespace

QString randomGoal(QRandomGenerator& rng) { return QString::fromUtf8(kGoals[rng.bounded(int(std::size(kGoals)))]); }

QVector<Exercise> buildRoutine(const PracticeSummary& sum, QRandomGenerator& rng)
{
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
    warm.minutes = 4;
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
    main.minutes = 6;
    main.ramp = true;
    r << main;

    Exercise last;
    if (rng.bounded(2) == 0) {
        last.title = "Trade twos on random chords";
        last.goal = "Listen to the phrase, then answer it: same rhythm, your notes.";
        last.practice.mode = Mode::RandomChord;
        last.practice.barsPerChord = 2;
        last.callResponse = true;
        last.bpm = 100;
        last.feel = 2;
    } else {
        last.title = "Odd meter: 7/8 vamp";
        last.goal = "Feel it as 2+2+3. Keep going through the silent bars.";
        last.practice.mode = Mode::FixedChord;
        last.practice.key = theory::mod12(key + 2);
        last.practice.quality = std::max(0, theory::qualityIndex("m7"));
        last.beatsPerBar = 7;
        last.beatUnit = 8;
        last.bpm = 140;
        last.feel = 4;
        last.gap = true;
    }
    last.minutes = 5;
    r << last;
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
