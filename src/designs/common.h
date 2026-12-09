#pragma once

// Small helpers shared by the alternative designs.

#include <QFont>
#include <QFontMetricsF>
#include <QString>
#include <QStringList>
#include <QVector>

#include "session.h"

namespace designs {

// A "feel" bundles comping, bass, drums and swing so the user picks one thing instead of four.
struct Feel {
    const char* name;
    CompStyle comp;
    BassStyle bass;
    DrumStyle drums;
    double swing;
};

inline const QVector<Feel>& feels()
{
    static const QVector<Feel> f = {
        {"Swing", CompStyle::Charleston, BassStyle::RootFifth, DrumStyle::Swing, 0.64},
        {"Ballad", CompStyle::Sustain, BassStyle::Root, DrumStyle::Off, 0.6},
        {"Bossa", CompStyle::Bossa, BassStyle::RootFifth, DrumStyle::Bossa, 0.5},
        {"Funk", CompStyle::Funk, BassStyle::Root, DrumStyle::Funk, 0.5},
        {"Straight 8s", CompStyle::Quarters, BassStyle::RootFifth, DrumStyle::Straight, 0.5},
        {"Waltz", CompStyle::Waltz, BassStyle::RootFifth, DrumStyle::Off, 0.6},
        {"Just a click", CompStyle::Off, BassStyle::Off, DrumStyle::Off, 0.5},
        {"Pad only", CompStyle::Sustain, BassStyle::Off, DrumStyle::Off, 0.5},
    };
    return f;
}

inline void applyFeel(Session& s, int index)
{
    const Feel& f = feels().value(index, feels().first());
    s.mix.comp = f.comp;
    s.mix.bassStyle = f.bass;
    s.mix.drumStyle = f.drums;
    s.timing.swing = f.swing;
}

inline int feelIndex(const Session& s)
{
    for (int i = 0; i < feels().size(); ++i)
        if (feels()[i].comp == s.mix.comp && feels()[i].bass == s.mix.bassStyle && feels()[i].drums == s.mix.drumStyle)
            return i;
    return -1;
}

// Cycle intervals offered as plain words.
struct Interval {
    const char* name;
    int semitones;
};
inline const QVector<Interval>& intervals()
{
    static const QVector<Interval> v = {
        {"Up a 4th (circle)", 5}, {"Up a 5th", 7},       {"Up a half step", 1}, {"Down a half step", 11},
        {"Up a whole step", 2},   {"Up a minor 3rd", 3}, {"Up a major 3rd", 4}, {"Random", kRandomInterval},
    };
    return v;
}

// Largest pixel size (<= maxPx) at which `text` fits in width x height.
inline QFont fitFont(QFont f, const QString& text, double width, double height, int maxPx, int minPx = 10)
{
    int px = maxPx;
    for (; px > minPx; px = int(px * 0.92)) {
        f.setPixelSize(px);
        const QFontMetricsF fm(f);
        if (fm.horizontalAdvance(text) <= width && fm.height() * 0.85 <= height)
            break;
    }
    f.setPixelSize(std::max(px, minPx));
    return f;
}

// Instruments as (label, written transposition).
struct Instrument {
    const char* name;
    int transpose;
};
inline const QVector<Instrument>& instruments()
{
    static const QVector<Instrument> v = {
        {"Concert (C)", 0}, {"B♭ (trumpet, tenor, clarinet)", 2}, {"E♭ (alto, bari)", 9}, {"F (horn)", 7}};
    return v;
}

} // namespace designs
