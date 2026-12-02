#include "beatwidget.h"

#include <QPainter>

BeatWidget::BeatWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(36);
}

void BeatWidget::setBeat(int beatsPerBar, const QVector<int>& grouping, int beat, bool countIn, bool muted)
{
    beatsPerBar_ = qMax(1, beatsPerBar);
    grouping_ = grouping.isEmpty() ? QVector<int>{beatsPerBar_} : grouping;
    beat_ = beat;
    countIn_ = countIn;
    muted_ = muted;
    update();
}

void BeatWidget::reset(int beatsPerBar, const QVector<int>& grouping)
{
    setBeat(beatsPerBar, grouping, -1, false, false);
}

void BeatWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Which beats start a group, for extra spacing and larger dots.
    QVector<bool> groupStart(beatsPerBar_, false);
    int pos = 0;
    for (int g : grouping_) {
        if (pos < beatsPerBar_)
            groupStart[pos] = true;
        pos += g;
    }
    const int gaps = qMax(0, int(grouping_.size()) - 1);
    const double unit = qMin(height() * 0.9, width() / (beatsPerBar_ + gaps * 0.6 + 0.5));
    const double totalW = unit * (beatsPerBar_ + gaps * 0.6);
    double x = (width() - totalW) / 2 + unit / 2;
    const double cy = height() / 2.0;

    const QColor active = countIn_ ? QColor(0xf2, 0xa6, 0x3a) : (muted_ ? QColor(0x88, 0x88, 0x88) : QColor(0x4c, 0x9a, 0xe8));
    const QColor idle = palette().color(QPalette::Mid);

    for (int b = 0; b < beatsPerBar_; ++b) {
        if (b > 0 && groupStart[b])
            x += unit * 0.6;
        double r = unit * (b == 0 ? 0.36 : (groupStart[b] ? 0.3 : 0.24));
        if (b == beat_) {
            p.setPen(muted_ ? QPen(active, 2) : Qt::NoPen);
            p.setBrush(muted_ ? Qt::NoBrush : QBrush(active));
            r *= 1.12;
        } else {
            p.setPen(Qt::NoPen);
            p.setBrush(idle);
        }
        p.drawEllipse(QPointF(x, cy), r, r);
        x += unit;
    }
}
