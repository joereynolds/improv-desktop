#pragma once

#include <QVector>
#include <QWidget>

// Beat dots for the current bar, spaced by accent grouping (e.g. 3+2 in 5/8).
class BeatWidget : public QWidget {
    Q_OBJECT
public:
    explicit BeatWidget(QWidget* parent = nullptr);

    void setBeat(int beatsPerBar, const QVector<int>& grouping, int beat, bool countIn, bool muted);
    void reset(int beatsPerBar, const QVector<int>& grouping);

    QSize sizeHint() const override { return {400, 44}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    int beatsPerBar_ = 4;
    QVector<int> grouping_{4};
    int beat_ = -1;
    bool countIn_ = false;
    bool muted_ = false;
};
