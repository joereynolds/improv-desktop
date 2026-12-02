#pragma once

#include <QWidget>

#include "rhythm.h"

// Draws a one-bar rhythm on an eighth-note grid with counting syllables ("1 & 2 & …").
// Filled dots are attacks, a bar extending from a dot is a held note, a dash is a rest.
class RhythmWidget : public QWidget {
    Q_OBJECT
public:
    explicit RhythmWidget(QWidget* parent = nullptr);

    void setRhythm(const QVector<RhythmCell>& cells);
    const QVector<RhythmCell>& rhythm() const { return cells_; }
    void setCurrentBeat(int beat); // -1 for none

    QSize sizeHint() const override { return {420, 52}; }
    QSize minimumSizeHint() const override { return {200, 44}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QVector<RhythmCell> cells_;
    int beat_ = -1;
};
