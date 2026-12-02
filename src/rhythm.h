#pragma once

#include <QRandomGenerator>
#include <QVector>

// One-bar rhythm prompts on an eighth-note grid (two cells per beat).
enum class RhythmCell { Attack, Hold, Rest };

// Random but playable: at least two attacks, at least one rest or hold, starts with sound or a
// rest equally often so phrases don't always begin on the downbeat.
QVector<RhythmCell> randomRhythm(QRandomGenerator& rng, int beatsPerBar);
