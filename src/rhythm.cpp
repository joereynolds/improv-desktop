#include "rhythm.h"

#include <algorithm>

QVector<RhythmCell> randomRhythm(QRandomGenerator& rng, int beatsPerBar)
{
    const int cells = std::max(2, beatsPerBar * 2);
    for (int attempt = 0; attempt < 100; ++attempt) {
        QVector<RhythmCell> r;
        r.reserve(cells);
        for (int i = 0; i < cells; ++i) {
            const bool onBeat = i % 2 == 0;
            const double roll = rng.generateDouble();
            if (roll < (onBeat ? 0.5 : 0.4)) {
                r.push_back(RhythmCell::Attack);
            } else if (i > 0 && r.last() != RhythmCell::Rest && roll < 0.75) {
                r.push_back(RhythmCell::Hold);
            } else {
                r.push_back(RhythmCell::Rest);
            }
        }
        const int attacks = int(std::count(r.begin(), r.end(), RhythmCell::Attack));
        const int quiet = cells - attacks;
        if (attacks >= 2 && quiet >= 1 && attacks <= cells - 2)
            return r;
    }
    // Fallback: a simple Charleston-like figure.
    QVector<RhythmCell> r(cells, RhythmCell::Rest);
    r[0] = RhythmCell::Attack;
    r[1] = RhythmCell::Hold;
    r[std::min(3, cells - 1)] = RhythmCell::Attack;
    return r;
}
