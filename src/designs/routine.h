#pragma once

// Daily practice routines (shared by the Coach and Lead Sheet designs).

#include <QRandomGenerator>
#include <QString>
#include <QVector>

#include "practicelog.h"
#include "session.h"

namespace designs {

struct Exercise {
    QString title;
    QString goal;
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
// "45 min", "1 h", "1 h 30 min".
QString formatMinutes(int minutes);
QString randomGoal(QRandomGenerator& rng);
// Sets the session up for an exercise (mix volumes and instrument are left alone).
void loadExercise(Session& s, const Exercise& e);

} // namespace designs
