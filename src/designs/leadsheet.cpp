// Design 2, "Lead Sheet": looks like a page from a fake book. The chart *is* the interface: the bar
// you're in is highlighted like a pencil mark, guide tones are pencilled under the chords, and clicking
// any bar lets you rewrite it. Chord-only modes write the chart as they go, like a pianist sketching.
// Today's routine (from the Coach design) runs on the same page with a countdown card on top.
#include "designs.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyleFactory>
#include <QTimer>
#include <QToolBar>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QSettings>
#include <QSlider>
#include <QTabWidget>
#include <QVBoxLayout>

#include "common.h"
#include "historydialog.h"
#include "routine.h"

namespace designs {
namespace {

const QColor kPaper(0xf6, 0xf0, 0xe1);
const QColor kInk(0x1d, 0x1a, 0x16);
const QColor kPencil(0x8a, 0x84, 0x78);
const QColor kHighlight(0xff, 0xe0, 0x66);
const QColor kRed(0xb8, 0x32, 0x28);

QFont serif(int px, bool bold = false, bool italic = false)
{
    QFont f;
    f.setFamilies({"C059", "Century Schoolbook L", "Century Schoolbook", "Georgia", "DejaVu Serif", "serif"});
    f.setPixelSize(px);
    f.setBold(bold);
    f.setItalic(italic);
    return f;
}

struct Bar {
    QStringList chords;  // written chord names ("%" = simile)
    QStringList concert; // concert-pitch names for editing
    QStringList romans;
    QStringList guides;
    QString section;
    bool pencil = false; // revealed "next" chord, not yet played
};

// The tune selector mixes progressions and exercises.
enum TuneKind { Progression, OneChord, MovingChord, RandomChanges, Dealer };
struct Tune {
    TuneKind kind;
    int progression = 0;
};

// ------------------------------------------------------------------ the page

class Sheet : public QWidget {
public:
    explicit Sheet(Session* s, QWidget* parent = nullptr) : QWidget(parent), s_(s)
    {
        setMouseTracking(true);
        connect(s_, &Session::chordChanged, this, [this] {
            if (s_->hasChord() && s_->chordSerial() != serial_) {
                serial_ = s_->chordSerial();
                if (!isProgression())
                    journalChord(s_->current());
            }
            rebuild();
        });
        connect(s_, &Session::beat, this, [this] { update(); });
        connect(s_, &Session::started, this, [this] {
            journal_.clear();
            journalStartBar_.clear();
        });
    }

    std::function<void(int bar)> onEditBar;
    bool showGuides = true;
    QString title, subtitle;

    void rebuild()
    {
        bars_.clear();
        stepBar_.clear();
        if (isProgression())
            buildProgression();
        else
            buildJournal();
        const int lines = std::max(4, int((bars_.size() + 3) / 4));
        setMinimumHeight(int(kTop + lines * kLine + 80));
        update();
    }

    int currentBar() const
    {
        if (!s_->isPlaying() || !s_->hasChord())
            return -1;
        const int within = std::max(0, s_->beatsIntoChord() - 1) / std::max(1, s_->beatsPerBar());
        if (isProgression()) {
            const int step = s_->current().step;
            return step >= 0 && step < stepBar_.size() ? stepBar_[step] + within : -1;
        }
        return journalStartBar_.isEmpty() ? -1 : journalStartBar_.last() + within;
    }

    bool isProgression() const
    {
        if (s_->isPlaying() && s_->hasChord())
            return !s_->current().progression.isEmpty();
        return s_->practice.mode == Mode::FixedProgression || s_->practice.mode == Mode::CycledProgression;
    }

    // Concert-pitch chord text of the current chart, bar by bar (for editing).
    QStringList barTexts() const
    {
        QStringList out;
        for (const Bar& b : bars_)
            out << (b.concert.isEmpty() ? "%" : b.concert.join(" "));
        return out;
    }

protected:
    static constexpr double kTop = 150, kLine = 104;

    QRectF barRect(int i) const
    {
        const double margin = 70, w = (width() - 2 * margin) / 4.0;
        return QRectF(margin + (i % 4) * w, kTop + (i / 4) * kLine, w, kLine);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), kPaper);
        // Faint paper grain lines.
        p.setPen(QColor(0, 0, 0, 8));
        for (int y = 0; y < height(); y += 3)
            p.drawLine(0, y, width(), y);

        // Title block.
        p.setPen(kInk);
        p.setFont(serif(40, true));
        p.drawText(QRectF(0, 28, width(), 54), Qt::AlignCenter, title);
        p.setFont(serif(16, false, true));
        p.drawText(QRectF(70, 88, width() - 140, 24), Qt::AlignLeft | Qt::AlignVCenter, subtitle);
        const QString right = s_->isPlaying() ? (s_->hasChord() ? s_->current().context : "count-in…")
                                              : "Space to play · click a bar to rewrite it";
        p.drawText(QRectF(70, 88, width() - 140, 24), Qt::AlignRight | Qt::AlignVCenter, right);

        const int cur = currentBar();
        for (int i = 0; i < bars_.size(); ++i)
            drawBar(p, i, cur);

        // Final double bar / repeat.
        if (!bars_.isEmpty()) {
            const QRectF r = barRect(int(bars_.size()) - 1);
            const double y0 = r.top() + 30, y1 = r.bottom() - 18;
            p.setPen(QPen(kInk, 1.4));
            p.drawLine(QPointF(r.right() - 7, y0), QPointF(r.right() - 7, y1));
            p.setPen(QPen(kInk, 4));
            p.drawLine(QPointF(r.right(), y0), QPointF(r.right(), y1));
            if (isProgression()) {
                p.setBrush(kInk);
                p.setPen(Qt::NoPen);
                p.drawEllipse(QPointF(r.right() - 14, (y0 + y1) / 2 - 7), 2.6, 2.6);
                p.drawEllipse(QPointF(r.right() - 14, (y0 + y1) / 2 + 7), 2.6, 2.6);
            }
        }

        // Call & response in the margin, in red pencil.
        if (s_->isPlaying() && s_->callPhase() != 0) {
            p.setPen(kRed);
            p.setFont(serif(22, true, true));
            p.drawText(QRectF(0, 118, width(), 28), Qt::AlignCenter, s_->callPhase() == 1 ? "(listen…)" : "your turn!");
        }
    }

