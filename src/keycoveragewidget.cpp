#include "keycoveragewidget.h"

#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

KeyCoverageWidget::KeyCoverageWidget(QWidget* parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(30);
}

void KeyCoverageWidget::setChips(const QVector<Chip>& chips)
{
    chips_ = chips;
    update();
}

QRectF KeyCoverageWidget::chipRect(int i) const
{
    const int n = std::max<int>(1, int(chips_.size()));
    const double gap = 5;
    const double w = std::min(44.0, (width() - gap * (n - 1)) / n);
    const double total = w * n + gap * (n - 1);
    const double x = (width() - total) / 2.0 + i * (w + gap);
    return QRectF(x, 1, w, height() - 2);
}

void KeyCoverageWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPixelSize(13);
    f.setBold(true);
    p.setFont(f);

    const QColor done(0x3f, 0x9e, 0x6b);
    const QColor current(0x4c, 0x9a, 0xe8);
    const QColor empty(0x32, 0x36, 0x3c);

    for (int i = 0; i < chips_.size(); ++i) {
        const Chip& c = chips_[i];
        const QRectF r = chipRect(i);
        QColor fill = empty;
        QColor text(0x9a, 0xa0, 0xa8);
        QPen border(Qt::NoPen);
        if (c.intensity >= 0) {
            // Blend from empty to green by practice time.
            const double t = std::clamp(c.intensity, 0.0, 1.0);
            fill = QColor::fromRgbF(empty.redF() + (done.redF() - empty.redF()) * t,
                                    empty.greenF() + (done.greenF() - empty.greenF()) * t,
                                    empty.blueF() + (done.blueF() - empty.blueF()) * t);
            if (t > 0)
                text = Qt::white;
        } else if (c.state == State::Done) {
            fill = done;
            text = Qt::white;
        } else if (c.state == State::Current) {
            border = QPen(current, 2);
            text = Qt::white;
        }
        p.setPen(border);
        p.setBrush(fill);
        p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 6, 6);
        p.setPen(text);
        p.drawText(r, Qt::AlignCenter, c.label);
    }
}

bool KeyCoverageWidget::event(QEvent* e)
{
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        for (int i = 0; i < chips_.size(); ++i) {
            if (chipRect(i).contains(he->pos()) && !chips_[i].tooltip.isEmpty()) {
                QToolTip::showText(he->globalPos(), chips_[i].tooltip, this);
                return true;
            }
        }
        QToolTip::hideText();
        e->ignore();
        return true;
    }
    return QWidget::event(e);
}
