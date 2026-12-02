#pragma once

#include <QVector>
#include <QWidget>

// A row of 12 key "chips". Used live (keys done / current in this session) and in the
// practice log (shaded by how much each key was practised).
class KeyCoverageWidget : public QWidget {
    Q_OBJECT
public:
    explicit KeyCoverageWidget(QWidget* parent = nullptr);

    enum class State { NotYet, Current, Done };
    struct Chip {
        QString label;
        State state = State::NotYet;
        double intensity = -1.0; // 0..1 shades the chip instead of using state; -1 = use state
        QString tooltip;
    };
    void setChips(const QVector<Chip>& chips);

    QSize sizeHint() const override { return {480, 34}; }
    QSize minimumSizeHint() const override { return {240, 28}; }

protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent* e) override;

private:
    QRectF chipRect(int i) const;
    QVector<Chip> chips_;
};
