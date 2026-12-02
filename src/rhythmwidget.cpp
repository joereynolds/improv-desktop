#include "rhythmwidget.h"

#include <QPainter>

RhythmWidget::RhythmWidget(QWidget* parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(48);
}

void RhythmWidget::setRhythm(const QVector<RhythmCell>& cells)
{
    cells_ = cells;
    update();
}

void RhythmWidget::setCurrentBeat(int beat)
{
    if (beat == beat_)
        return;
    beat_ = beat;
    update();
}

void RhythmWidget::paintEvent(QPaintEvent*)
{
    if (cells_.isEmpty())
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int n = int(cells_.size());
    const double cellW = std::min(46.0, width() / double(n));
    const double left = (width() - cellW * n) / 2.0;
    const double labelH = 16;
    const double noteY = labelH + (height() - labelH) / 2.0;
    const QColor accent(0xd9, 0x3b, 0x9b);
    const QColor dim(0x70, 0x76, 0x7e);

    QFont f = font();
    f.setPixelSize(12);
    p.setFont(f);

    for (int i = 0; i < n; ++i) {
        const double x = left + i * cellW;
        const double cx = x + cellW / 2.0;
        const bool onBeat = i % 2 == 0;
        const int beat = i / 2;

        if (beat == beat_) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x4c, 0x9a, 0xe8, 50));
            p.drawRoundedRect(QRectF(x + 1, 0, cellW - 2, height()), 4, 4);
        }
        p.setPen(onBeat ? QColor(0xc8, 0xcc, 0xd2) : dim);
        p.drawText(QRectF(x, 0, cellW, labelH), Qt::AlignCenter, onBeat ? QString::number(beat + 1) : "&");

        const double r = std::min(cellW * 0.22, 8.0);
        switch (cells_[i]) {
        case RhythmCell::Attack:
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            p.drawEllipse(QPointF(cx, noteY), r, r);
            break;
        case RhythmCell::Hold:
            // Tie back to the previous cell's note.
            p.setPen(QPen(accent, r * 0.7, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(cx - cellW, noteY), QPointF(cx + r * 0.3, noteY));
            break;
        case RhythmCell::Rest:
            p.setPen(QPen(dim, 2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(cx - r * 0.6, noteY), QPointF(cx + r * 0.6, noteY));
            break;
        }
        if (onBeat && i > 0) {
            p.setPen(QPen(QColor(0x40, 0x45, 0x4d), 1));
            p.drawLine(QPointF(x, labelH + 2), QPointF(x, height() - 2));
        }
    }
}
