#pragma once

// Daily practice routines (shared by the Coach and Lead Sheet designs).

#include <functional>

#include <QRandomGenerator>
#include <QStringList>
#include <QString>
#include <QVector>

#include "practicelog.h"
#include "session.h"

namespace designs {

struct Exercise {
    QString id; // which kind of exercise, e.g. "warm-up", "scales" (the title can vary)
    QString title;
    QString goal;
    QString focus; // what it works on: Harmony, Keys, Time, Ears, Tunes, Technique or Reading
    PracticeSettings practice;
    int bpm = 120;
    int beatsPerBar = 4, beatUnit = 4;
    int feel = 0;
    int minutes = 5;
    bool guideTones = false, callResponse = false, ramp = false, gap = false;
};

constexpr int kMinRoutineMinutes = 5;
constexpr int kMaxRoutineMinutes = 120;

// A plan of about totalMinutes (5 min – 2 h) built around the key practised least in the last week:
// a guide-tone warm-up, round the keys, then a varied mix (one exercise per ~6 minutes, up to 12).
QVector<Exercise> buildRoutine(const PracticeSummary& sum, QRandomGenerator& rng, int totalMinutes = 15);
// Every exercise there is, 5 minutes each, built around the key practised least: the fixed exercises,
// round the keys with every progression and form, and every scale. Ids are unique.
QVector<Exercise> exerciseCatalog(const PracticeSummary& sum, QRandomGenerator& rng);
// Plain facts about an exercise for the picker: what it plays, in which key, meter, tempo, feel and
// what the trainers do. noteName spells a pitch class for the user's instrument.
QStringList describeExercise(const Exercise& e, const std::function<QString(int)>& noteName);
// Changes a scale exercise's pattern (and its title); does nothing to other exercises.
void setScalePattern(Exercise& e, int pattern);
// The − / + buttons: up to the next multiple of 5 minutes, or down to the one before, but never
// below 5 minutes (an exercise already shorter than that stays as it is when stepped down).
int stepMinutes(int minutes, bool up);
// "45 min", "1 h", "1 h 30 min".
QString formatMinutes(int minutes);
QString randomGoal(QRandomGenerator& rng);
// Sets the session up for an exercise (mix volumes and instrument are left alone).
void loadExercise(Session& s, const Exercise& e);

} // namespace designs