    void drawBar(QPainter& p, int i, int cur)
    {
        const Bar& b = bars_[i];
        const QRectF r = barRect(i);
        const double y0 = r.top() + 30, y1 = r.bottom() - 18;
        const QRectF cell(r.left(), y0, r.width(), y1 - y0);

        if (i == cur) {
            // Highlighter stroke, slightly uneven.
            QPainterPath path;
            path.moveTo(cell.left() + 4, cell.top() + 6);
            path.lineTo(cell.right() - 3, cell.top() + 3);
            path.lineTo(cell.right() - 5, cell.bottom() - 4);
            path.lineTo(cell.left() + 2, cell.bottom() - 2);
            path.closeSubpath();
            QColor h = kHighlight;
            h.setAlpha(110);
            p.fillPath(path, h);
        }

        // Barline (left), section letter.
        p.setPen(QPen(kInk, 1.4));
        if (i % 4 == 0 || true)
            p.drawLine(QPointF(r.left(), y0), QPointF(r.left(), y1));
        if (i % 4 == 3)
            p.drawLine(QPointF(r.right(), y0), QPointF(r.right(), y1));
        if (!b.section.isEmpty()) {
            const QRectF box(r.left() - 2, r.top() + 2, 26, 24);
            p.setPen(QPen(kInk, 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawRect(box);
            p.setFont(serif(17, true));
            p.drawText(box, Qt::AlignCenter, b.section);
        }

        // Chords.
        const int n = std::max<int>(1, int(b.chords.size()));
        const double w = cell.width() / n;
        for (int c = 0; c < b.chords.size(); ++c) {
            const QRectF slot(cell.left() + 10 + c * w, cell.top(), w - 12, cell.height());
            const QString name = b.chords[c];
            p.setPen(b.pencil ? kPencil : kInk);
            if (name == "%") {
                // Simile mark: a slash between two dots.
                const QPointF c = cell.center() - QPointF(0, 6);
                p.setPen(QPen(kInk, 4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(c + QPointF(-9, 11), c + QPointF(9, -11));
                p.setPen(Qt::NoPen);
                p.setBrush(kInk);
                p.drawEllipse(c + QPointF(-9, -7), 3, 3);
                p.drawEllipse(c + QPointF(9, 7), 3, 3);
                continue;
            }
            QFont f = fitFont(serif(30, true, b.pencil), name, slot.width(), 40, 30, 14);
            f.setItalic(b.pencil);
            p.setFont(f);
            p.drawText(slot.adjusted(0, 0, 0, -18), Qt::AlignLeft | Qt::AlignVCenter, name);
            if (b.pencil)
                continue;
            // Roman numeral above, guide tone below, in pencil.
            // Darker inside the highlighted bar so the small text stays readable on yellow.
            p.setPen(i == cur ? QColor(0x4a, 0x42, 0x34) : kPencil);
            if (c < b.romans.size() && !b.romans[c].isEmpty()) {
                p.setFont(serif(13, false, true));
                p.drawText(QRectF(slot.left(), r.top() + 8, slot.width(), 18), Qt::AlignLeft, b.romans[c]);
            }
            if (showGuides && c < b.guides.size() && !b.guides[c].isEmpty()) {
                p.setFont(serif(13, false, true));
                p.drawText(QRectF(slot.left(), cell.bottom() - 20, slot.width(), 18), Qt::AlignLeft, b.guides[c]);
            }
        }

        // Beat slashes under the current bar.
        if (i == cur && !s_->isCountIn()) {
            const int bpb = s_->beatsPerBar();
            const double sw = (cell.width() - 20) / bpb;
            for (int k = 0; k < bpb; ++k) {
                const bool on = k == s_->beatInBar();
                p.setPen(QPen(on ? kRed : kPencil, on ? 3 : 1.4));
                const double x = cell.left() + 14 + k * sw;
                p.drawLine(QPointF(x, r.bottom() - 4), QPointF(x + 8, r.bottom() - 16));
            }
        }
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        for (int i = 0; i < bars_.size(); ++i)
            if (barRect(i).contains(e->position()) && onEditBar) {
                onEditBar(i);
                return;
            }
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        bool over = false;
        for (int i = 0; i < bars_.size() && !over; ++i)
            over = barRect(i).contains(e->position());
        setCursor(over && isProgression() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }

private:
    void buildProgression()
    {
        QVector<ProgressionStep> steps;
        int key = s_->practice.key;
        if (s_->isPlaying() && s_->hasChord() && !s_->current().progression.isEmpty()) {
            steps = s_->current().progression;
            key = s_->current().keyRoot;
        } else if (s_->practice.progression == kCustomProgression) {
            steps = parseProgression(s_->practice.customProgression).steps;
            key = 0;
        } else {
            steps = progressionTemplates().value(s_->practice.progression).steps;
        }
        if (steps.isEmpty())
            return;
        const QVector<theory::Chord> chords = progressionChords(steps, key);
        const QVector<GuideTone> guides = guideToneLine(chords);
        double pos = 0;
        for (int i = 0; i < steps.size(); ++i) {
            const int barIndex = int(pos + 1e-6);
            stepBar_ << barIndex;
            while (bars_.size() <= barIndex)
                bars_.push_back({});
            Bar& b = bars_[barIndex];
            b.chords << s_->name(chords[i]);
            b.concert << theory::chordName(chords[i]);
            b.romans << (s_->practice.progression == kCustomProgression ? QString()
                                                                         : romanNumeral(steps[i].offset, steps[i].quality));
            QString g;
            if (guides[i].intervalIndex >= 0) {
                const auto& q = theory::qualities()[chords[i].quality];
                g = theory::spellChordTone(chords[i].root + s_->transpose, q.intervals[guides[i].intervalIndex],
                                           q.degreeLabels[guides[i].intervalIndex], s_->sharps);
            }
            b.guides << g;
            if (!steps[i].section.isEmpty())
                b.section = steps[i].section;
            // Whole extra bars repeat the chord.
            for (int extra = 1; extra < int(steps[i].bars + 1e-6); ++extra)
                bars_.push_back({{"%"}, {}, {}, {}, {}, false});
            pos += steps[i].bars;
        }
    }

    void journalChord(const ChordEvent& e)
    {
        const int barsLong = std::max(1, (e.beats + s_->beatsPerBar() - 1) / s_->beatsPerBar());
        int start = 0;
        for (const auto& j : journal_)
            start += std::max(1, (j.beats + s_->beatsPerBar() - 1) / s_->beatsPerBar());
        journal_.push_back(e);
        journalStartBar_.push_back(start);
        Q_UNUSED(barsLong);
    }

    void buildJournal()
    {
        for (const ChordEvent& e : journal_) {
            const int barsLong = std::max(1, (e.beats + s_->beatsPerBar() - 1) / s_->beatsPerBar());
            const QString g = s_->tones(e.chord).size() > 1 ? [&] {
                QStringList gs;
                for (const auto& t : s_->tones(e.chord))
                    if (t.guide)
                        gs << t.name;
                return gs.join(" ");
            }()
                                                            : QString();
            bars_.push_back({{s_->name(e.chord)}, {theory::chordName(e.chord)}, {}, {g}, {}, false});
            for (int k = 1; k < barsLong; ++k)
                bars_.push_back({{"%"}, {}, {}, {}, {}, false});
        }
        if (s_->isPlaying() && s_->nextRevealed() && !s_->upcoming().isEmpty())
            bars_.push_back({{s_->name(s_->upcoming().first().chord)}, {}, {}, {}, {}, true});
        // Blank staff to write into.
        while (bars_.size() % 4 != 0 || bars_.size() < 8)
            bars_.push_back({{}, {}, {}, {}, {}, false});
    }

    Session* s_;
    QVector<Bar> bars_;
    QVector<int> stepBar_;
    QVector<ChordEvent> journal_;
    QVector<int> journalStartBar_;
    int serial_ = -1;
};

// ------------------------------------------------------------------ settings

// Selected items: dark ink with paper-coloured text, so they read on every platform theme.
const char* const kSelectionCss = R"(
QComboBox, QSpinBox, QAbstractSpinBox, QLineEdit, QPlainTextEdit, QTextEdit, QAbstractItemView, QListView,
QListWidget, QTableView, QTableWidget, QTreeView, QComboBox QAbstractItemView {
  selection-background-color: #1d1a16; selection-color: #f6f0e1; }
QComboBox QAbstractItemView { background: #fffdf6; color: #1d1a16; border: 1px solid #cfc4a8; outline: 0; }
QMenu { background: #fffdf6; color: #1d1a16; border: 1px solid #cfc4a8; }
QMenu::item:selected { background: #1d1a16; color: #f6f0e1; }
QToolTip { background: #1d1a16; color: #f6f0e1; border: none; padding: 4px; }
QAbstractSpinBox { padding-right: 22px; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { subcontrol-origin: border; width: 18px;
  background: #efe7d3; border-left: 1px solid #cfc4a8; }
QAbstractSpinBox::up-button { subcontrol-position: top right; border-bottom: 1px solid #cfc4a8;
  border-top-right-radius: 3px; }
QAbstractSpinBox::down-button { subcontrol-position: bottom right; border-bottom-right-radius: 3px; }
QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: #e2d6b8; }
QAbstractSpinBox::up-button:pressed, QAbstractSpinBox::down-button:pressed { background: #d8ceb4; }
QAbstractSpinBox::up-arrow { image: url(:/ui/arrow-up.png); width: 8px; height: 5px; }
QAbstractSpinBox::down-arrow { image: url(:/ui/arrow-down.png); width: 8px; height: 5px; }
QAbstractSpinBox::up-arrow:disabled, QAbstractSpinBox::up-arrow:off { image: url(:/ui/arrow-up-off.png); }
QAbstractSpinBox::down-arrow:disabled, QAbstractSpinBox::down-arrow:off { image: url(:/ui/arrow-down-off.png); }
)";

const char* const kDialogCss = R"(
QDialog { background: #f6f0e1; }
QTabWidget::pane { border: 1px solid #cfc4a8; background: #fbf7ec; top: -1px; }
QTabBar::tab { background: #efe7d3; border: 1px solid #cfc4a8; padding: 7px 16px; margin-right: 2px; color: #6a6253; }
QTabBar::tab:selected { background: #fbf7ec; color: #1d1a16; font-weight: bold; border-bottom-color: #fbf7ec; }
QLabel[note="1"] { color: #8a8478; font-style: italic; }
QComboBox, QSpinBox, QLineEdit, QPlainTextEdit, QListWidget { background: #fffdf6; border: 1px solid #cfc4a8;
  border-radius: 3px; padding: 3px 6px; }
QPushButton { background: #1d1a16; color: #f6f0e1; border: none; border-radius: 4px; padding: 6px 16px; font-weight: bold; }
QPushButton:hover { background: #b83228; }
QPushButton[flat="1"] { background: transparent; color: #b83228; padding: 4px 8px; }
QSlider::groove:horizontal { height: 4px; background: #d8ceb4; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #1d1a16; border-radius: 2px; }
QSlider::handle:horizontal { background: #b83228; width: 14px; margin: -6px 0; border-radius: 7px; }
)";

// Every option the classic window had, grouped into tabs. Changes apply live; sync() re-reads the
// session after the toolbar or a routine changes it.
class SettingsDialog : public QDialog {
public:
    SettingsDialog(Session* s, bool* showGuides, std::function<void()> changed, QWidget* parent)
        : QDialog(parent), s_(s), showGuides_(showGuides), changed_(std::move(changed))
    {
        setWindowTitle("Settings");
        setStyleSheet(QString(kDialogCss) + kSelectionCss);
        auto* v = new QVBoxLayout(this);
        auto* tabs = new QTabWidget;
        tabs->addTab(harmonyTab(), "Harmony");
        tabs->addTab(timeTab(), "Time");
        tabs->addTab(bandTab(), "Band");
        tabs->addTab(trainersTab(), "Trainers");
        tabs->addTab(instrumentTab(), "Instrument");
        v->addWidget(tabs);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
        v->addWidget(buttons);
        resize(520, 560);
        sync();
    }

    void sync()
    {
        for (auto& f : syncers_)
            f();
    }

private:
    void apply() { changed_(); }

    static QLabel* note(const QString& text)
    {
        auto* l = new QLabel(text);
        l->setProperty("note", "1");
        l->setWordWrap(true);
        return l;
    }

    QSpinBox* spin(int lo, int hi, std::function<int()> get, std::function<void(int)> set, const QString& suffix = {})
    {
        auto* sp = new QSpinBox;
        sp->setRange(lo, hi);
        sp->setSuffix(suffix);
        connect(sp, &QSpinBox::valueChanged, this, [this, set](int v) {
            set(v);
            apply();
        });
        syncers_ << [sp, get] {
            const QSignalBlocker b(sp);
            sp->setValue(get());
        };
        return sp;
    }

    QCheckBox* check(const QString& text, bool* target, const QString& tip = {})
    {
        auto* c = new QCheckBox(text);
        c->setToolTip(tip);
        connect(c, &QCheckBox::toggled, this, [this, target](bool on) {
            *target = on;
            apply();
        });
        syncers_ << [c, target] {
            const QSignalBlocker b(c);
            c->setChecked(*target);
        };
        return c;
    }

    QComboBox* combo(const QStringList& items, const QVector<int>& values, std::function<int()> get,
                     std::function<void(int)> set)
    {
        auto* cb = new QComboBox;
        for (int i = 0; i < items.size(); ++i)
            cb->addItem(items[i], values.value(i, i));
        connect(cb, &QComboBox::activated, this, [this, cb, set] {
            set(cb->currentData().toInt());
            apply();
        });
        syncers_ << [cb, get] {
            const QSignalBlocker b(cb);
            cb->setCurrentIndex(std::max(0, cb->findData(get())));
        };
        return cb;
    }

    QWidget* volume(float* target)
    {
        auto* w = new QWidget;
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        auto* sl = new QSlider(Qt::Horizontal);
        sl->setRange(0, 100);
        auto* pct = new QLabel;
        pct->setFixedWidth(40);
        connect(sl, &QSlider::valueChanged, this, [this, target, pct](int v) {
            *target = v / 100.0f;
            pct->setText(QString("%1%").arg(v));
            apply();
        });
        syncers_ << [sl, pct, target] {
            const QSignalBlocker b(sl);
            sl->setValue(int(std::lround(*target * 100)));
            pct->setText(QString("%1%").arg(sl->value()));
        };
        h->addWidget(sl, 1);
        h->addWidget(pct);
        return w;
    }

    QWidget* harmonyTab()
    {
        auto* w = new QWidget;
        auto* form = new QFormLayout(w);
        QStringList ivNames;
        QVector<int> ivValues;
        for (const auto& iv : intervals()) {
            ivNames << iv.name;
            ivValues << iv.semitones;
        }
        form->addRow("Round the keys by", combo(ivNames, ivValues, [this] { return s_->practice.cycleInterval; },
                                                [this](int v) { s_->practice.cycleInterval = v; }));
        form->addRow(note("Used when “round the keys” is ticked, and by the moving-chord exercise."));
        form->addRow("Each chord lasts",
                     spin(1, 16, [this] { return s_->practice.barsPerChord; }, [this](int v) { s_->practice.barsPerChord = v; },
                          " bar(s)"));
        form->addRow(note("For the one-chord, moving-chord and random exercises."));

        // Random chord qualities.
        auto* list = new QListWidget;
        list->setMaximumHeight(150);
        for (int q = 0; q < theory::qualities().size(); ++q) {
            auto* item = new QListWidgetItem(theory::qualities()[q].displayName, list);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setData(Qt::UserRole, q);
        }
        connect(list, &QListWidget::itemChanged, this, [this, list] {
            QVector<int> qs;
            for (int i = 0; i < list->count(); ++i)
                if (list->item(i)->checkState() == Qt::Checked)
                    qs << list->item(i)->data(Qt::UserRole).toInt();
            s_->practice.randomQualities = qs.size() == list->count() ? QVector<int>{} : qs;
            apply();
        });
        syncers_ << [this, list] {
            const QSignalBlocker b(list);
            for (int i = 0; i < list->count(); ++i) {
                const bool on = s_->practice.randomQualities.isEmpty() ||
                                s_->practice.randomQualities.contains(list->item(i)->data(Qt::UserRole).toInt());
                list->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
            }
        };
        form->addRow("Random chords use", list);

        // Custom tune text.
        auto* edit = new QPlainTextEdit;
        edit->setMaximumHeight(90);
        edit->setPlaceholderText("Dm7 G7 | Cmaj7 | % |");
        syncers_ << [this, edit] {
            if (!edit->hasFocus())
                edit->setPlainText(s_->practice.customProgression);
        };
        auto* status = note("“|” separates bars, chords in a bar share it, “%” repeats a bar, “A:” marks a section.");
        auto* use = new QPushButton("Play this tune");
        connect(use, &QPushButton::clicked, this, [this, edit, status] {
            const ParseResult r = parseProgression(edit->toPlainText());
            if (!r.error.isEmpty()) {
                status->setText("Couldn't read that: " + r.error);
                return;
            }
            s_->practice.customProgression = edit->toPlainText();
            s_->practice.customName = "My Tune";
            s_->practice.progression = kCustomProgression;
            if (s_->practice.mode != Mode::CycledProgression)
                s_->practice.mode = Mode::FixedProgression;
            status->setText("Loaded. Click any bar on the page to change it.");
            apply();
        });
        form->addRow("Write a tune", edit);
        form->addRow(status);
        form->addRow("", use);
        return w;
    }

    QWidget* timeTab()
    {
        auto* w = new QWidget;
        auto* form = new QFormLayout(w);
        auto* meter = new QWidget;
        auto* mh = new QHBoxLayout(meter);
        mh->setContentsMargins(0, 0, 0, 0);
        mh->addWidget(spin(1, 15, [this] { return s_->timing.beatsPerBar; },
                           [this](int v) {
                               s_->timing.beatsPerBar = v;
                               s_->timing.grouping.clear();
                           }));
        mh->addWidget(new QLabel("/"));
        mh->addWidget(combo({"4", "8"}, {4, 8}, [this] { return s_->timing.beatUnit; },
                            [this](int v) {
                                s_->timing.beatUnit = v;
                                s_->timing.grouping.clear();
                            }));
        mh->addStretch(1);
        form->addRow("Time signature", meter);

        auto* grouping = new QLineEdit;
        grouping->setPlaceholderText("default, e.g. 2+2+3");
        connect(grouping, &QLineEdit::editingFinished, this, [this, grouping] {
            s_->timing.grouping = parseGrouping(grouping->text(), s_->timing.beatsPerBar);
            apply();
        });
        syncers_ << [this, grouping] {
            if (grouping->hasFocus())
                return;
            QStringList parts;
            for (int g : s_->timing.grouping)
                parts << QString::number(g);
            grouping->setText(parts.join('+'));
        };
        form->addRow("Accent grouping", grouping);
        form->addRow(note("How odd meters are felt, e.g. 7/8 as 2+2+3. Leave empty for the default."));

        auto* swing = new QWidget;
        auto* sh = new QHBoxLayout(swing);
        sh->setContentsMargins(0, 0, 0, 0);
        auto* sl = new QSlider(Qt::Horizontal);
        sl->setRange(50, 75);
        auto* lbl = new QLabel;
        lbl->setFixedWidth(70);
        connect(sl, &QSlider::valueChanged, this, [this, lbl](int v) {
            s_->timing.swing = v / 100.0;
            lbl->setText(v <= 50 ? "straight" : QString("%1%").arg(v));
            apply();
        });
        syncers_ << [this, sl, lbl] {
            const QSignalBlocker b(sl);
            sl->setValue(int(std::lround(s_->timing.swing * 100)));
            lbl->setText(sl->value() <= 50 ? "straight" : QString("%1%").arg(sl->value()));
        };
        sh->addWidget(sl, 1);
        sh->addWidget(lbl);
        form->addRow("Swing", swing);
        form->addRow("Count-in", spin(0, 4, [this] { return s_->timing.countInBars; },
                                      [this](int v) { s_->timing.countInBars = v; }, " bar(s)"));
        return w;
    }

    QWidget* bandTab()
    {
        auto* w = new QWidget;
        auto* form = new QFormLayout(w);
        form->addRow("Master", volume(&s_->mix.master));
        form->addRow("Piano", volume(&s_->mix.chords));
        form->addRow("Bass", volume(&s_->mix.bass));
        form->addRow("Drums", volume(&s_->mix.drums));
        form->addRow("Click", volume(&s_->mix.click));
        form->addRow("Melody / guide tones", volume(&s_->mix.melody));
        form->addRow(note("The toolbar’s feel sets the three below at once. Change them here to mix your own."));
        form->addRow("Piano comping",
                     combo({"Sustained", "Quarter notes", "Charleston", "Random stabs", "Off", "Bossa", "Funk", "Waltz"},
                           {0, 1, 2, 3, 4, 5, 6, 7}, [this] { return int(s_->mix.comp); },
                           [this](int v) { s_->mix.comp = CompStyle(v); }));
        form->addRow("Bass line", combo({"Roots", "Root & fifth", "Walking", "Off"}, {0, 1, 2, 3},
                                        [this] { return int(s_->mix.bassStyle); },
                                        [this](int v) { s_->mix.bassStyle = BassStyle(v); }));
        form->addRow("Drums", combo({"Off", "Swing", "Straight", "Bossa", "Funk"}, {0, 1, 2, 3, 4},
                                    [this] { return int(s_->mix.drumStyle); },
                                    [this](int v) { s_->mix.drumStyle = DrumStyle(v); }));
        return w;
    }

    QWidget* trainersTab()
    {
        auto* w = new QWidget;
        auto* form = new QFormLayout(w);
        form->addRow(check("Trade with the band (call && response)", &s_->trainer.callResponse,
                           "The band plays a phrase, then you answer it"));
        form->addRow("Phrase length", spin(1, 8, [this] { return s_->trainer.callBars; },
                                           [this](int v) { s_->trainer.callBars = v; }, " bar(s)"));
        form->addRow(check("Tempo ramp", &s_->trainer.enabled, "Gradually speeds up while you play"));
        form->addRow("Add", spin(1, 20, [this] { return s_->trainer.step; }, [this](int v) { s_->trainer.step = v; }, " BPM"));
        form->addRow("Every", spin(1, 64, [this] { return s_->trainer.everyBars; },
                                   [this](int v) { s_->trainer.everyBars = v; }, " bars"));
        form->addRow("Up to", spin(40, 400, [this] { return s_->trainer.maxBpm; },
                                   [this](int v) { s_->trainer.maxBpm = v; }, " BPM"));
        form->addRow(check("Gap trainer: the band drops out, you keep time", &s_->mix.gapEnabled));
        form->addRow("Play for", spin(1, 16, [this] { return s_->mix.gapPlayBars; },
                                      [this](int v) { s_->mix.gapPlayBars = v; }, " bar(s)"));
        form->addRow("Then silent for", spin(1, 16, [this] { return s_->mix.gapMuteBars; },
                                             [this](int v) { s_->mix.gapMuteBars = v; }, " bar(s)"));
        form->addRow("Guide tones", combo({"Hidden", "Pencilled in", "Pencilled in and played"}, {0, 1, 2},
                                          [this] { return s_->trainer.playGuideTones ? 2 : *showGuides_ ? 1 : 0; },
                                          [this](int v) {
                                              *showGuides_ = v > 0;
                                              s_->trainer.playGuideTones = v == 2;
                                          }));
        return w;
    }

    QWidget* instrumentTab()
    {
        auto* w = new QWidget;
        auto* form = new QFormLayout(w);
        QStringList names;
        QVector<int> values;
        for (const auto& ins : instruments()) {
            names << ins.name;
            values << ins.transpose;
        }
        form->addRow("I play a", combo(names, values, [this] { return s_->transpose; }, [this](int v) { s_->transpose = v; }));
        form->addRow(note("Chords and keys are written for your instrument; the band still sounds in concert pitch."));
        form->addRow(check("Spell with sharps", &s_->sharps));
        return w;
    }

    Session* s_;
    bool* showGuides_;
    std::function<void()> changed_;
    QVector<std::function<void()>> syncers_;
};

// ------------------------------------------------------------------ today's routine

// The plan, as an index card: what you'll do today and why. Pick a length from 5 minutes to 2 hours.
class RoutineDialog : public QDialog {
public:
    RoutineDialog(Session* s, QWidget* parent) : QDialog(parent), s_(s)
    {
        setWindowTitle("Today's routine");
        setStyleSheet(QString(kDialogCss) + kSelectionCss);
        auto* outer = new QVBoxLayout(this);
        outer->setContentsMargins(28, 22, 28, 22);

        auto* head = new QHBoxLayout;
        auto* title = new QLabel("Today's routine");
        title->setFont(serif(30, true));
        head->addWidget(title);
        head->addStretch(1);
        auto* lengthLabel = new QLabel("Length");
        lengthLabel->setFont(serif(14, false, true));
        head->addWidget(lengthLabel);
        length_ = new QSpinBox;
        length_->setObjectName("routineLength");
        length_->setRange(kMinRoutineMinutes, kMaxRoutineMinutes);
        length_->setSingleStep(5);
        length_->setSuffix(" min");
        length_->setToolTip("How long today's routine lasts: 5 minutes to 2 hours. Longer routines get more exercises.");
        length_->setValue(QSettings().value("leadsheet/routineMinutes", 15).toInt());
        connect(length_, &QSpinBox::valueChanged, this, [this](int v) {
            QSettings().setValue("leadsheet/routineMinutes", v);
            build();
        });
        head->addWidget(length_);
        outer->addLayout(head);

        sub_ = new QLabel;
        sub_->setFont(serif(14, false, true));
        sub_->setWordWrap(true);
        outer->addWidget(sub_);
        outer->addSpacing(8);

        // Long routines have up to 12 exercises, so the list scrolls.
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* listHost = new QWidget;
        listHost->setObjectName("routineList");
        listHost->setStyleSheet("#routineList { background: transparent; }");
        scroll->viewport()->setStyleSheet("background: transparent;");
        list_ = new QVBoxLayout(listHost);
        list_->setContentsMargins(0, 0, 6, 0);
        scroll->setWidget(listHost);
        outer->addWidget(scroll, 1);

        auto* h = new QHBoxLayout;
        auto* shuffle = new QPushButton("↻ Shuffle");
        shuffle->setProperty("flat", "1");
        connect(shuffle, &QPushButton::clicked, this, [this] {
            seed_ = QRandomGenerator::global()->generate();
            build();
        });
        h->addWidget(shuffle);
        h->addStretch(1);
        auto* cancel = new QPushButton("Not now");
        cancel->setProperty("flat", "1");
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        h->addWidget(cancel);
        start_ = new QPushButton;
        start_->setObjectName("startRoutine");
        connect(start_, &QPushButton::clicked, this, &QDialog::accept);
        h->addWidget(start_);
        outer->addLayout(h);

        build();
        resize(600, 520);
    }

    QVector<Exercise> plan;

private:
    // Rebuilds the plan for the current length. The same seed gives the same choices, so changing the
    // length keeps the plan recognisable; Shuffle picks a new seed.
    void build()
    {
        while (auto* item = list_->takeAt(0)) {
            if (item->widget())
                delete item->widget();
            delete item;
        }
        const PracticeSummary sum = summarize(s_->log().sessions(), QDate::currentDate());
        QRandomGenerator rng(seed_);
        plan = buildRoutine(sum, rng, length_->value());
        int total = 0;
        for (const auto& e : plan)
            total += e.minutes;

        int keys = 0;
        for (int k : sum.weekKeySeconds)
            keys += k > 0;
        QStringList stats;
        stats << (sum.streakDays > 0 ? QString("%1-day streak").arg(sum.streakDays) : QString("No streak yet"));
        stats << QString("%1 this week").arg(formatDuration(sum.weekSeconds));
        stats << QString("%1 of 12 keys").arg(keys);
        sub_->setText(QString("%1 of practice around %2, your least-practised key.   %3")
                          .arg(formatMinutes(total))
                          .arg(s_->note(plan.first().practice.key))
                          .arg(stats.join(" · ")));

        for (int i = 0; i < plan.size(); ++i) {
            auto* row = new QLabel(QString("<table width='100%'><tr><td width='34' valign='top' style='font-size:22px;"
                                           "font-weight:bold;color:#b83228'>%1.</td><td><b style='font-size:16px'>%2</b><br>"
                                           "<i style='color:#6a6253'>%3</i></td><td align='right' valign='top'>%4 min</td>"
                                           "</tr></table>")
                                       .arg(i + 1)
                                       .arg(plan[i].title.toHtmlEscaped(), plan[i].goal.toHtmlEscaped())
                                       .arg(plan[i].minutes));
            row->setWordWrap(true);
            row->setStyleSheet("border-top: 1px solid #d8ceb4; padding: 8px 0;");
            list_->addWidget(row);
        }
        list_->addStretch(1);
        start_->setText(QString("Start  (%1)").arg(formatMinutes(total)));
    }

    Session* s_;
    QSpinBox* length_;
    QLabel* sub_;
    QVBoxLayout* list_;
    QPushButton* start_;
    quint32 seed_ = QRandomGenerator::global()->generate();
};

// ------------------------------------------------------------------ window

class LeadSheetWindow : public QMainWindow {
public:
    LeadSheetWindow()
    {
        setWindowTitle("Improv Toolkit");
        qApp->setStyle(QStyleFactory::create("Fusion"));
        QPalette pal;
        pal.setColor(QPalette::Window, QColor(0xe9, 0xe1, 0xcd));
        pal.setColor(QPalette::WindowText, kInk);
        pal.setColor(QPalette::Base, kPaper);
        pal.setColor(QPalette::Text, kInk);
        pal.setColor(QPalette::Button, QColor(0xf1, 0xea, 0xd8));
        pal.setColor(QPalette::ButtonText, kInk);
        pal.setColor(QPalette::Highlight, kInk);
        pal.setColor(QPalette::HighlightedText, kPaper);
        pal.setColor(QPalette::AlternateBase, QColor(0xef, 0xe7, 0xd3));
        pal.setColor(QPalette::PlaceholderText, kPencil);
        pal.setColor(QPalette::ToolTipBase, kInk);
        pal.setColor(QPalette::ToolTipText, kPaper);
        pal.setColor(QPalette::Link, kRed);
        qApp->setPalette(pal);
        // One rule for selected items everywhere (popups, lists, tables, text, menus): dark ink, paper text.
        qApp->setStyleSheet(kSelectionCss);

        s_ = new Session(this);
        s_->practice.mode = Mode::FixedProgression;
        s_->practice.progression = 0;
        applyFeel(*s_, 0);
        {
            QSettings st;
            st.beginGroup("leadsheet");
            s_->load(st);
            showGuides_ = st.value("showGuides", true).toBool();
        }

        sheet_ = new Sheet(s_);
        sheet_->showGuides = showGuides_;
        auto* scroll = new QScrollArea;
        scroll->setWidget(sheet_);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setStyleSheet("QScrollArea { background: #e9e1cd; }");
        auto* central = new QWidget;
        auto* cv = new QVBoxLayout(central);
        cv->setContentsMargins(0, 0, 0, 0);
        cv->setSpacing(0);
        cv->addWidget(buildBanner());
        cv->addWidget(scroll, 1);
        setCentralWidget(central);
        sheet_->onEditBar = [this](int bar) { editBar(bar); };
        buildToolbar();

        connect(s_, &Session::chordChanged, this, &LeadSheetWindow::refreshTitle);
        connect(s_, &Session::tempoChanged, this, [this](double bpm) {
            const QSignalBlocker b(tempo_);
            tempo_->setValue(int(bpm));
            refreshTitle();
        });
        connect(s_, &Session::started, this, [this] {
            play_->setText("■  Stop");
            bannerPause_->setText("Pause");
        });
        connect(s_, &Session::stopped, this, [this](const QString& m) {
            play_->setText("▶  Play");
            bannerPause_->setText("Resume");
            if (!m.isEmpty())
                statusLabel_->setText(m + ".");
        });
        connect(s_, &Session::error, this, [this](const QString& m) { statusLabel_->setText(m); });

        tick_.setInterval(200);
        connect(&tick_, &QTimer::timeout, this, &LeadSheetWindow::onTick);

        changed();
        resize(1100, 820);
    }

protected:
    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->key() == Qt::Key_Space) {
            s_->toggle();
            return;
        }
        QMainWindow::keyPressEvent(e);
    }
    void closeEvent(QCloseEvent* e) override
    {
        s_->stop();
        if (inRoutine())
            restoreAfterRoutine();
        QSettings st;
        st.beginGroup("leadsheet");
        s_->save(st);
        st.setValue("showGuides", showGuides_);
        QMainWindow::closeEvent(e);
    }

private:
    // ------------------------------------------------------------ toolbar

    void buildToolbar()
    {
        const QString css = toolbarCss();
        auto* tb = new QToolBar;
        addToolBar(Qt::TopToolBarArea, tb);
        tb->setMovable(false);
        tb->setStyleSheet(css);
        auto label = [&](const QString& t) { tb->addWidget(new QLabel(t)); };

        play_ = new QPushButton("▶  Play");
        play_->setFocusPolicy(Qt::NoFocus);
        connect(play_, &QPushButton::clicked, s_, &Session::toggle);
        tb->addWidget(play_);
        tb->addSeparator();

        label("Tune");
        tune_ = new QComboBox;
        for (int i = 0; i < progressionTemplates().size(); ++i)
            tune_->addItem(progressionTemplates()[i].name, QVariant::fromValue(QPoint(Progression, i)));
        tune_->addItem("My Tune (click bars to write it)", QVariant::fromValue(QPoint(Progression, kCustomProgression)));
        tune_->insertSeparator(tune_->count());
        tune_->addItem("Exercise: vamp on one chord", QVariant::fromValue(QPoint(OneChord, 0)));
        tune_->addItem("Exercise: one chord round the keys", QVariant::fromValue(QPoint(MovingChord, 0)));
        tune_->addItem("Exercise: random changes", QVariant::fromValue(QPoint(RandomChanges, 0)));
        tune_->addItem("Exercise: dealer's choice", QVariant::fromValue(QPoint(Dealer, 0)));
        tune_->setFocusPolicy(Qt::NoFocus);
        connect(tune_, &QComboBox::activated, this, [this] {
            const QPoint d = tune_->currentData().toPoint();
            switch (TuneKind(d.x())) {
            case Progression:
                s_->practice.progression = d.y();
                s_->practice.mode = cycle_->isChecked() ? Mode::CycledProgression : Mode::FixedProgression;
                break;
            case OneChord: s_->practice.mode = Mode::FixedChord; break;
            case MovingChord: s_->practice.mode = Mode::CycledChord; break;
            case RandomChanges: s_->practice.mode = Mode::RandomChord; break;
            case Dealer: s_->deal(); break;
            }
            changed();
        });
        tb->addWidget(tune_);

        quality_ = new QComboBox;
        for (const auto& q : theory::qualities())
            quality_->addItem(q.displayName);
        quality_->setFocusPolicy(Qt::NoFocus);
        connect(quality_, &QComboBox::activated, this, [this](int i) {
            s_->practice.quality = i;
            changed();
        });
        qualityAction_ = tb->addWidget(quality_);

        keyLabel_ = tb->addWidget(new QLabel("in"));
        key_ = new QComboBox;
        key_->setFocusPolicy(Qt::NoFocus);
        connect(key_, &QComboBox::activated, this, [this] {
            s_->practice.key = key_->currentData().toInt();
            changed();
        });
        keyAction_ = tb->addWidget(key_);

        cycle_ = new QCheckBox("round the keys");
        cycle_->setFocusPolicy(Qt::NoFocus);
        cycle_->setToolTip("After each chorus, move the tune to a new key (Settings → Harmony to choose how)");
        connect(cycle_, &QCheckBox::toggled, this, [this](bool on) {
            if (s_->practice.mode == Mode::FixedProgression || s_->practice.mode == Mode::CycledProgression)
                s_->practice.mode = on ? Mode::CycledProgression : Mode::FixedProgression;
            changed();
        });
        cycleAction_ = tb->addWidget(cycle_);
        tb->addSeparator();

        label("♩ =");
        tempo_ = new QSpinBox;
        tempo_->setRange(30, 400);
        connect(tempo_, &QSpinBox::valueChanged, this, [this](int v) {
            s_->timing.bpm = v;
            changed();
        });
        tb->addWidget(tempo_);

        feel_ = new QComboBox;
        for (const auto& f : feels())
            feel_->addItem(f.name);
        feel_->addItem("Custom mix");
        feel_->setFocusPolicy(Qt::NoFocus);
        connect(feel_, &QComboBox::activated, this, [this](int i) {
            if (i >= feels().size()) {
                openSettings();
                return;
            }
            applyFeel(*s_, i);
            if (QString(feels()[i].name) == "Waltz") {
                s_->timing.beatsPerBar = 3;
                s_->timing.beatUnit = 4;
            } else if (s_->timing.beatsPerBar == 3) {
                s_->timing.beatsPerBar = 4;
            }
            s_->timing.grouping.clear();
            changed();
        });
        tb->addWidget(feel_);

        addToolBarBreak();
        tb = new QToolBar;
        tb->setMovable(false);
        tb->setStyleSheet(css);
        addToolBar(Qt::TopToolBarArea, tb);

        auto* routine = new QPushButton("☰  Today's routine");
        routine->setObjectName("routineButton");
        routine->setFocusPolicy(Qt::NoFocus);
        routine->setToolTip("A practice plan from 5 minutes to 2 hours, built from your practice log");
        routine->setStyleSheet("background: #b83228;");
        connect(routine, &QPushButton::clicked, this, &LeadSheetWindow::openRoutine);
        tb->addWidget(routine);
        tb->addSeparator();

        label("Pencil in");
        guides_ = new QCheckBox("guide tones");
        guides_->setFocusPolicy(Qt::NoFocus);
        guides_->setToolTip("Pencil the 3rd/7th line under each chord (Settings → Trainers to hear it too)");
        connect(guides_, &QCheckBox::toggled, this, [this](bool on) {
            showGuides_ = on;
            if (!on)
                s_->trainer.playGuideTones = false;
            changed();
        });
        tb->addWidget(guides_);

        call_ = new QCheckBox("trade 2s");
        call_->setFocusPolicy(Qt::NoFocus);
        call_->setToolTip("Call and response: the band plays a phrase, you answer it");
        connect(call_, &QCheckBox::toggled, this, [this](bool on) {
            s_->trainer.callResponse = on;
            changed();
        });
        tb->addWidget(call_);

        instrument_ = new QComboBox;
        for (const auto& ins : instruments())
            instrument_->addItem(QString(ins.name).section(' ', 0, 0) + " part", ins.transpose);
        instrument_->setFocusPolicy(Qt::NoFocus);
        connect(instrument_, &QComboBox::activated, this, [this] {
            s_->transpose = instrument_->currentData().toInt();
            changed();
        });
        tb->addWidget(instrument_);

        auto* spacer = new QWidget;
        spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        tb->addWidget(spacer);
        statusLabel_ = new QLabel;
        tb->addWidget(statusLabel_);

        auto* log = new QPushButton("Practice log");
        log->setFocusPolicy(Qt::NoFocus);
        connect(log, &QPushButton::clicked, this, [this] {
            if (!history_)
                history_ = new HistoryDialog(&s_->log(), this);
            history_->refresh(s_->transpose, s_->sharps);
            history_->show();
            history_->raise();
        });
        tb->addWidget(log);

        auto* settings = new QPushButton("⚙  Settings");
        settings->setObjectName("settingsButton");
        settings->setFocusPolicy(Qt::NoFocus);
        connect(settings, &QPushButton::clicked, this, &LeadSheetWindow::openSettings);
        tb->addWidget(settings);
    }

    static QString toolbarCss()
    {
        return "QToolBar { background: #efe7d3; border: none; border-bottom: 1px solid #cfc4a8; padding: 6px 14px; spacing: 10px; }"
               "QLabel { color: #6a6253; font-style: italic; }"
               "QPushButton { background: #1d1a16; color: #f6f0e1; border: none; border-radius: 4px;"
               "  padding: 7px 18px; font-weight: bold; }"
               "QPushButton:hover { background: #b83228; }"
               "QComboBox, QSpinBox { background: #f6f0e1; border: 1px solid #cfc4a8; border-radius: 3px;"
               "  padding: 4px 8px; selection-background-color: #1d1a16; selection-color: #f6f0e1; }"
               + QString(kSelectionCss);
    }

    void openSettings()
    {
        if (!settings_)
            settings_ = new SettingsDialog(s_, &showGuides_, [this] { changed(); }, this);
        settings_->sync();
        settings_->show();
        settings_->raise();
        settings_->activateWindow();
    }

    // Brings every control in line with the session (after settings, routines or loading).
    void changed()
    {
        s_->apply();
        sheet_->showGuides = showGuides_;
        {
            const QSignalBlocker b(key_);
            key_->clear();
            for (int k = 0; k < 12; ++k)
                key_->addItem(s_->note(k), k);
            key_->setCurrentIndex(s_->practice.key);
        }
        const Mode m = s_->practice.mode;
        const bool prog = m == Mode::FixedProgression || m == Mode::CycledProgression;
        qualityAction_->setVisible(m == Mode::FixedChord || m == Mode::CycledChord);
        keyLabel_->setVisible(m != Mode::RandomChord && m != Mode::DealersChoice);
        keyAction_->setVisible(m != Mode::RandomChord && m != Mode::DealersChoice);
        cycleAction_->setVisible(prog);
        {
            const QSignalBlocker b1(quality_), b2(cycle_), b3(tempo_), b4(feel_), b5(tune_), b6(guides_), b7(call_),
                b8(instrument_);
            quality_->setCurrentIndex(s_->practice.quality);
            cycle_->setChecked(m == Mode::CycledProgression);
            tempo_->setValue(int(s_->isPlaying() ? s_->bpm() : s_->timing.bpm));
            const int f = feelIndex(*s_);
            feel_->setCurrentIndex(f >= 0 ? f : feel_->count() - 1);
            QPoint want(Progression, s_->practice.progression);
            if (m == Mode::FixedChord)
                want = QPoint(OneChord, 0);
            else if (m == Mode::CycledChord)
                want = QPoint(MovingChord, 0);
            else if (m == Mode::RandomChord)
                want = QPoint(RandomChanges, 0);
            else if (m == Mode::DealersChoice)
                want = QPoint(Dealer, 0);
            tune_->setCurrentIndex(std::max(0, tune_->findData(QVariant::fromValue(want))));
            guides_->setChecked(showGuides_);
            call_->setChecked(s_->trainer.callResponse);
            instrument_->setCurrentIndex(std::max(0, instrument_->findData(s_->transpose)));
        }
        if (settings_ && settings_->isVisible())
            settings_->sync();
        refreshTitle();
    }

    void refreshTitle()
    {
        const Mode m = s_->practice.mode;
        QString title = s_->materialName();
        if (m == Mode::DealersChoice)
            title = "Dealer's Choice";
        else if (m == Mode::RandomChord)
            title = "Random Changes";
        else if (inRoutine())
            title = plan_[index_].title;
        sheet_->title = title;
        const int f = feelIndex(*s_);
        QString sub = QString("%1  (♩ = %2)").arg(f >= 0 ? feels()[f].name : "Medium").arg(int(s_->isPlaying() ? s_->bpm() : s_->timing.bpm));
        if (m == Mode::DealersChoice)
            sub = s_->dealDescription().section('\n', 0, 0);
        else if (s_->timing.beatsPerBar != 4 || s_->timing.beatUnit != 4)
            sub += QString("  in %1/%2").arg(s_->timing.beatsPerBar).arg(s_->timing.beatUnit);
        if (s_->transpose != 0)
            sub += "  ·  " + instrument_->currentText();
        sheet_->subtitle = sub;
        sheet_->rebuild();
    }

    void editBar(int bar)
    {
        if (!sheet_->isProgression())
            return;
        QStringList bars = sheet_->barTexts();
        bool ok = false;
        const QString text = QInputDialog::getText(
            this, "Rewrite bar", QString("Bar %1: chords, in concert pitch (e.g. \"Dm7 G7\", or %% to repeat)").arg(bar + 1),
            QLineEdit::Normal, bars.value(bar), &ok);
        if (!ok)
            return;
        bars[bar] = text.trimmed().isEmpty() ? "%" : text.trimmed();
        const QString custom = bars.join(" | ") + " |";
        const ParseResult parsed = parseProgression(custom);
        if (!parsed.error.isEmpty()) {
            statusLabel_->setText("Couldn't read that: " + parsed.error);
            return;
        }
        s_->practice.progression = kCustomProgression;
        s_->practice.customProgression = custom;
        s_->practice.customName = "My Tune";
        statusLabel_->setText("Edited. The band picks it up at the next chord.");
        changed();
    }

    // ------------------------------------------------------------ routine

    // An index card pinned above the page while a routine runs.
    QWidget* buildBanner()
    {
        banner_ = new QFrame;
        banner_->setObjectName("banner");
        banner_->setStyleSheet("#banner { background: #fffdf4; border-bottom: 2px solid #b83228; }"
                               "QLabel { color: #1d1a16; }"
                               "QPushButton { background: transparent; color: #b83228; border: 1px solid #d8ceb4;"
                               "  border-radius: 4px; padding: 5px 14px; font-weight: bold; }"
                               "QPushButton:hover { background: #f3e6d0; }");
        auto* h = new QHBoxLayout(banner_);
        h->setContentsMargins(70, 12, 70, 12);
        auto* text = new QVBoxLayout;
        bannerTitle_ = new QLabel;
        bannerTitle_->setFont(serif(18, true));
        text->addWidget(bannerTitle_);
        bannerGoal_ = new QLabel;
        bannerGoal_->setFont(serif(15, false, true));
        bannerGoal_->setWordWrap(true);
        text->addWidget(bannerGoal_);
        h->addLayout(text, 1);
        bannerClock_ = new QLabel;
        bannerClock_->setFont(serif(30, true));
        bannerClock_->setStyleSheet("color: #b83228;");
        h->addWidget(bannerClock_);
        h->addSpacing(16);
        bannerPause_ = new QPushButton("Pause");
        bannerPause_->setFocusPolicy(Qt::NoFocus);
        connect(bannerPause_, &QPushButton::clicked, s_, &Session::toggle);
        h->addWidget(bannerPause_);
        bannerSkip_ = new QPushButton("Skip →");
        bannerSkip_->setFocusPolicy(Qt::NoFocus);
        connect(bannerSkip_, &QPushButton::clicked, this, &LeadSheetWindow::nextExercise);
        h->addWidget(bannerSkip_);
        bannerEnd_ = new QPushButton("End");
        bannerEnd_->setFocusPolicy(Qt::NoFocus);
        connect(bannerEnd_, &QPushButton::clicked, this, [this] {
            if (inRoutine())
                finishRoutine();
            else
                banner_->hide();
        });
        h->addWidget(bannerEnd_);
        banner_->hide();
        return banner_;
    }

    bool inRoutine() const { return index_ >= 0 && index_ < plan_.size(); }

    void openRoutine()
    {
        if (inRoutine()) {
            statusLabel_->setText("A routine is already running.");
            return;
        }
        RoutineDialog dlg(s_, this);
        if (dlg.exec() != QDialog::Accepted)
            return;
        startRoutine(dlg.plan);
    }

    void startRoutine(const QVector<Exercise>& plan)
    {
        saved_ = {s_->practice, s_->timing, s_->mix, s_->trainer};
        s_->stop();
        plan_ = plan;
        index_ = -1;
        done_.clear();
        routineClock_.start();
        nextExercise();
    }

    void nextExercise()
    {
        if (!inRoutine() && index_ >= 0)
            return;
        if (index_ >= 0)
            done_ << plan_[index_].title;
        s_->stop();
        if (++index_ >= plan_.size()) {
            finishRoutine();
            return;
        }
        const Exercise& e = plan_[index_];
        loadExercise(*s_, e);
        if (e.guideTones)
            showGuides_ = true;
        remainingMs_ = qint64(e.minutes) * 60000;
        bannerTitle_->setText(QString("Exercise %1 of %2:  %3").arg(index_ + 1).arg(plan_.size()).arg(e.title));
        bannerGoal_->setText(e.goal);
        bannerPause_->show();
        bannerSkip_->show();
        bannerEnd_->setText("End");
        banner_->show();
        changed();
        s_->start();
        lastTick_.start();
        tick_.start();
        onTick();
    }

    void onTick()
    {
        const qint64 dt = lastTick_.restart();
        if (!inRoutine())
            return;
        if (s_->isPlaying())
            remainingMs_ -= dt;
        const qint64 secs = std::max<qint64>(0, (remainingMs_ + 999) / 1000);
        bannerClock_->setText(QString("%1:%2").arg(secs / 60).arg(secs % 60, 2, 10, QChar('0')));
        if (remainingMs_ <= 0)
            nextExercise();
    }

    void restoreAfterRoutine()
    {
        s_->practice = saved_.practice;
        s_->timing = saved_.timing;
        s_->mix = saved_.mix;
        s_->trainer = saved_.trainer;
    }

    void finishRoutine()
    {
        if (inRoutine() && s_->isPlaying())
            done_ << plan_[index_].title;
        s_->stop();
        tick_.stop();
        index_ = -1;
        restoreAfterRoutine();
        const int secs = int(routineClock_.elapsed() / 1000);
        bannerTitle_->setText(done_.isEmpty() ? "Routine ended." : "Routine done. Nice work.");
        bannerGoal_->setText(done_.isEmpty() ? QString("Nothing finished this time.")
                                             : QString("%1 · %2. It's in your practice log.")
                                                   .arg(formatDuration(secs), done_.join(" · ")));
        bannerClock_->setText("✓");
        bannerPause_->hide();
        bannerSkip_->hide();
        bannerEnd_->setText("Close");
        changed();
    }

    struct Saved {
        PracticeSettings practice;
        TimingSettings timing;
        MixSettings mix;
        TrainerSettings trainer;
    };

    Session* s_;
    Sheet* sheet_;
    bool showGuides_ = true;
    QPushButton* play_;
    QComboBox *tune_, *quality_, *key_, *feel_, *instrument_;
    QAction *qualityAction_, *keyLabel_, *keyAction_, *cycleAction_;
    QCheckBox *cycle_, *guides_, *call_;
    QSpinBox* tempo_;
    QLabel* statusLabel_;
    SettingsDialog* settings_ = nullptr;
    HistoryDialog* history_ = nullptr;

    QFrame* banner_;
    QLabel *bannerTitle_, *bannerGoal_, *bannerClock_;
    QPushButton *bannerPause_, *bannerSkip_, *bannerEnd_;
    QVector<Exercise> plan_;
    QStringList done_;
    int index_ = -1;
    qint64 remainingMs_ = 0;
    QElapsedTimer lastTick_, routineClock_;
    QTimer tick_;
    Saved saved_;
};

} // namespace

QMainWindow* createLeadSheetWindow() { return new LeadSheetWindow; }

} // namespace designs
