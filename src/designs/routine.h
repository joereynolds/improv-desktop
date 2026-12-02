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

// Three exercises built around the key practised least in the last week.
QVector<Exercise> buildRoutine(const PracticeSummary& sum, QRandomGenerator& rng);
QString randomGoal(QRandomGenerator& rng);
// Sets the session up for an exercise (mix volumes and instrument are left alone).
void loadExercise(Session& s, const Exercise& e);

} // namespace designs
