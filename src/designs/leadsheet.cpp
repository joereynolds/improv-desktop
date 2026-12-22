// Design 2, "Lead Sheet": looks like a page from a fake book. The chart *is* the interface: the bar
// you're in is highlighted like a pencil mark, guide tones are pencilled under the chords, and clicking
// any bar lets you rewrite it. Chord-only modes write the chart as they go, like a pianist sketching.
// Today's routine (from the Coach design) runs on the same page with a countdown card on top.
#include "designs.h"

#include <optional>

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
#include <QFontDatabase>
#include <QHash>
#include <climits>
#include <cmath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyleFactory>
#include <QStyleHints>
#include <QGuiApplication>
#include <QTimer>
#include <QToolBar>
#include <QButtonGroup>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QScreen>
#include <QStyledItemDelegate>
#include <QUrl>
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
#include "scales.h"
#include "setlist.h"
#include "songs.h"

namespace designs {
namespace {

// ------------------------------------------------------------------ theme

// Colours for painting. The light theme is a cream fake-book page; the dark theme is the same page by
// lamplight. applyTheme() rewrites these, so always read them at paint time.
QColor kPaper, kInk, kPencil, kHighlight, kRed;
QColor kHover;         // list row under the mouse
QColor kSelDetail;     // secondary text on a selected (ink) row
QColor kCurrentPencil; // pencilled text inside the highlighted bar
QColor kGrain;         // faint paper lines
int kHighlightAlpha = 110;
bool gDark = false;

enum ThemeMode { LightTheme = 0, DarkTheme, SystemTheme };
int gThemeMode = LightTheme;

// Every light colour in the style sheets, and its dark counterpart.
const std::pair<const char*, const char*> kDarkCss[] = {
    {"#f6f0e1", "#1f1d1a"}, // paper
    {"#1d1a16", "#ece4d2"}, // ink
    {"#8a8478", "#8c8476"}, // pencil
    {"#b83228", "#e06a5c"}, // red
    {"#e9e1cd", "#171614"}, // window
    {"#fbf7ec", "#252320"}, // panes
    {"#fffdf6", "#2b2925"}, // fields
    {"#efe7d3", "#2a2824"}, // toolbar, tabs
    {"#f1ead8", "#2c2a25"}, // buttons
    {"#cfc4a8", "#4b463d"}, // borders
    {"#b9b09c", "#655e52"}, // strong borders
    {"#d8ceb4", "#3e3a33"}, // rules
    {"#e2d6b8", "#3a3630"}, // hover
    {"#6a6253", "#a8a08f"}, // muted text
    {"#fffdf4", "#292622"}, // routine banner
    {"#f3e6d0", "#3b322a"}, // banner hover
};

void setColors(bool dark)
{
    gDark = dark;
    kPaper = dark ? QColor(0x1f, 0x1d, 0x1a) : QColor(0xf6, 0xf0, 0xe1);
    kInk = dark ? QColor(0xec, 0xe4, 0xd2) : QColor(0x1d, 0x1a, 0x16);
    kPencil = dark ? QColor(0x8c, 0x84, 0x76) : QColor(0x8a, 0x84, 0x78);
    kHighlight = dark ? QColor(0xd4, 0xa7, 0x2c) : QColor(0xff, 0xe0, 0x66);
    kHighlightAlpha = dark ? 72 : 110;
    kRed = dark ? QColor(0xe0, 0x6a, 0x5c) : QColor(0xb8, 0x32, 0x28);
    kHover = dark ? QColor(0x2a, 0x28, 0x24) : QColor(0xef, 0xe7, 0xd3);
    kSelDetail = dark ? QColor(0x5a, 0x54, 0x48) : QColor(0xd8, 0xce, 0xb4);
    kCurrentPencil = dark ? QColor(0xd6, 0xcd, 0xb9) : QColor(0x4a, 0x42, 0x34);
    kGrain = dark ? QColor(255, 255, 255, 5) : QColor(0, 0, 0, 8);
}

// A style sheet written with light colours, in the current theme.
QString themed(QString css)
{
    if (!gDark)
        return css;
    for (const auto& [light, dark] : kDarkCss)
        css.replace(QLatin1String(light), QLatin1String(dark), Qt::CaseInsensitive);
    css.replace(":/ui/arrow", ":/ui/dark-arrow");
    return css;
}

// Styles a widget and remembers the light style sheet, so a theme change can restyle it.
void styleWidget(QWidget* w, const QString& lightCss)
{
    w->setProperty("lightCss", lightCss);
    w->setStyleSheet(themed(lightCss));
}

bool systemIsDark()
{
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}


// Noto Music (bundled, SIL OFL): clefs, rests and accidentals for the staff.
QFont musicFont(int px)
{
    static const QString family = [] {
        const int id = QFontDatabase::addApplicationFont(":/ui/fonts/NotoMusic-Regular.ttf");
        const QStringList f = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
        return f.isEmpty() ? QString("Noto Music") : f.first();
    }();
    QFont f(family);
    f.setPixelSize(px);
    return f;
}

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
    QVector<scales::Note> notes; // scale practice: this bar's notes (empty name = rest)
    bool improvise = false;      // scale practice: a bar to improvise in, after the pattern
    // Songs with a melody: this bar's notes, and each one spelled in the key being played.
    QVector<melody::Note> tune;
    QVector<scales::Note> tuneSpelled;
};

// The tune selector mixes progressions and exercises.
enum TuneKind { Progression, OneChord, MovingChord, RandomChanges, Dealer, SongTune, ScaleTune };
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
                if (!isProgression() && !scaleMode())
                    journalChord(s_->current());
            }
            rebuild();
        });
        connect(s_, &Session::beat, this, [this] {
            update();
            follow();
        });
        connect(s_, &Session::started, this, [this] {
            journal_.clear();
            journalStartBar_.clear();
            followedRow_ = -1;
        });
    }

    std::function<void(int bar)> onEditBar;
    // Called when the current bar moves to a new line, so the window can scroll it into view.
    std::function<void(QRectF)> onFollow;
    bool showGuides = true;
    bool showNumerals = false; // Roman numerals above the chords (off: work them out yourself)
    bool showMelody = false;   // the song's melody on a staff under the chords (songs that have one)
    QString title, subtitle;

    void rebuild()
    {
        bars_.clear();
        stepBar_.clear();
        perLine_ = 4;
        if (scaleMode())
            buildScale();
        else if (isProgression())
            buildProgression();
        else
            buildJournal();
        const int lines = std::max(4, int((bars_.size() + perLine_ - 1) / perLine_));
        setMinimumHeight(int(top() + lines * lineHeight() + 80));
        update();
    }

    void follow()
    {
        const int cur = currentBar();
        if (cur < 0 || cur / perLine_ == followedRow_ || !onFollow)
            return;
        followedRow_ = cur / perLine_;
        onFollow(barRect(cur));
    }

    int currentBar() const
    {
        if (!s_->isPlaying() || !s_->hasChord())
            return -1;
        const int within = std::max(0, s_->beatsIntoChord() - 1) / std::max(1, s_->beatsPerBar());
        if (scaleMode())
            return within < bars_.size() ? within : -1;
        if (isProgression()) {
            const int step = s_->current().step;
            return step >= 0 && step < stepBar_.size() ? stepBar_[step] + within : -1;
        }
        return journalStartBar_.isEmpty() ? -1 : journalStartBar_.last() + within;
    }

    // Practising a scale: the page shows the scale and the pattern, bar by bar.
    bool scaleMode() const { return scales::active(s_->practice); }

    // The scale's root right now: the chord being played, the first chord during the count-in, or the key.
    int scaleRoot() const
    {
        if (s_->isPlaying() && s_->hasChord())
            return s_->current().chord.root;
        if (s_->isPlaying() && !s_->upcoming().isEmpty())
            return s_->upcoming().first().chord.root;
        return s_->practice.key;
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
    static constexpr double kTop = 150, kLine = 104, kScaleRow = 96;

    // Scale practice puts the scale itself in a row above the bars.
    double top() const { return kTop + (scaleMode() ? kScaleRow : 0); }

    // Staff rows are taller, to leave room for ledger lines, beams and the degrees underneath.
    double lineHeight() const { return scaleMode() ? 150 : kLine + (melodyMode() ? kMelody : 0); }

    // A song with a melody, shown under the chords.
    static constexpr double kMelody = 104;
    const Song* melodySong() const
    {
        if (scaleMode() || !isProgression() || s_->practice.progression != kSongProgression)
            return nullptr;
        const Song* song = findSong(s_->practice.song);
        return song && !song->melody.isEmpty() ? song : nullptr;
    }
    bool melodyMode() const { return showMelody && melodySong(); }
    // The chord part of a bar (the whole bar, unless a melody staff sits under it).
    QRectF chordRect(int i) const
    {
        const QRectF r = barRect(i);
        return melodyMode() ? QRectF(r.left(), r.top(), r.width(), kLine) : r;
    }

    QRectF barRect(int i) const
    {
        const double margin = 70, w = (width() - 2 * margin) / perLine_;
        return QRectF(margin + (i % perLine_) * w, top() + (i / perLine_) * lineHeight(), w, lineHeight());
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), kPaper);
        // Faint paper grain lines.
        p.setPen(kGrain);
        for (int y = 0; y < height(); y += 3)
            p.drawLine(0, y, width(), y);

        // Title block.
        p.setPen(kInk);
        p.setFont(serif(40, true));
        p.drawText(QRectF(0, 28, width(), 54), Qt::AlignCenter, title);
        p.setFont(serif(16, false, true));
        p.drawText(QRectF(70, 88, width() - 140, 24), Qt::AlignLeft | Qt::AlignVCenter, subtitle);
        QString right = s_->isPlaying() ? (s_->hasChord() ? s_->current().context : "count-in…")
                                        : "Space to play · click a bar to rewrite it";
        if (scaleMode()) {
            right = scaleNext();
            drawScaleRow(p);
        }
        p.drawText(QRectF(70, 88, width() - 140, 24), Qt::AlignRight | Qt::AlignVCenter, right);

        const int cur = currentBar();
        for (int i = 0; i < bars_.size(); ++i)
            drawBar(p, i, cur);

        // Final double bar / repeat (scale staves draw their own).
        if (!bars_.isEmpty() && !scaleMode()) {
            const QRectF r = chordRect(int(bars_.size()) - 1);
            const double y0 = r.top() + 30, y1 = r.bottom() - 18;
            p.setPen(QPen(kInk, 1.4));
            p.drawLine(QPointF(r.right() - 7, y0), QPointF(r.right() - 7, y1));
            p.setPen(QPen(kInk, 4));
            p.drawLine(QPointF(r.right(), y0), QPointF(r.right(), y1));
            if (isProgression() || (scaleMode() && s_->practice.mode == Mode::FixedChord)) {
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
        if (scaleMode()) {
            drawStaffBar(p, i, cur);
            return;
        }
        const Bar& b = bars_[i];
        const QRectF r = chordRect(i);
        const double y0 = r.top() + 30, y1 = r.bottom() - 18;
        const QRectF cell(r.left(), y0, r.width(), y1 - y0);
        if (melodyMode())
            drawMelodyBar(p, i, cur);

        if (i == cur) {
            // Highlighter stroke, slightly uneven.
            QPainterPath path;
            path.moveTo(cell.left() + 4, cell.top() + 6);
            path.lineTo(cell.right() - 3, cell.top() + 3);
            path.lineTo(cell.right() - 5, cell.bottom() - 4);
            path.lineTo(cell.left() + 2, cell.bottom() - 2);
            path.closeSubpath();
            QColor h = kHighlight;
            h.setAlpha(kHighlightAlpha);
            p.fillPath(path, h);
        }

        // Barline (left), section letter.
        p.setPen(QPen(kInk, 1.4));
        p.drawLine(QPointF(r.left(), y0), QPointF(r.left(), y1));
        if (i % perLine_ == perLine_ - 1)
            p.drawLine(QPointF(r.right(), y0), QPointF(r.right(), y1));
        if (!b.section.isEmpty()) {
            // Boxed in the margin, left of the bar line, so it never covers the Roman numeral.
            p.setFont(serif(17, true));
            const double bw = std::max(26.0, p.fontMetrics().horizontalAdvance(b.section) + 12.0);
            const QRectF box(r.left() - bw - 6, (y0 + y1) / 2 - 14, bw, 26);
            p.setPen(QPen(kInk, 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawRect(box);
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
                const QColor mark = b.pencil ? kPencil : kInk;
                p.setPen(QPen(mark, 4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(c + QPointF(-9, 11), c + QPointF(9, -11));
                p.setPen(Qt::NoPen);
                p.setBrush(mark);
                p.drawEllipse(c + QPointF(-9, -7), 3, 3);
                p.drawEllipse(c + QPointF(9, 7), 3, 3);
                continue;
            }
            QFont f = fitFont(serif(30, true, b.pencil), name, slot.width(), 40, 30, 14);
            f.setItalic(b.pencil);
            p.setFont(f);
            p.drawText(slot.adjusted(0, 0, 0, -18), Qt::AlignLeft | Qt::AlignVCenter, name);
            // Roman numeral above, guide tone below, in pencil.
            // Darker inside the highlighted bar so the small text stays readable on yellow.
            p.setPen(i == cur ? kCurrentPencil : kPencil);
            if (showNumerals && c < b.romans.size() && !b.romans[c].isEmpty()) {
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

    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        if (scaleMode())
            rebuild();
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

    int notesPerBar() const { return std::max(1, s_->timing.beatsPerBar * s_->practice.scaleNotesPerBeat); }

    // One pass of the pattern, split into bars. Wide bars (triplets, sixteenths) go two to a line.
    void buildScale()
    {
        const auto& scale = scales::all()[s_->practice.scale];
        const int perBar = notesPerBar();
        const auto notes = scales::pass(scale, s_->practice.scalePattern, scaleRoot(), perBar, s_->transpose, s_->sharps);
        // As many bars to a line as fit at a readable spacing (about 30 px a note).
        perLine_ = std::clamp(int((width() - 140) / (perBar * 30.0 + 40)), 1, 4);
        // Put the pass in the octave that sits best on the staff: fewest ledger lines.
        int lo = INT_MAX, hi = INT_MIN;
        for (const auto& n : notes)
            if (!n.name.isEmpty()) {
                lo = std::min(lo, staffStep(n, 0));
                hi = std::max(hi, staffStep(n, 0));
            }
        staffShift_ = lo <= hi ? int(std::lround((middleStep() - (lo + hi) / 2.0) / 7.0)) : 0;
        for (int at = 0; at < notes.size(); at += perBar) {
            Bar b;
            b.notes = notes.mid(at, perBar);
            bars_.push_back(b);
        }
        // "Apply it": bars of free improvising with the scale before the next pass.
        for (int k = 0; k < s_->practice.scaleApplyBars; ++k) {
            Bar b;
            b.improvise = true;
            bars_.push_back(b);
        }
    }

    // Right of the subtitle: the chord it's over, and the next key when going round the keys.
    QString scaleNext() const
    {
        const auto& scale = scales::all()[s_->practice.scale];
        const int q = std::max(0, theory::qualityIndex(scale.quality));
        QString text = "over " + s_->name({scaleRoot(), q});
        if (s_->isPlaying() && s_->practice.mode == Mode::CycledChord && !s_->upcoming().isEmpty()) {
            const int next = s_->upcoming().first().chord.root;
            if (next != scaleRoot())
                text += "  ·  next: " + scales::rootName(scale, next, s_->transpose, s_->sharps);
        }
        return text;
    }

    // The scale itself, root to octave, with its degrees: a reference above the pattern.
    void drawScaleRow(QPainter& p)
    {
        const auto& scale = scales::all()[s_->practice.scale];
        QVector<scales::Note> notes = scales::spell(scale, scaleRoot(), s_->transpose, s_->sharps);
        notes << notes.first();
        notes.last().degree = "8";
        const double margin = 70, y = kTop + 12;
        const double slot = std::min(86.0, (width() - 2 * margin) / notes.size());
        const double x0 = (width() - slot * notes.size()) / 2;
        for (int i = 0; i < notes.size(); ++i) {
            const QRectF cell(x0 + i * slot, y, slot, 40);
            p.setPen(kInk);
            p.setFont(serif(28, true));
            p.drawText(cell, Qt::AlignCenter, notes[i].name);
            p.setPen(kPencil);
            p.setFont(serif(14, false, true));
            p.drawText(QRectF(cell.left(), cell.bottom(), slot, 20), Qt::AlignCenter, notes[i].degree);
        }
        p.setPen(QPen(kPencil, 1));
        p.drawLine(QPointF(margin, kTop + kScaleRow - 14), QPointF(width() - margin, kTop + kScaleRow - 14));
    }

    // ---- the staff

    static constexpr double kSp = 9;          // space between staff lines
    static constexpr double kStaffTop = 56;   // from the top of the row
    static constexpr double kHeadRx = 5.8, kHeadRy = 4.0;

    int bottomStep() const { return s_->bassClef ? 18 : 30; } // G2 / E4: the bottom line
    int middleStep() const { return bottomStep() + 4; }

    // Diatonic staff position (C0 = 0, one per letter) of a spelled note, shifted by whole octaves.
    static int staffStep(const scales::Note& n, int octaveShift)
    {
        static const QString letters = "CDEFGAB";
        const int letter = std::max(0, int(letters.indexOf(n.name.left(1))));
        const int natural = n.midi - accidentalOf(n.name);
        const int octave = int(std::floor(natural / 12.0)) - 1;
        return (octave + octaveShift) * 7 + letter;
    }

    static int accidentalOf(const QString& name)
    {
        int a = 0;
        for (QChar c : name.mid(1)) {
            if (c == QChar(0x266D)) --a;      // ♭
            else if (c == QChar(0x266F)) ++a; // ♯
        }
        if (name.contains(QString::fromUtf8("𝄫"))) a -= 2;
        if (name.contains(QString::fromUtf8("𝄪"))) a += 2;
        return a;
    }

    double stepY(double staffBottom, int step) const { return staffBottom - (step - bottomStep()) * kSp / 2; }

    // A music-font glyph's outline, scaled to height 1 with its top-left at the origin, so it can be
    // placed by its visible shape whatever the font's own metrics.
    static const QPainterPath& glyphPath(const QString& glyph)
    {
        static QHash<QString, QPainterPath> cache;
        auto it = cache.find(glyph);
        if (it == cache.end()) {
            QPainterPath path;
            path.addText(0, 0, musicFont(100), glyph);
            const QRectF bb = path.boundingRect();
            const double h = std::max(1e-6, bb.height());
            QTransform t;
            t.scale(1.0 / h, 1.0 / h);
            t.translate(-bb.left(), -bb.top());
            it = cache.insert(glyph, t.map(path));
        }
        return *it;
    }

    static double glyphWidth(const QString& glyph, double height) { return glyphPath(glyph).boundingRect().width() * height; }

    // Draws a glyph `height` tall, the top-left of its outline at `topLeft`, in `color`.
    static void drawGlyph(QPainter& p, const QString& glyph, QPointF topLeft, double height, const QColor& color)
    {
        QTransform t;
        t.translate(topLeft.x(), topLeft.y());
        t.scale(height, height);
        p.fillPath(t.map(glyphPath(glyph)), color);
    }

    // One bar on the staff: a pattern bar (notes, beamed per beat) or a bar of slashes to improvise in.
    void drawStaffBar(QPainter& p, int i, int cur)
    {
        const Bar& b = bars_[i];
        const QRectF r = barRect(i);
        const double top = r.top() + kStaffTop, bottom = top + 4 * kSp;
        const bool firstInLine = i % perLine_ == 0;
        const bool current = i == cur;

        if (current) {
            QColor h = kHighlight;
            h.setAlpha(kHighlightAlpha);
            p.fillRect(QRectF(r.left() + 2, top - 2.2 * kSp, r.width() - 4, 8.4 * kSp), h);
        }

        // Staff lines, with the clef at the start of each line.
        const double x0 = firstInLine ? r.left() - 56 : r.left();
        p.setPen(QPen(kInk, 1.0));
        for (int l = 0; l < 5; ++l)
            p.drawLine(QPointF(x0, top + l * kSp), QPointF(r.right(), top + l * kSp));
        p.setBrush(kInk);
        if (firstInLine) {
            if (s_->bassClef)
                drawGlyph(p, QString::fromUtf8("𝄢"), QPointF(x0 + 4, top - 0.1 * kSp), 3.3 * kSp, kInk);
            else
                drawGlyph(p, QString::fromUtf8("𝄞"), QPointF(x0 + 4, top - 1.6 * kSp), 7.0 * kSp, kInk);
        }
        // Bar line at the end; a final bar (with repeat dots when the pass repeats in one key) at the end.
        const bool last = i == bars_.size() - 1;
        p.setPen(QPen(kInk, 1.4));
        p.drawLine(QPointF(r.right(), top), QPointF(r.right(), bottom));
        if (last) {
            p.setPen(QPen(kInk, 4));
            p.drawLine(QPointF(r.right() + 1, top), QPointF(r.right() + 1, bottom));
            p.setPen(QPen(kInk, 1.4));
            p.drawLine(QPointF(r.right() - 6, top), QPointF(r.right() - 6, bottom));
            if (s_->practice.mode == Mode::FixedChord) {
                p.setPen(Qt::NoPen);
                p.drawEllipse(QPointF(r.right() - 12, top + 1.5 * kSp), 2.2, 2.2);
                p.drawEllipse(QPointF(r.right() - 12, top + 2.5 * kSp), 2.2, 2.2);
            }
        }

        const QRectF area(r.left() + 16, top, r.width() - (last ? 44 : 26), 4 * kSp);
        if (b.improvise) {
            drawImproviseBar(p, b, r, area, top, current, i > 0 && !bars_[i - 1].improvise);
            return;
        }
        drawPatternBar(p, b, area, top, bottom, current);
    }

    void drawPatternBar(QPainter& p, const Bar& b, const QRectF& area, double top, double bottom, bool current)
    {
        const int perBeat = std::max(1, s_->practice.scaleNotesPerBeat);
        const int n = int(b.notes.size());
        const int beats = (n + perBeat - 1) / perBeat;
        const double gap = 6;
        const double slot = (area.width() - gap * (beats - 1)) / std::max(1, n);
        const int onBeat = current && !s_->isCountIn() ? s_->beatInBar() : -1;
        const double stem = 3.4 * kSp;
        auto xOf = [&](int k) { return area.left() + (k + 0.5) * slot + (k / perBeat) * gap; };

        QHash<int, int> accidentals; // staff step → accidental in force (bar-scoped, no key signature)
        for (int beat = 0; beat < beats; ++beat) {
            const int from = beat * perBeat, to = std::min(n, from + perBeat);
            QVector<int> heads;
            for (int k = from; k < to; ++k)
                if (!b.notes[k].name.isEmpty())
                    heads << k;
            const QColor ink = beat == onBeat ? kRed : kInk;

            // Rests: a whole beat of rest is one quarter rest; otherwise an eighth (or sixteenth) rest each.
            if (heads.isEmpty()) {
                const double cx = (xOf(from) + xOf(to - 1)) / 2;
                const QString rest = QString::fromUtf8("𝄽");
                drawGlyph(p, rest, QPointF(cx - glyphWidth(rest, 2.6 * kSp) / 2, top + 0.7 * kSp), 2.6 * kSp, kPencil);
                continue;
            }
            for (int k = from; k < to; ++k)
                if (b.notes[k].name.isEmpty()) {
                    const QString rest = QString::fromUtf8(perBeat == 4 ? "𝄿" : "𝄾");
                    const double h = (perBeat == 4 ? 2.4 : 1.8) * kSp;
                    drawGlyph(p, rest, QPointF(xOf(k) - glyphWidth(rest, h) / 2, top + 1.2 * kSp), h, kPencil);
                }

            // Stem direction for the group: away from the middle line.
            double avg = 0;
            for (int k : heads)
                avg += staffStep(b.notes[k], staffShift_);
            avg /= heads.size();
            const bool up = avg < middleStep();

            QVector<QPointF> stemEnds;
            for (int k : heads) {
                const scales::Note& note = b.notes[k];
                const int step = staffStep(note, staffShift_);
                const double x = xOf(k), y = stepY(bottom, step);

                // Ledger lines.
                p.setPen(QPen(kInk, 1.0));
                for (int s = bottomStep() + 10; s <= step; s += 2)
                    p.drawLine(QPointF(x - kHeadRx - 3, stepY(bottom, s)), QPointF(x + kHeadRx + 3, stepY(bottom, s)));
                for (int s = bottomStep() - 2; s >= step; s -= 2)
                    p.drawLine(QPointF(x - kHeadRx - 3, stepY(bottom, s)), QPointF(x + kHeadRx + 3, stepY(bottom, s)));

                // Accidental, when it differs from what's in force for this line or space.
                const int acc = accidentalOf(note.name);
                if (accidentals.value(step, 0) != acc) {
                    accidentals[step] = acc;
                    const char* g = acc == -2 ? "𝄫" : acc == -1 ? "♭" : acc == 1 ? "♯" : acc == 2 ? "𝄪" : "♮";
                    const double h = acc == -1 ? 2.3 * kSp : acc == 2 ? 1.0 * kSp : acc == -2 ? 2.3 * kSp : 2.7 * kSp;
                    const double yTop = acc == -1 || acc == -2 ? y - 1.75 * kSp : y - h / 2;
                    const QString glyph = QString::fromUtf8(g);
                    drawGlyph(p, glyph, QPointF(x - kHeadRx - 2.5 - glyphWidth(glyph, h), yTop), h, ink);
                }

                // Notehead, tilted.
                p.save();
                p.translate(x, y);
                p.rotate(-20);
                p.setPen(Qt::NoPen);
                p.setBrush(ink);
                p.drawEllipse(QPointF(0, 0), kHeadRx, kHeadRy);
                p.restore();
                stemEnds << QPointF(up ? x + kHeadRx - 0.7 : x - kHeadRx + 0.7, up ? y - stem : y + stem);

                if (showGuides) {
                    p.setPen(current ? kCurrentPencil : kPencil);
                    p.setFont(serif(11, false, true));
                    p.drawText(QRectF(x - slot / 2 - 4, bottom + 2.9 * kSp, slot + 8, 16), Qt::AlignCenter, note.degree);
                }
            }

            // Beam the group (eighths and shorter); a lone short note gets a flag instead.
            const int beamsNeeded = perBeat == 1 ? 0 : perBeat == 4 ? 2 : 1;
            double y0 = stemEnds.first().y(), y1 = stemEnds.last().y();
            if (heads.size() > 1 && beamsNeeded > 0) {
                y1 = y0 + std::clamp(y1 - y0, -kSp, kSp);
                // Shift the beam so every stem is long enough.
                const double x0 = stemEnds.first().x(), x1 = stemEnds.last().x();
                auto beamY = [&](double x) { return y0 + (y1 - y0) * (x - x0) / std::max(1.0, x1 - x0); };
                double shift = 0;
                for (int j = 0; j < heads.size(); ++j) {
                    const double headY = stepY(bottom, staffStep(b.notes[heads[j]], staffShift_));
                    const double want = up ? headY - 2.6 * kSp : headY + 2.6 * kSp;
                    const double have = beamY(stemEnds[j].x());
                    shift = up ? std::min(shift, want - have) : std::max(shift, want - have);
                }
                y0 += shift;
                y1 += shift;
                for (int j = 0; j < heads.size(); ++j)
                    stemEnds[j].setY(beamY(stemEnds[j].x()));
            }
            p.setPen(QPen(kInk, 1.2));
            for (int j = 0; j < heads.size(); ++j) {
                const double headY = stepY(bottom, staffStep(b.notes[heads[j]], staffShift_));
                p.drawLine(QPointF(stemEnds[j].x(), headY), stemEnds[j]);
            }
            if (beamsNeeded > 0) {
                p.setPen(Qt::NoPen);
                p.setBrush(kInk);
                if (heads.size() > 1) {
                    for (int beam = 0; beam < beamsNeeded; ++beam) {
                        const double off = (up ? 1 : -1) * beam * 0.8 * kSp;
                        const QPointF a = stemEnds.first() + QPointF(0, off), c = stemEnds.last() + QPointF(0, off);
                        const double t = (up ? 1 : -1) * 0.48 * kSp;
                        p.drawPolygon(QPolygonF{a, c, c + QPointF(0, t), a + QPointF(0, t)});
                    }
                } else {
                    for (int beam = 0; beam < beamsNeeded; ++beam) {
                        const QPointF e = stemEnds.first() + QPointF(0, (up ? 1 : -1) * beam * 0.8 * kSp);
                        QPainterPath flag;
                        const double d = up ? 1 : -1;
                        flag.moveTo(e);
                        flag.cubicTo(e + QPointF(2, d * 6), e + QPointF(9, d * 10), e + QPointF(6, d * 20));
                        flag.cubicTo(e + QPointF(7, d * 12), e + QPointF(3, d * 9), e + QPointF(0, d * 7));
                        flag.closeSubpath();
                        p.drawPath(flag);
                    }
                }
                if (perBeat == 3 && heads.size() > 1) {
                    p.setPen(kInk);
                    p.setFont(serif(11, false, true));
                    const QPointF mid = (stemEnds.first() + stemEnds.last()) / 2;
                    p.drawText(QRectF(mid.x() - 10, up ? mid.y() - 17 : mid.y() + 3, 20, 14), Qt::AlignCenter, "3");
                }
            }
        }
    }

    // Bars to improvise in: a slash on each beat, and the scale to use, written over the first one.
    void drawImproviseBar(QPainter& p, const Bar&, const QRectF& r, const QRectF& area, double top, bool current, bool first)
    {
        const int beats = std::max(1, s_->timing.beatsPerBar);
        const double slot = area.width() / beats;
        p.setPen(QPen(current ? kRed : kInk, 3.2, Qt::SolidLine, Qt::FlatCap));
        for (int k = 0; k < beats; ++k) {
            const double x = area.left() + (k + 0.5) * slot;
            p.drawLine(QPointF(x - 4, top + 2.6 * kSp), QPointF(x + 4, top + 1.4 * kSp));
        }
        if (first) {
            const auto& scale = scales::all()[s_->practice.scale];
            p.setPen(kRed);
            p.setFont(serif(15, false, true));
            p.drawText(QRectF(r.left() + 8, r.top() + 4, r.width() * 2, 22), Qt::AlignLeft | Qt::AlignVCenter,
                       "Improvise with " + scales::rootName(scale, scaleRoot(), s_->transpose, s_->sharps) + " " + scale.name);
        }
    }

private:
    void buildProgression()
    {
        QVector<ProgressionStep> steps;
        int key = s_->practice.key;
        if (s_->isPlaying() && s_->hasChord() && !s_->current().progression.isEmpty()) {
            steps = s_->current().progression;
            key = s_->current().keyRoot;
        } else if (s_->practice.progression == kSongProgression) {
            if (const Song* song = findSong(s_->practice.song))
                steps = song->steps;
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
                bars_.push_back({{"%"}, {}, {}, {}, {}, false, {}});
            pos += steps[i].bars;
        }
        fillMelody(key);
    }

    // The song's melody, bar by bar, spelled for the instrument in the key being played.
    void fillMelody(int key)
    {
        const Song* song = melodySong();
        if (!song || !showMelody)
            return;
        const QString tonic = s_->note(key);
        const int shift = melody::shiftTo(song->key, key) + s_->transpose;
        int lo = INT_MAX, hi = INT_MIN;
        for (int i = 0; i < bars_.size() && i < song->melody.size(); ++i) {
            Bar& b = bars_[i];
            b.tune = song->melody[i];
            for (const melody::Note& n : b.tune) {
                scales::Note sp;
                if (!n.rest) {
                    const melody::Spelled w = melody::spell(n, song->key, song->keyLetter, tonic, shift);
                    sp = {w.name, {}, w.midi};
                    const int step = staffStep(sp, 0);
                    lo = std::min(lo, step);
                    hi = std::max(hi, step);
                }
                b.tuneSpelled << sp;
            }
        }
        // Whole octaves, so the tune sits on the staff with as few ledger lines as it can.
        staffShift_ = lo <= hi ? int(std::lround((middleStep() - (lo + hi) / 2.0) / 7.0)) : 0;
    }

    // The melody under a bar's chords: a staff with the notes placed by time.
    void drawMelodyBar(QPainter& p, int i, int cur)
    {
        const Bar& b = bars_[i];
        const QRectF full = barRect(i);
        const double top = full.top() + kLine + 1.6 * kSp, bottom = top + 4 * kSp;
        const bool firstInLine = i % perLine_ == 0;
        const bool last = i == bars_.size() - 1;

        const double x0 = firstInLine ? full.left() - 56 : full.left();
        p.setPen(QPen(kInk, 1.0));
        for (int l = 0; l < 5; ++l)
            p.drawLine(QPointF(x0, top + l * kSp), QPointF(full.right(), top + l * kSp));
        if (firstInLine) {
            if (s_->bassClef)
                drawGlyph(p, QString::fromUtf8("𝄢"), QPointF(x0 + 4, top - 0.1 * kSp), 3.3 * kSp, kInk);
            else
                drawGlyph(p, QString::fromUtf8("𝄞"), QPointF(x0 + 4, top - 1.6 * kSp), 7.0 * kSp, kInk);
        }
        p.setPen(QPen(kInk, 1.4));
        p.drawLine(QPointF(full.left(), top), QPointF(full.left(), bottom));
        p.drawLine(QPointF(full.right(), top), QPointF(full.right(), bottom));
        if (last) {
            p.setPen(QPen(kInk, 4));
            p.drawLine(QPointF(full.right(), top), QPointF(full.right(), bottom));
        }
        if (b.tune.isEmpty())
            return;

        const Song* song = melodySong();
        const double barQ = song ? song->barQuarters() : 4.0;
        const double left = full.left() + 16, width = full.width() - 30;
        auto xOf = [&](const melody::Note& n) { return left + n.start / barQ * width + 6; };
        // The note you're on, in red (to the beat).
        double nowQ = -1;
        if (i == cur && !s_->isCountIn())
            nowQ = s_->beatInBar() * barQ / std::max(1, s_->beatsPerBar()) + 1e-6;
        auto isNow = [&](const melody::Note& n) { return nowQ >= n.start && nowQ < n.start + n.length; };
        const double stem = 3.4 * kSp;

        // Stem ends, kept for beams.
        QVector<QPointF> ends(b.tune.size());
        QVector<bool> ups(b.tune.size());
        QHash<int, int> inForce; // staff step → accidental, for the bar
        for (int k = 0; k < b.tune.size(); ++k) {
            const melody::Note& n = b.tune[k];
            const QColor ink = isNow(n) ? kRed : kInk;
            const double x = xOf(n);
            if (n.rest) {
                const char* g = n.value == 1 ? "𝄻" : n.value == 2 ? "𝄼" : n.value == 4 ? "𝄽" : n.value == 8 ? "𝄾" : "𝄿";
                const double h = n.value <= 2 ? 0.55 * kSp : n.value == 4 ? 2.6 * kSp : n.value == 8 ? 1.8 * kSp : 2.4 * kSp;
                const double y = n.value == 1 ? top + kSp : n.value == 2 ? top + 1.45 * kSp : n.value == 4 ? top + 0.7 * kSp : top + 1.2 * kSp;
                const QString glyph = QString::fromUtf8(g);
                drawGlyph(p, glyph, QPointF(x - glyphWidth(glyph, h) / 2, y), h, kPencil);
                continue;
            }
            const scales::Note& sp = b.tuneSpelled[k];
            const int step = staffStep(sp, staffShift_);
            const double y = stepY(bottom, step);
            p.setPen(QPen(kInk, 1.0));
            for (int st = bottomStep() + 10; st <= step; st += 2)
                p.drawLine(QPointF(x - kHeadRx - 3, stepY(bottom, st)), QPointF(x + kHeadRx + 3, stepY(bottom, st)));
            for (int st = bottomStep() - 2; st >= step; st -= 2)
                p.drawLine(QPointF(x - kHeadRx - 3, stepY(bottom, st)), QPointF(x + kHeadRx + 3, stepY(bottom, st)));
            const int acc = accidentalOf(sp.name);
            if (inForce.value(step, 0) != acc) {
                inForce[step] = acc;
                const char* g = acc == -2 ? "𝄫" : acc == -1 ? "♭" : acc == 1 ? "♯" : acc == 2 ? "𝄪" : "♮";
                const double h = acc == -1 || acc == -2 ? 2.3 * kSp : acc == 2 ? 1.0 * kSp : 2.7 * kSp;
                const double yTop = acc == -1 || acc == -2 ? y - 1.75 * kSp : y - h / 2;
                const QString glyph = QString::fromUtf8(g);
                drawGlyph(p, glyph, QPointF(x - kHeadRx - 2.5 - glyphWidth(glyph, h), yTop), h, ink);
            }
            // Notehead: open for halves and wholes.
            p.save();
            p.translate(x, y);
            p.rotate(-20);
            if (n.value <= 2) {
                p.setPen(QPen(ink, 1.6));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(0, 0), kHeadRx - 0.6, kHeadRy - 0.6);
            } else {
                p.setPen(Qt::NoPen);
                p.setBrush(ink);
                p.drawEllipse(QPointF(0, 0), kHeadRx, kHeadRy);
            }
            p.restore();
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            for (int d = 0; d < n.dots; ++d)
                p.drawEllipse(QPointF(x + kHeadRx + 4 + d * 4.5, step % 2 == bottomStep() % 2 ? y - kSp / 2 : y), 1.6, 1.6);
            const bool up = step < middleStep();
            ups[k] = up;
            ends[k] = QPointF(up ? x + kHeadRx - 0.7 : x - kHeadRx + 0.7, up ? y - stem : y + stem);
            if (n.value >= 2) {
                p.setPen(QPen(kInk, 1.2));
                p.drawLine(QPointF(ends[k].x(), y), ends[k]);
            }
            // Tie to the next note.
            if (n.tie) {
                const double xEnd = k + 1 < b.tune.size() ? xOf(b.tune[k + 1]) - 4 : full.right() + 6;
                QPainterPath arc;
                const double d = up ? 1 : -1, yy = y + d * (kHeadRy + 3);
                arc.moveTo(x + 5, yy);
                arc.quadTo((x + xEnd) / 2, yy + d * 9, xEnd, yy);
                p.setPen(QPen(kInk, 1.3));
                p.setBrush(Qt::NoBrush);
                p.drawPath(arc);
            }
        }

        // Eighths and shorter: beamed within each beat, otherwise flagged.
        int k = 0;
        while (k < b.tune.size()) {
            const melody::Note& n = b.tune[k];
            if (n.rest || n.value < 8) {
                ++k;
                continue;
            }
            const int beat = int(std::floor(n.start + 1e-6));
            int end = k + 1;
            while (end < b.tune.size() && !b.tune[end].rest && b.tune[end].value >= 8 &&
                   int(std::floor(b.tune[end].start + 1e-6)) == beat)
                ++end;
            p.setPen(Qt::NoPen);
            p.setBrush(kInk);
            if (end - k == 1) {
                const QPointF e = ends[k];
                const double d = ups[k] ? 1 : -1;
                for (int f = 0; f < (n.value >= 16 ? 2 : 1); ++f) {
                    const QPointF e2 = e + QPointF(0, d * f * 0.8 * kSp);
                    QPainterPath flag;
                    flag.moveTo(e2);
                    flag.cubicTo(e2 + QPointF(2, d * 6), e2 + QPointF(9, d * 10), e2 + QPointF(6, d * 20));
                    flag.cubicTo(e2 + QPointF(7, d * 12), e2 + QPointF(3, d * 9), e2 + QPointF(0, d * 7));
                    flag.closeSubpath();
                    p.drawPath(flag);
                }
            } else {
                // One direction for the group, from its average height; a flat beam past the furthest note.
                double avg = 0;
                for (int j = k; j < end; ++j)
                    avg += staffStep(b.tuneSpelled[j], staffShift_);
                const bool up = avg / (end - k) < middleStep();
                double beamY = up ? 1e9 : -1e9;
                for (int j = k; j < end; ++j) {
                    const double y = stepY(bottom, staffStep(b.tuneSpelled[j], staffShift_));
                    beamY = up ? std::min(beamY, y - stem) : std::max(beamY, y + stem);
                }
                p.setPen(QPen(kInk, 1.2));
                for (int j = k; j < end; ++j) {
                    const double y = stepY(bottom, staffStep(b.tuneSpelled[j], staffShift_));
                    const double x = xOf(b.tune[j]) + (up ? kHeadRx - 0.7 : -kHeadRx + 0.7);
                    p.drawLine(QPointF(x, y), QPointF(x, beamY));
                    ends[j] = QPointF(x, beamY);
                }
                p.setPen(Qt::NoPen);
                const double t = (up ? 1 : -1) * 0.48 * kSp;
                auto beam = [&](int a, int c, double off) {
                    const QPointF pa = ends[a] + QPointF(0, off), pc = ends[c] + QPointF(0, off);
                    p.drawPolygon(QPolygonF{pa, pc, pc + QPointF(0, t), pa + QPointF(0, t)});
                };
                beam(k, end - 1, 0);
                for (int j = k; j + 1 < end; ++j) // second beam between neighbouring sixteenths
                    if (b.tune[j].value >= 16 && b.tune[j + 1].value >= 16)
                        beam(j, j + 1, (up ? 1 : -1) * 0.8 * kSp);
                if (b.tune[k].triplet) {
                    p.setPen(kInk);
                    p.setFont(serif(11, false, true));
                    const QPointF mid = (ends[k] + ends[end - 1]) / 2;
                    p.drawText(QRectF(mid.x() - 10, up ? mid.y() - 17 : mid.y() + 3, 20, 14), Qt::AlignCenter, QString::number(b.tune[k].tuplet));
                }
            }
            k = end;
        }
        // Quarter-note triplets: a bracketed 3 over each group of three.
        for (int j = 0; j + 2 < b.tune.size(); ++j)
            if (b.tune[j].tuplet == 3 && b.tune[j].value <= 4 && std::fmod(b.tune[j].start + 1e-6, 2.0) < 1e-3) {
                p.setPen(kInk);
                p.setFont(serif(11, false, true));
                const double xa = xOf(b.tune[j]), xb = xOf(b.tune[j + 2]);
                p.drawText(QRectF((xa + xb) / 2 - 10, top - 2.4 * kSp, 20, 14), Qt::AlignCenter, "3");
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

    // A chord written onto the page: its bars, with guide tones. Upcoming chords go in pencil.
    void writeChord(const ChordEvent& e, bool pencil)
    {
        const int barsLong = std::max(1, (e.beats + s_->beatsPerBar() - 1) / s_->beatsPerBar());
        QStringList gs;
        for (const auto& t : s_->tones(e.chord))
            if (t.guide)
                gs << t.name;
        bars_.push_back({{s_->name(e.chord)}, {theory::chordName(e.chord)}, {}, {gs.join(" ")}, {}, pencil, {}});
        for (int k = 1; k < barsLong; ++k)
            bars_.push_back({{"%"}, {}, {}, {}, {}, pencil, {}});
    }

    void buildJournal()
    {
        for (const ChordEvent& e : journal_)
            writeChord(e, false);
        // What's coming, pencilled in ahead so you can prepare (Settings → Harmony sets how many).
        if (s_->isPlaying())
            for (int i = 0; i < s_->visibleUpcoming(); ++i)
                writeChord(s_->upcoming()[i], true);
        // Blank staff to write into.
        while (bars_.size() % 4 != 0 || bars_.size() < 8)
            bars_.push_back({{}, {}, {}, {}, {}, false, {}});
    }

    Session* s_;
    QVector<Bar> bars_;
    QVector<int> stepBar_;
    QVector<ChordEvent> journal_;
    int followedRow_ = -1;
    int perLine_ = 4;
    int staffShift_ = 0; // octaves to move the pattern so it sits on the staff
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
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #cfc4a8; border-radius: 3px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #b9b09c; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: #cfc4a8; border-radius: 3px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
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

// Applies the chosen theme to the whole app, live.
void applyTheme()
{
    setColors(gThemeMode == DarkTheme || (gThemeMode == SystemTheme && systemIsDark()));
    QPalette pal;
    pal.setColor(QPalette::Window, gDark ? QColor(0x17, 0x16, 0x14) : QColor(0xe9, 0xe1, 0xcd));
    pal.setColor(QPalette::WindowText, kInk);
    pal.setColor(QPalette::Base, kPaper);
    pal.setColor(QPalette::Text, kInk);
    pal.setColor(QPalette::Button, gDark ? QColor(0x2c, 0x2a, 0x25) : QColor(0xf1, 0xea, 0xd8));
    pal.setColor(QPalette::ButtonText, kInk);
    pal.setColor(QPalette::Highlight, kInk);
    pal.setColor(QPalette::HighlightedText, kPaper);
    pal.setColor(QPalette::AlternateBase, kHover);
    pal.setColor(QPalette::PlaceholderText, kPencil);
    pal.setColor(QPalette::ToolTipBase, kInk);
    pal.setColor(QPalette::ToolTipText, kPaper);
    pal.setColor(QPalette::Link, kRed);
    pal.setColor(QPalette::Mid, gDark ? QColor(0x4b, 0x46, 0x3d) : QColor(0xcf, 0xc4, 0xa8));
    pal.setColor(QPalette::Light, gDark ? QColor(0x3a, 0x36, 0x30) : QColor(0xff, 0xfd, 0xf6));
    pal.setColor(QPalette::Dark, gDark ? QColor(0x12, 0x11, 0x10) : QColor(0xb9, 0xb0, 0x9c));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        pal.setColor(QPalette::Disabled, role, kPencil);
    qApp->setPalette(pal);
    qApp->setStyleSheet(themed(kSelectionCss));
    for (QWidget* w : QApplication::allWidgets()) {
        const QVariant css = w->property("lightCss");
        if (css.isValid())
            w->setStyleSheet(themed(css.toString()));
        w->update();
    }
}

void setThemeMode(int mode)
{
    gThemeMode = std::clamp(mode, 0, 2);
    QSettings().setValue("leadsheet/theme", gThemeMode);
    applyTheme();
}


// Every option the classic window had, grouped into tabs. Changes apply live; sync() re-reads the
// session after the toolbar or a routine changes it.
class SettingsDialog : public QDialog {
public:
    SettingsDialog(Session* s, bool* showGuides, std::function<void()> changed, QWidget* parent)
        : QDialog(parent), s_(s), showGuides_(showGuides), changed_(std::move(changed))
    {
        setWindowTitle("Settings");
        styleWidget(this, QString(kDialogCss) + kSelectionCss);
        auto* v = new QVBoxLayout(this);
        auto* tabs = new QTabWidget;
        tabs->addTab(harmonyTab(), "Harmony");
        tabs->addTab(timeTab(), "Time");
        tabs->addTab(bandTab(), "Band");
        tabs->addTab(trainersTab(), "Trainers");
        tabs->addTab(instrumentTab(), "Instrument");
        tabs->addTab(displayTab(), "Display");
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

        auto* ahead = combo({"Next chord", "Next 2 chords", "Next 3 chords", "Next 4 chords", "Only in the last bar (sight-reading)"},
                            {1, 2, 3, 4, 0}, [this] { return s_->lookAhead; }, [this](int v) { s_->lookAhead = v; });
        ahead->setObjectName("lookAhead");
        form->addRow("Show what's coming", ahead);
        form->addRow(note("For random changes and the other exercises: upcoming chords are pencilled in ahead, with their guide tones."));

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

    QWidget* displayTab()
    {
        auto* w = new QWidget;
        auto* form = new QFormLayout(w);
        auto* theme = combo({"Light", "Dark", "Match system"}, {LightTheme, DarkTheme, SystemTheme},
                            [] { return gThemeMode; }, [](int v) { setThemeMode(v); });
        theme->setObjectName("themeCombo");
        form->addRow("Theme", theme);
        form->addRow(note("Dark is a dim page that's easier on the eyes early or late. \"Match system\" follows your desktop."));
        auto* clef = combo({"Treble", "Bass"}, {0, 1}, [this] { return s_->bassClef ? 1 : 0; }, [this](int v) { s_->bassClef = v == 1; });
        clef->setObjectName("clefCombo");
        form->addRow("Clef for scales", clef);
        form->addRow(note("Scale patterns are written on a staff in this clef, at the octave that needs fewest ledger lines."));
        return w;
    }

    Session* s_;
    bool* showGuides_;
    std::function<void()> changed_;
    QVector<std::function<void()>> syncers_;
};

// ------------------------------------------------------------------ today's routine

// One exercise in the picker: click to choose it, double-click to take it straight away.
class ExerciseCard : public QFrame {
public:
    std::function<void()> clicked, doubleClicked;

protected:
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && clicked)
            clicked();
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && doubleClicked)
            doubleClicked();
    }
};

// Choose an exercise to add to the routine, or to put in place of one that's there. Every exercise is
// shown as a card: what it works on, its goal, and what you'll hear (key, meter, tempo, feel, trainers).
// Filter by focus or type to search; arrows move, Enter picks.
class ExercisePicker : public QDialog {
public:
    ExercisePicker(const QVector<Exercise>& choices, const std::function<QString(int)>& noteName, const QString& heading,
                   const QString& pickText, int current, QWidget* parent)
        : QDialog(parent), choices_(choices), current_(current)
    {
        setObjectName("exercisePicker");
        setWindowTitle(heading);
        styleWidget(this, QString(kDialogCss) + kSelectionCss);
        auto* outer = new QVBoxLayout(this);
        outer->setContentsMargins(28, 22, 28, 22);

        auto* title = new QLabel(heading);
        title->setFont(serif(26, true));
        outer->addWidget(title);

        search_ = new QLineEdit;
        search_->setObjectName("exerciseSearch");
        search_->setPlaceholderText("Search: blues, 7/8, ballad, guide tones…");
        search_->setClearButtonEnabled(true);
        search_->installEventFilter(this);
        connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
        connect(search_, &QLineEdit::returnPressed, this, [this] { pick(selected_); });
        outer->addWidget(search_);

        // Focus filters: All, then each focus in the order they first appear.
        auto* chips = new QHBoxLayout;
        chips->setSpacing(4);
        QStringList foci{"All"};
        for (const auto& e : choices_)
            if (!e.focus.isEmpty() && !foci.contains(e.focus))
                foci << e.focus;
        auto* group = new QButtonGroup(this);
        for (const QString& f : foci) {
            int n = 0;
            for (const auto& e : choices_)
                n += f == "All" || e.focus == f;
            auto* b = new QPushButton(QString("%1  %2").arg(f).arg(n));
            b->setObjectName("exerciseFocus" + f);
            b->setCheckable(true);
            b->setChecked(f == "All");
            b->setFocusPolicy(Qt::NoFocus);
            styleWidget(b, "QPushButton { background: transparent; color: #6a6253; border: 1px solid #cfc4a8;"
                           "  border-radius: 11px; padding: 2px 10px; font-weight: normal; }"
                           "QPushButton:hover { color: #b83228; border-color: #b83228; }"
                           "QPushButton:checked { background: #1d1a16; color: #f6f0e1; border-color: #1d1a16; }");
            group->addButton(b);
            connect(b, &QPushButton::clicked, this, [this, f] {
                focus_ = f == "All" ? QString() : f;
                filter();
            });
            chips->addWidget(b);
        }
        chips->addStretch(1);
        outer->addLayout(chips);
        outer->addSpacing(4);

        auto* scroll = scroll_ = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* host = new QWidget;
        host->setObjectName("exerciseChoices");
        styleWidget(host, "#exerciseChoices { background: transparent; }");
        styleWidget(scroll->viewport(), "background: transparent;");
        auto* list = new QVBoxLayout(host);
        list->setContentsMargins(0, 0, 6, 0);
        list->setSpacing(6);
        for (int i = 0; i < choices_.size(); ++i) {
            const Exercise& e = choices_[i];
            auto* card = new ExerciseCard;
            card->setObjectName(QString("exerciseChoice%1").arg(i));
            card->setCursor(Qt::PointingHandCursor);
            auto* v = new QVBoxLayout(card);
            v->setContentsMargins(14, 10, 14, 10);
            v->setSpacing(3);
            auto* head = new QHBoxLayout;
            auto* name = new QLabel(titleHtml(i));
            name->setWordWrap(true);
            names_ << name;
            head->addWidget(name, 1);
            auto* tag = new QLabel(e.focus.toUpper());
            tag->setObjectName("exerciseTag");
            styleWidget(tag, "#exerciseTag { color: #b83228; font-size: 11px; font-weight: bold; letter-spacing: 1px; }");
            head->addWidget(tag, 0, Qt::AlignTop);
            v->addLayout(head);
            auto* goal = new QLabel(themed("<i style='color:#6a6253'>%1</i>").arg(e.goal.toHtmlEscaped()));
            goal->setWordWrap(true);
            v->addWidget(goal);
            const QStringList facts = describeExercise(e, noteName);
            auto* details = new QLabel(facts.join("  ·  "));
            details->setObjectName("exerciseDetails");
            details->setWordWrap(true);
            styleWidget(details, "#exerciseDetails { color: #8a8478; font-size: 12px; }");
            v->addWidget(details);
            for (auto* l : card->findChildren<QLabel*>())
                l->setAttribute(Qt::WA_TransparentForMouseEvents);
            card->clicked = [this, i] { select(i); };
            card->doubleClicked = [this, i] { pick(i); };
            // Searchable: title, goal, focus and the facts.
            haystack_ << QStringList{e.title, e.goal, e.focus, facts.join(' ')}.join(' ');
            cards_ << card;
            list->addWidget(card);
        }
        list->addStretch(1);
        scroll->setWidget(host);
        outer->addWidget(scroll, 1);

        auto* h = new QHBoxLayout;
        // Scales come in several patterns: pick one for the selected scale.
        patternLabel_ = new QLabel("Pattern");
        patternLabel_->setFont(serif(14, false, true));
        h->addWidget(patternLabel_);
        pattern_ = new QComboBox;
        pattern_->setObjectName("exercisePattern");
        pattern_->setToolTip("How the selected scale is played: up and down, in 3rds, groups of 4 …");
        for (const auto& pat : scales::patterns())
            pattern_->addItem(pat.name, pat.about);
        for (int k = 0; k < pattern_->count(); ++k)
            pattern_->setItemData(k, scales::patterns()[k].about, Qt::ToolTipRole);
        connect(pattern_, &QComboBox::currentIndexChanged, this, [this](int p) {
            if (selected_ < 0 || choices_[selected_].practice.scale < 0)
                return;
            setScalePattern(choices_[selected_], p);
            names_[selected_]->setText(titleHtml(selected_));
        });
        h->addWidget(pattern_);
        h->addStretch(1);
        auto* cancel = new QPushButton("Cancel");
        cancel->setProperty("flat", "1");
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        h->addWidget(cancel);
        pickButton_ = new QPushButton(pickText);
        pickButton_->setObjectName("exercisePick");
        pickButton_->setMinimumWidth(140);
        connect(pickButton_, &QPushButton::clicked, this, [this] { pick(selected_); });
        h->addWidget(pickButton_);
        outer->addLayout(h);

        select(std::max(0, current));
        resize(700, 660);
        search_->setFocus();
    }

    // The exercise picked (with the pattern chosen, for a scale), or -1.
    int chosen = -1;
    Exercise chosenExercise() const { return choices_.value(chosen); }

private:
    QString titleHtml(int i) const
    {
        return QString("<b style='font-size:16px'>%1</b>%2")
            .arg(choices_[i].title.toHtmlEscaped(), i == current_ ? themed("  <i style='color:#8a8478'>(current)</i>") : QString());
    }

    void select(int i)
    {
        selected_ = i;
        const bool scale = i >= 0 && choices_[i].practice.scale >= 0;
        patternLabel_->setVisible(scale);
        pattern_->setVisible(scale);
        if (scale) {
            const QSignalBlocker block(pattern_);
            pattern_->setCurrentIndex(choices_[i].practice.scalePattern);
        }
        for (int k = 0; k < cards_.size(); ++k)
            styleWidget(cards_[k], QString("#%1 { background: %2; border: 1px solid %3; border-left: 4px solid %4; border-radius: 4px; }"
                                           "#%1:hover { border-top-color: #b9b09c; border-right-color: #b9b09c; border-bottom-color: #b9b09c; }")
                                       .arg(cards_[k]->objectName(), k == i ? "#fffdf6" : "#fbf7ec",
                                            k == i ? "#b83228" : "#d8ceb4", k == i ? "#b83228" : "#d8ceb4"));
        pickButton_->setEnabled(i >= 0);
        if (i >= 0)
            QTimer::singleShot(0, this, [this, i] {
                if (i < cards_.size())
                    scroll_->ensureWidgetVisible(cards_[i], 0, 8);
            });
    }

    void pick(int i)
    {
        if (i < 0 || i >= choices_.size() || cards_[i]->isHidden())
            return;
        chosen = i;
        accept();
    }

    // Shows the cards matching the focus and every word typed; keeps the selection on a visible card.
    void filter()
    {
        const QStringList words = search_->text().split(' ', Qt::SkipEmptyParts);
        int firstVisible = -1;
        for (int i = 0; i < cards_.size(); ++i) {
            bool show = focus_.isEmpty() || choices_[i].focus == focus_;
            for (const QString& w : words)
                show = show && haystack_[i].contains(w, Qt::CaseInsensitive);
            cards_[i]->setVisible(show);
            if (show && firstVisible < 0)
                firstVisible = i;
        }
        if (selected_ < 0 || cards_[selected_]->isHidden())
            select(firstVisible);
        // Back to the top of the shorter list, then to the selection once it's laid out.
        scroll_->verticalScrollBar()->setValue(0);
        QTimer::singleShot(0, this, [this] {
            if (selected_ >= 0 && !cards_[selected_]->isHidden())
                scroll_->ensureWidgetVisible(cards_[selected_], 0, 8);
        });
    }

    // Up / Down in the search box move through the visible cards.
    bool eventFilter(QObject* o, QEvent* ev) override
    {
        if (o == search_ && ev->type() == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent*>(ev)->key();
            if (key == Qt::Key_Down || key == Qt::Key_Up) {
                const int step = key == Qt::Key_Down ? 1 : -1;
                for (int i = selected_ + step; i >= 0 && i < cards_.size(); i += step)
                    if (!cards_[i]->isHidden()) {
                        select(i);
                        break;
                    }
                return true;
            }
        }
        return QDialog::eventFilter(o, ev);
    }

    QVector<Exercise> choices_;
    QVector<ExerciseCard*> cards_;
    QVector<QLabel*> names_;
    QStringList haystack_;
    QLabel* patternLabel_;
    QComboBox* pattern_;
    int current_ = -1;
    QLineEdit* search_;
    QScrollArea* scroll_;
    QPushButton* pickButton_;
    QString focus_;
    int selected_ = -1;
};

// The plan, as an index card: what you'll do today and why. Pick a length from 5 minutes to 2 hours.
class RoutineDialog : public QDialog {
public:
    RoutineDialog(Session* s, QWidget* parent) : QDialog(parent), s_(s)
    {
        setWindowTitle("Today's routine");
        styleWidget(this, QString(kDialogCss) + kSelectionCss);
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
        auto* scroll = scroll_ = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* listHost = new QWidget;
        listHost->setObjectName("routineList");
        styleWidget(listHost, "#routineList { background: transparent; }");
        styleWidget(scroll->viewport(), "background: transparent;");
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

        // Add any exercise to the end of the plan, 5 minutes to start with.
        auto* add = new QPushButton("＋ Add exercise…");
        add->setObjectName("routineAdd");
        add->setProperty("flat", "1");
        add->setToolTip("Choose another exercise to add to the end of the plan");
        {
            const PracticeSummary sum = summarize(s_->log().sessions(), QDate::currentDate());
            QRandomGenerator rng(QRandomGenerator::global()->generate());
            catalog_ = exerciseCatalog(sum, rng);
        }
        connect(add, &QPushButton::clicked, this, [this] {
            const auto i = choose("Add an exercise", "Add", -1);
            if (!i)
                return;
            plan << *i;
            showPlan();
            // Once the new row is laid out, scroll down to it.
            QTimer::singleShot(0, this, [this] { scroll_->verticalScrollBar()->setValue(scroll_->verticalScrollBar()->maximum()); });
        });
        h->addWidget(add);
        h->addStretch(1);
        auto* cancel = new QPushButton("Not now");
        cancel->setProperty("flat", "1");
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        h->addWidget(cancel);
        start_ = new QPushButton;
        start_->setObjectName("startRoutine");
        start_->setMinimumWidth(170);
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
        const PracticeSummary sum = summarize(s_->log().sessions(), QDate::currentDate());
        QRandomGenerator rng(seed_);
        plan = buildRoutine(sum, rng, length_->value());
        key_ = plan.first().practice.key; // the warm-up is in the weakest key

        int keys = 0;
        for (int k : sum.weekKeySeconds)
            keys += k > 0;
        QStringList stats;
        stats << (sum.streakDays > 0 ? QString("%1-day streak").arg(sum.streakDays) : QString("No streak yet"));
        stats << QString("%1 this week").arg(formatDuration(sum.weekSeconds));
        stats << QString("%1 of 12 keys").arg(keys);
        stats_ = stats.join(" · ");
        showPlan();
    }

    // One row per exercise: what and why, − / + for its length, × to take it out.
    void showPlan()
    {
        // Rows go now (not later), so their buttons' names are free for the new rows. A row whose ×
        // was just clicked is still in its click handler, so it's deleted once that returns.
        while (auto* item = list_->takeAt(0)) {
            if (auto* w = item->widget()) {
                w->hide();
                w->setParent(nullptr);
                w->deleteLater();
            }
            delete item;
        }
        for (int i = 0; i < plan.size(); ++i) {
            auto* row = new QFrame;
            row->setObjectName("routineRow");
            styleWidget(row, "#routineRow { border-top: 1px solid #d8ceb4; }");
            auto* h = new QHBoxLayout(row);
            h->setContentsMargins(0, 8, 0, 8);
            auto* text = new QLabel(themed("<table width='100%'><tr><td width='34' valign='top' style='font-size:22px;"
                                            "font-weight:bold;color:#b83228'>%1.</td><td><b style='font-size:16px'>%2</b><br>"
                                            "<i style='color:#6a6253'>%3</i></td></tr></table>")
                                        .arg(i + 1)
                                        .arg(plan[i].title.toHtmlEscaped(), plan[i].goal.toHtmlEscaped()));
            text->setWordWrap(true);
            h->addWidget(text, 1);

            // − / + move this exercise's length to the next multiple of 5 minutes (7 → 10 or 5).
            auto* mins = new QLabel;
            mins->setObjectName(QString("routineMinutes%1").arg(i));
            mins->setMinimumWidth(52);
            mins->setAlignment(Qt::AlignCenter);
            auto step = [this, i, mins](int by) {
                plan[i].minutes = stepMinutes(plan[i].minutes, by > 0);
                mins->setText(QString("%1 min").arg(plan[i].minutes));
                refreshTotal();
            };
            for (int by : {-5, 5}) {
                auto* b = new QPushButton(by < 0 ? "−" : "+");
                b->setObjectName(QString(by < 0 ? "routineLess%1" : "routineMore%1").arg(i));
                styleWidget(b, "QPushButton { background: #fffdf6; color: #1d1a16; border: 1px solid #cfc4a8; border-radius: 4px;"
                               "  padding: 0; min-width: 26px; max-width: 26px; min-height: 24px; max-height: 24px; font-size: 16px; font-weight: bold; }"
                               "QPushButton:hover { border-color: #b83228; color: #b83228; }");
                b->setFixedSize(28, 26);
                b->setFocusPolicy(Qt::NoFocus);
                b->setToolTip(by < 0 ? "Less time (in 5-minute steps)" : "More time (in 5-minute steps)");
                connect(b, &QPushButton::clicked, this, [step, by] { step(by); });
                h->addWidget(b, 0, Qt::AlignTop);
                if (by < 0)
                    h->addWidget(mins, 0, Qt::AlignTop);
            }
            mins->setText(QString("%1 min").arg(plan[i].minutes));

            // ✎ puts a different exercise in its place, for the same time.
            auto* change = new QPushButton("✎");
            change->setObjectName(QString("routineChange%1").arg(i));
            styleWidget(change, "QPushButton { background: transparent; color: #8a8478; border: none; padding: 0;"
                                "  min-width: 26px; max-width: 26px; min-height: 24px; max-height: 24px; font-size: 17px; }"
                                "QPushButton:hover { color: #b83228; }");
            change->setFixedSize(28, 26);
            change->setFocusPolicy(Qt::NoFocus);
            change->setToolTip("Swap this for a different exercise (keeps its time)");
            connect(change, &QPushButton::clicked, this, [this, i] {
                if (i >= plan.size())
                    return;
                const auto k = choose(QString("Change exercise %1").arg(i + 1), "Use this", i);
                if (!k)
                    return;
                const int minutes = plan[i].minutes;
                plan[i] = *k;
                plan[i].minutes = minutes;
                showPlan();
            });
            h->addSpacing(4);
            h->addWidget(change, 0, Qt::AlignTop);

            auto* remove = new QPushButton("×");
            remove->setObjectName(QString("routineRemove%1").arg(i));
            styleWidget(remove, "QPushButton { background: transparent; color: #8a8478; border: none; padding: 0;"
                                "  min-width: 26px; max-width: 26px; min-height: 24px; max-height: 24px; font-size: 18px; }"
                                "QPushButton:hover { color: #b83228; }"
                                "QPushButton:disabled { color: transparent; }");
            remove->setFixedSize(28, 26);
            remove->setFocusPolicy(Qt::NoFocus);
            remove->setToolTip("Take this exercise out of today's plan");
            remove->setEnabled(plan.size() > 1); // keep at least one
            connect(remove, &QPushButton::clicked, this, [this, i] {
                if (plan.size() <= 1 || i >= plan.size())
                    return;
                plan.remove(i);
                showPlan();
            });
            h->addWidget(remove, 0, Qt::AlignTop);
            list_->addWidget(row);
        }
        list_->addStretch(1);
        refreshTotal();
    }

    // Opens the exercise picker. When changing plan[current], that exercise is offered as it is now
    // (same progression, key and goal) in place of its kind in the catalogue, marked "current".
    std::optional<Exercise> choose(const QString& heading, const QString& pickText, int current)
    {
        QVector<Exercise> choices = catalog_;
        int mark = -1;
        if (current >= 0 && current < plan.size()) {
            for (int k = 0; k < choices.size() && mark < 0; ++k)
                if (choices[k].id == plan[current].id) {
                    choices[k] = plan[current];
                    mark = k;
                }
            if (mark < 0) // not in the catalogue: offer it first
                choices.prepend(plan[current]), mark = 0;
        }
        ExercisePicker picker(choices, [this](int pc) { return s_->note(pc); }, heading, pickText, mark, this);
        if (picker.exec() != QDialog::Accepted)
            return std::nullopt;
        Exercise e = picker.chosenExercise();
        e.minutes = 5;
        return e;
    }

    // The total follows the per-exercise minutes.
    void refreshTotal()
    {
        int total = 0;
        for (const auto& e : plan)
            total += e.minutes;
        sub_->setText(QString("%1 of practice around %2, your least-practised key.   %3")
                          .arg(formatMinutes(total))
                          .arg(s_->note(key_))
                          .arg(stats_));
        start_->setText(QString("Start  (%1)").arg(formatMinutes(total)));
    }

    Session* s_;
    QSpinBox* length_;
    QLabel* sub_;
    QVBoxLayout* list_;
    QScrollArea* scroll_;
    QPushButton* start_;
    QString stats_;
    int key_ = 0;
    QVector<Exercise> catalog_;
    quint32 seed_ = QRandomGenerator::global()->generate();
};

// ------------------------------------------------------------------ tune picker

// One thing you can practise: a song, a progression or an exercise. `data` is (TuneKind, index).
struct TuneEntry {
    QString title;
    QString detail;
    int category = 0; // index into kTuneCategories
    QPoint data;
};

const char* const kTuneCategories[] = {"Songs", "Setlist", "Progressions", "Scales", "Exercises"};
constexpr int kCatSongs = 0, kCatSetlist = 1, kCatProgressions = 2, kCatScales = 3, kCatExercises = 4, kCatCount = 5;
constexpr int kRoleHeading = Qt::UserRole + 1;
constexpr int kRoleDetail = Qt::UserRole + 2;
constexpr int kRoleData = Qt::UserRole + 3;
constexpr int kRoleMark = Qt::UserRole + 4; // "＋", "✓" or "×" at the right edge: setlist add \/ in \/ remove
constexpr int kMarkWidth = 34;

// Rows: title on the left, a pencilled detail (composer, key, Roman numerals…) on the right.
class TuneDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& i) const override
    {
        return {opt.rect.width(), i.data(kRoleHeading).toBool() ? 30 : 34};
    }

    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& i) const override
    {
        p->save();
        const QString mark = i.data(kRoleMark).toString();
        const QRect r = opt.rect.adjusted(14, 0, mark.isEmpty() ? -14 : -14 - kMarkWidth, 0);
        if (i.data(kRoleHeading).toBool()) {
            QFont f = serif(12, true);
            f.setCapitalization(QFont::AllUppercase);
            f.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
            p->setFont(f);
            p->setPen(kRed);
            p->drawText(r.adjusted(0, 8, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, i.data().toString());
            p->restore();
            return;
        }
        const bool selected = opt.state & QStyle::State_Selected;
        const bool hover = opt.state & QStyle::State_MouseOver;
        if (selected)
            p->fillRect(opt.rect, kInk);
        else if (hover)
            p->fillRect(opt.rect, kHover);
        QFont title = serif(16, i.data(Qt::UserRole).toBool());
        p->setFont(title);
        p->setPen(selected ? kPaper : kInk);
        const QString detail = i.data(kRoleDetail).toString();
        const QFontMetrics tm(title);
        const int titleW = std::min(tm.horizontalAdvance(i.data().toString()), int(r.width() * 0.62));
        p->drawText(QRect(r.left(), r.top(), titleW + 2, r.height()), Qt::AlignLeft | Qt::AlignVCenter,
                    tm.elidedText(i.data().toString(), Qt::ElideRight, titleW + 2));
        p->setFont(serif(13, false, true));
        p->setPen(selected ? kSelDetail : kPencil);
        const QRect dr(r.left() + titleW + 16, r.top(), r.width() - titleW - 16, r.height());
        p->drawText(dr, Qt::AlignRight | Qt::AlignVCenter, p->fontMetrics().elidedText(detail, Qt::ElideRight, dr.width()));
        if (!mark.isEmpty()) {
            const QRect mr(opt.rect.right() - kMarkWidth - 6, opt.rect.top(), kMarkWidth, opt.rect.height());
            QFont mf = serif(18, true);
            p->setFont(mf);
            p->setPen(mark == "✓" ? (selected ? kPaper : kRed) : (selected ? kSelDetail : kPencil));
            p->drawText(mr, Qt::AlignCenter, mark);
        }
        p->restore();
    }
};

// Looks like a drop-down: the name on the left, an arrow on the right.
class TuneButton : public QPushButton {
public:
    using QPushButton::QPushButton;

protected:
    void paintEvent(QPaintEvent* e) override
    {
        QPushButton::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(kInk);
        const QPointF c(width() - 16, height() / 2.0 + 1);
        p.drawPolygon(QPolygonF{c + QPointF(-4.5, -2.5), c + QPointF(4.5, -2.5), c + QPointF(0, 3)});
    }
};

// A pop-up under the Tune button: search box, a tab per category, and the list. Type to search across
// everything; arrows and Enter pick; Esc closes.
class TunePicker : public QFrame {
public:
    std::function<void(QPoint)> picked;
    std::function<void()> openFolder, reload, writeOwn;
    std::function<void()> practiseSetlist;
    std::function<void()> setlistChanged; // after the picker edits *setlist (save it)
    Setlist* setlist = nullptr;

    explicit TunePicker(QWidget* parent) : QFrame(parent, Qt::Popup)
    {
        setObjectName("tunePicker");
        styleWidget(this, "#tunePicker { background: #fbf7ec; border: 1px solid #b9b09c; }"
                      "QLineEdit { background: #fffdf6; border: 1px solid #cfc4a8; border-radius: 4px;"
                      "  padding: 7px 10px; font-size: 15px; color: #1d1a16; }"
                      "QPushButton[tab=\"1\"] { background: transparent; border: none; border-bottom: 2px solid transparent;"
                      "  padding: 6px 10px; color: #6a6253; font-weight: bold; }"
                      "QPushButton[tab=\"1\"]:checked { color: #1d1a16; border-bottom-color: #b83228; }"
                      "QPushButton[tab=\"1\"]:hover { color: #b83228; }"
                      "QPushButton[link=\"1\"] { background: transparent; border: none; color: #b83228; padding: 4px 6px; }"
                      "QPushButton[link=\"1\"]:hover { text-decoration: underline; }"
                      "QListWidget { background: transparent; border: none; border-top: 1px solid #d8ceb4; outline: 0; }");
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(14, 14, 14, 8);
        v->setSpacing(8);

        search_ = new QLineEdit;
        search_->setObjectName("tuneSearch");
        search_->setPlaceholderText("Search songs, progressions and exercises…");
        search_->setClearButtonEnabled(true);
        search_->installEventFilter(this);
        connect(search_, &QLineEdit::textChanged, this, [this] { fill(); });
        v->addWidget(search_);

        auto* tabs = new QHBoxLayout;
        tabs->setSpacing(4);
        group_ = new QButtonGroup(this);
        group_->setExclusive(false); // while searching no tab is selected
        for (int c = 0; c < kCatCount; ++c) {
            auto* b = new QPushButton;
            b->setProperty("tab", "1");
            b->setObjectName(QString("tab-") + kTuneCategories[c]);
            b->setCheckable(true);
            b->setFocusPolicy(Qt::NoFocus);
            b->setCursor(Qt::PointingHandCursor);
            group_->addButton(b, c);
            tabs->addWidget(b);
        }
        tabs->addStretch(1);
        connect(group_, &QButtonGroup::idClicked, this, [this](int c) {
            category_ = c;
            search_->clear(); // a tab shows its whole list
            fill();
            search_->setFocus();
        });
        v->addLayout(tabs);

        list_ = new QListWidget;
        list_->setObjectName("tuneList");
        list_->setItemDelegate(new TuneDelegate(list_));
        list_->setMouseTracking(true);
        list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list_->viewport()->installEventFilter(this); // clicks: the mark toggles the setlist, the rest picks
        list_->setDragDropMode(QAbstractItemView::NoDragDrop);
        connect(list_->model(), &QAbstractItemModel::rowsMoved, this, [this] { readSetlistOrder(); });
        v->addWidget(list_, 1);

        footer_ = new QHBoxLayout;
        auto link = [this](const QString& text, std::function<void()>* action) {
            auto* b = new QPushButton(text);
            b->setProperty("link", "1");
            b->setFocusPolicy(Qt::NoFocus);
            b->setCursor(Qt::PointingHandCursor);
            connect(b, &QPushButton::clicked, this, [this, action] {
                hide();
                if (*action)
                    (*action)();
            });
            footer_->addWidget(b);
            return b;
        };
        writeLink_ = link("✎ Write my own tune", &writeOwn);
        footer_->addStretch(1);
        folderLink_ = link("Open my songs folder…", &openFolder);
        reloadLink_ = link("Reload songs", &reload);

        // Setlist tab: how many choruses of each song, and play it through.
        chorusLabel_ = new QLabel("Play each song");
        chorusLabel_->setStyleSheet("color: #6a6253; font-style: italic;");
        footer_->insertWidget(0, chorusLabel_);
        choruses_ = new QSpinBox;
        choruses_->setObjectName("setlistChoruses");
        choruses_->setRange(1, 16);
        choruses_->setSuffix(" ×");
        choruses_->setFocusPolicy(Qt::ClickFocus);
        connect(choruses_, &QSpinBox::valueChanged, this, [this](int v) {
            if (setlist && setlist->choruses != v) {
                setlist->choruses = v;
                if (setlistChanged)
                    setlistChanged();
            }
        });
        footer_->insertWidget(1, choruses_);
        clearLink_ = new QPushButton("Clear");
        clearLink_->setProperty("link", "1");
        clearLink_->setFocusPolicy(Qt::NoFocus);
        connect(clearLink_, &QPushButton::clicked, this, [this] {
            if (!setlist || setlist->songs.isEmpty())
                return;
            setlist->songs.clear();
            if (setlistChanged)
                setlistChanged();
            fill();
        });
        footer_->addWidget(clearLink_);
        practiseLink_ = link("▶ Practise setlist", &practiseSetlist);
        practiseLink_->setObjectName("practiseSetlist");
        practiseLink_->setStyleSheet("font-weight: bold;");
        v->addLayout(footer_);
        resize(560, 520);
    }

    void setEntries(QVector<TuneEntry> entries)
    {
        entries_ = std::move(entries);
    }

    // Opens under `anchor` on the tab holding `current`, with it selected.
    void popup(QWidget* anchor, QPoint current)
    {
        current_ = current;
        for (const auto& e : entries_)
            if (e.data == current)
                category_ = e.category;
        search_->clear();
        fill();
        QPoint pos = anchor->mapToGlobal(QPoint(0, anchor->height() + 2));
        if (const QScreen* screen = anchor->screen()) {
            const QRect avail = screen->availableGeometry();
            pos.setX(std::min(pos.x(), avail.right() - width()));
            pos.setY(std::min(pos.y(), avail.bottom() - height()));
        }
        move(pos);
        show();
        search_->setFocus();
    }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (o == search_ && e->type() == QEvent::KeyPress) {
            auto* k = static_cast<QKeyEvent*>(e);
            switch (k->key()) {
            case Qt::Key_Down:
            case Qt::Key_Up: {
                const int dir = k->key() == Qt::Key_Down ? 1 : -1;
                // Ctrl+arrows reorder the setlist.
                if ((k->modifiers() & Qt::ControlModifier) && category_ == kCatSetlist && search_->text().isEmpty()) {
                    moveInSetlist(list_->currentRow(), list_->currentRow() + dir);
                    return true;
                }
                step(dir);
                return true;
            }
            case Qt::Key_PageDown: step(8); return true;
            case Qt::Key_PageUp: step(-8); return true;
            case Qt::Key_Return:
            case Qt::Key_Enter:
                // Ctrl+Enter adds the selected song to the setlist (or takes it out).
                if (k->modifiers() & Qt::ControlModifier)
                    toggleMark(list_->currentItem());
                else
                    choose(list_->currentItem());
                return true;
            case Qt::Key_Delete:
                if (category_ == kCatSetlist && search_->text().isEmpty()) {
                    toggleMark(list_->currentItem());
                    return true;
                }
                break;
            case Qt::Key_Tab:
            case Qt::Key_Backtab: {
                // Tab moves between categories.
                category_ = (category_ + (k->key() == Qt::Key_Tab ? 1 : kCatCount - 1)) % kCatCount;
                search_->clear();
                fill();
                return true;
            }
            default: break;
            }
        }
        if (list_ && o == list_->viewport() && e->type() == QEvent::MouseButtonRelease) {
            auto* m = static_cast<QMouseEvent*>(e);
            if (m->button() == Qt::LeftButton) {
                QListWidgetItem* it = list_->itemAt(m->position().toPoint());
                if (it && !it->data(kRoleMark).toString().isEmpty()
                    && m->position().x() > list_->viewport()->width() - kMarkWidth - 12)
                    toggleMark(it);
                else
                    choose(it);
                return true;
            }
        }
        return QFrame::eventFilter(o, e);
    }

private:
    static QString songId(QPoint d) { return d.x() == SongTune ? songLibrary().value(d.y()).id : QString(); }

    // ＋ adds to the setlist, ✓ and × take it out.
    void toggleMark(QListWidgetItem* it)
    {
        if (!it || !setlist)
            return;
        const QString id = songId(it->data(kRoleData).toPoint());
        if (id.isEmpty())
            return;
        const int row = list_->currentRow();
        const int scroll = list_->verticalScrollBar()->value();
        setlist->toggle(id);
        if (setlistChanged)
            setlistChanged();
        fill();
        list_->verticalScrollBar()->setValue(scroll);
        if (row >= 0)
            list_->setCurrentRow(std::min(row, list_->count() - 1));
    }

    void moveInSetlist(int from, int to)
    {
        if (!setlist || to < 0 || to >= setlist->songs.size())
            return;
        setlist->move(from, to);
        if (setlistChanged)
            setlistChanged();
        fill();
        list_->setCurrentRow(to);
    }

    // After a drag on the Setlist tab: the list's order is the new setlist order.
    void readSetlistOrder()
    {
        if (!setlist || category_ != kCatSetlist || filling_)
            return;
        QStringList order;
        for (int i = 0; i < list_->count(); ++i)
            if (const QString id = songId(list_->item(i)->data(kRoleData).toPoint()); !id.isEmpty())
                order << id;
        if (order.size() == setlist->songs.size() && order != setlist->songs) {
            setlist->songs = order;
            if (setlistChanged)
                setlistChanged();
        }
    }

    void fill()
    {
        const QString q = search_->text().trimmed();
        const bool searching = !q.isEmpty();
        filling_ = true;
        const bool onSetlist = !searching && category_ == kCatSetlist;
        for (int c = 0; c < kCatCount; ++c) {
            group_->button(c)->setChecked(!searching && c == category_);
            int n = 0;
            for (const auto& e : entries_)
                n += e.category == c;
            if (c == kCatSetlist)
                n = setlist ? int(setlist->songs.size()) : 0;
            group_->button(c)->setText(QString("%1  %2").arg(kTuneCategories[c]).arg(n));
        }
        folderLink_->setVisible(searching || category_ == kCatSongs);
        reloadLink_->setVisible(searching || category_ == kCatSongs);
        writeLink_->setVisible(!onSetlist);
        for (QWidget* w : {static_cast<QWidget*>(chorusLabel_), static_cast<QWidget*>(choruses_), static_cast<QWidget*>(clearLink_),
                           static_cast<QWidget*>(practiseLink_)})
            w->setVisible(onSetlist);
        if (setlist) {
            const QSignalBlocker b(choruses_);
            choruses_->setValue(setlist->choruses);
        }
        // Drag to reorder, on the Setlist tab only.
        list_->setDragDropMode(onSetlist ? QAbstractItemView::InternalMove : QAbstractItemView::NoDragDrop);

        // The Setlist tab lists the setlist's songs, in order.
        QVector<TuneEntry> shown = entries_;
        if (setlist)
            for (const QString& id : setlist->songs)
                for (const auto& e : entries_)
                    if (e.category == kCatSongs && songId(e.data) == id)
                        shown.push_back({e.title, e.detail, kCatSetlist, e.data});

        list_->clear();
        QListWidgetItem* select = nullptr;
        for (int c = 0; c < kCatCount; ++c) {
            if (!searching && c != category_)
                continue;
            if (searching && c == kCatSetlist)
                continue; // songs already show, with their setlist mark
            bool headed = false;
            for (const auto& e : shown) {
                if (e.category != c)
                    continue;
                if (searching && !e.title.contains(q, Qt::CaseInsensitive) && !e.detail.contains(q, Qt::CaseInsensitive))
                    continue;
                if (searching && !headed) {
                    auto* h = new QListWidgetItem(kTuneCategories[c]);
                    h->setData(kRoleHeading, true);
                    h->setFlags(Qt::NoItemFlags);
                    list_->addItem(h);
                    headed = true;
                }
                auto* it = new QListWidgetItem(e.title);
                it->setData(kRoleDetail, e.detail);
                it->setData(kRoleData, e.data);
                it->setData(Qt::UserRole, e.data == current_); // bold: what's loaded now
                it->setToolTip(e.detail);
                if (setlist && e.category == kCatSongs)
                    it->setData(kRoleMark, setlist->contains(songId(e.data)) ? "✓" : "＋");
                else if (e.category == kCatSetlist)
                    it->setData(kRoleMark, "×");
                if (onSetlist)
                    it->setFlags(it->flags() | Qt::ItemIsDragEnabled);
                list_->addItem(it);
                if (e.data == current_ || (searching && !select))
                    select = it;
            }
        }
        if (list_->count() == 0) {
            auto* none = new QListWidgetItem(onSetlist ? QString("Empty. Add songs with ＋ on the Songs tab (or Ctrl+Enter).")
                                                       : QString("Nothing matches “%1”").arg(q));
            none->setData(kRoleHeading, true);
            none->setFlags(Qt::NoItemFlags);
            list_->addItem(none);
        }
        if (!select)
            for (int i = 0; i < list_->count() && !select; ++i)
                if (list_->item(i)->flags() & Qt::ItemIsSelectable)
                    select = list_->item(i);
        if (select) {
            list_->setCurrentItem(select);
            list_->scrollToItem(select, QAbstractItemView::PositionAtCenter);
        }
        filling_ = false;
    }

    void step(int by)
    {
        int row = list_->currentRow();
        const int dir = by > 0 ? 1 : -1;
        for (int n = std::abs(by); n > 0;) {
            const int next = row + dir;
            if (next < 0 || next >= list_->count())
                break;
            row = next;
            if (list_->item(row)->flags() & Qt::ItemIsSelectable)
                --n;
        }
        if (row >= 0 && row < list_->count() && (list_->item(row)->flags() & Qt::ItemIsSelectable))
            list_->setCurrentRow(row);
    }

    void choose(QListWidgetItem* it)
    {
        if (!it || !(it->flags() & Qt::ItemIsSelectable))
            return;
        const QPoint d = it->data(kRoleData).toPoint();
        hide();
        if (picked)
            picked(d);
    }

    QLineEdit* search_;
    QButtonGroup* group_;
    QListWidget* list_ = nullptr;
    QHBoxLayout* footer_;
    QPushButton *folderLink_, *reloadLink_, *writeLink_, *clearLink_, *practiseLink_;
    QLabel* chorusLabel_;
    QSpinBox* choruses_;
    bool filling_ = false;
    QVector<TuneEntry> entries_;
    int category_ = 0;
    QPoint current_;
};

// ------------------------------------------------------------------ window

class LeadSheetWindow : public QMainWindow {
public:
    LeadSheetWindow()
    {
        setWindowTitle("Improv Toolkit");
        qApp->setStyle(QStyleFactory::create("Fusion"));
        gThemeMode = QSettings().value("leadsheet/theme", LightTheme).toInt();
        applyTheme();
        // "Match system" follows the desktop when it switches between light and dark.
        connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
            if (gThemeMode == SystemTheme) {
                applyTheme();
                refreshThemeButton();
            }
        });
        s_ = new Session(this);
        s_->practice.mode = Mode::FixedProgression;
        s_->practice.progression = 0;
        applyFeel(*s_, 0);
        {
            QSettings st;
            st.beginGroup("leadsheet");
            s_->load(st);
            // Root & fifth replaced walking as the default bass; move saved settings over once.
            if (!st.value("bassRootFifthDefault", false).toBool()) {
                if (s_->mix.bassStyle == BassStyle::Walking)
                    s_->mix.bassStyle = BassStyle::RootFifth;
                st.setValue("bassRootFifthDefault", true);
            }
            showGuides_ =st.value("showGuides", true).toBool();
            showNumerals_ = st.value("showNumerals", false).toBool();
            showMelody_ = st.value("showMelody", true).toBool();
        }

        sheet_ = new Sheet(s_);
        sheet_->showGuides = showGuides_;
        auto* scroll = new QScrollArea;
        scroll->setWidget(sheet_);
        // Keep the current line on screen with the next line below it, for long tunes and journals.
        sheet_->onFollow = [scroll](QRectF r) {
            scroll->ensureVisible(int(r.center().x()), int(r.center().y()), 0, int(r.height() * 1.6));
        };
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        styleWidget(scroll, "QScrollArea { background: #e9e1cd; }");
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
        connect(s_, &Session::chordChanged, this, &LeadSheetWindow::countChorus);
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
        // A routine exercise whose time is up has played to the end of its form: pause, then move on.
        connect(s_, &Session::finished, this, [this] {
            if (!inRoutine() || remainingMs_ > 0)
                return;
            const int at = index_;
            QTimer::singleShot(1500, this, [this, at] {
                if (inRoutine() && index_ == at && !s_->isPlaying())
                    nextExercise();
            });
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
        if (e->key() == Qt::Key_Slash || (e->key() == Qt::Key_K && (e->modifiers() & Qt::ControlModifier))) {
            openTunePicker();
            return;
        }
        QMainWindow::keyPressEvent(e);
    }
    void closeEvent(QCloseEvent* e) override
    {
        s_->stop();
        if (inRoutine() || inSetlist())
            restoreAfterRoutine();
        QSettings st;
        st.beginGroup("leadsheet");
        s_->save(st);
        st.setValue("showGuides", showGuides_);
        st.setValue("showNumerals", showNumerals_);
        st.setValue("showMelody", showMelody_);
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
        styleWidget(tb, css);
        auto label = [&](const QString& t) { tb->addWidget(new QLabel(t)); };

        play_ = new QPushButton("▶  Play");
        play_->setFocusPolicy(Qt::NoFocus);
        connect(play_, &QPushButton::clicked, s_, &Session::toggle);
        tb->addWidget(play_);
        tb->addSeparator();

        label("Tune");
        // The tune button opens a searchable picker (songs, progressions, exercises).
        tune_ = new TuneButton;
        tune_->setObjectName("tune");
        tune_->setFocusPolicy(Qt::NoFocus);
        tune_->setCursor(Qt::PointingHandCursor);
        tune_->setMinimumWidth(250);
        tune_->setToolTip("Choose a song, progression or exercise (Ctrl+K or /)");
        styleWidget(tune_, "QPushButton { background: #f6f0e1; color: #1d1a16; border: 1px solid #cfc4a8;"
                             "  border-radius: 3px; padding: 5px 30px 5px 10px; text-align: left; font-weight: bold; }"
                             "QPushButton:hover { background: #fffdf6; border-color: #b9b09c; }");
        connect(tune_, &QPushButton::clicked, this, &LeadSheetWindow::openTunePicker);
        tb->addWidget(tune_);
        picker_ = new TunePicker(this);
        picker_->picked = [this](QPoint d) { chooseTune(d); };
        picker_->openFolder = [this] { openSongsFolder(); };
        picker_->reload = [this] {
            reloadSongs();
            picker_->setEntries(tuneEntries());
            statusLabel_->setText(songErrors().isEmpty() ? QString("%1 songs loaded.").arg(songLibrary().size())
                                                         : "Couldn't read: " + songErrors().join("; "));
            changed();
        };
        picker_->writeOwn = [this] {
            chooseTune(QPoint(Progression, kCustomProgression));
            statusLabel_->setText("Click any bar to rewrite it, or type the whole tune in ⚙ Settings → Harmony.");
        };
        picker_->setEntries(tuneEntries());
        setlist_ = loadSetlist();
        picker_->setlist = &setlist_;
        picker_->setlistChanged = [this] { saveSetlist(setlist_); };
        picker_->practiseSetlist = [this] { startSetlist(); };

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
        cycle_->setObjectName("roundTheKeys");
        cycle_->setFocusPolicy(Qt::NoFocus);
        cycle_->setToolTip("After each chorus, move the tune to a new key (Settings → Harmony to choose how)");
        connect(cycle_, &QCheckBox::toggled, this, [this](bool on) {
            if (s_->practice.mode == Mode::FixedProgression || s_->practice.mode == Mode::CycledProgression)
                s_->practice.mode = on ? Mode::CycledProgression : Mode::FixedProgression;
            else if (scales::active(s_->practice))
                s_->practice.mode = on ? Mode::CycledChord : Mode::FixedChord;
            changed();
        });
        cycleAction_ = tb->addWidget(cycle_);

        // Scale practice: the pattern and how fast the notes go.
        pattern_ = new QComboBox;
        pattern_->setObjectName("scalePattern");
        pattern_->setFocusPolicy(Qt::NoFocus);
        for (const auto& pt : scales::patterns()) {
            pattern_->addItem(pt.name);
            pattern_->setItemData(pattern_->count() - 1, pt.about, Qt::ToolTipRole);
        }
        connect(pattern_, &QComboBox::activated, this, [this](int i) {
            s_->practice.scalePattern = i;
            changed();
        });
        patternAction_ = tb->addWidget(pattern_);
        rhythm_ = new QComboBox;
        rhythm_->setObjectName("scaleRhythm");
        rhythm_->setFocusPolicy(Qt::NoFocus);
        for (int n = 1; n <= 4; ++n)
            rhythm_->addItem(scales::rhythmName(n), n);
        connect(rhythm_, &QComboBox::activated, this, [this](int i) {
            s_->practice.scaleNotesPerBeat = rhythm_->itemData(i).toInt();
            changed();
        });
        rhythmAction_ = tb->addWidget(rhythm_);
        apply_ = new QComboBox;
        apply_->setObjectName("scaleApply");
        apply_->setFocusPolicy(Qt::NoFocus);
        apply_->setToolTip("After each pass of the pattern, bars of free improvising with the same scale");
        apply_->addItem("pattern only", 0);
        for (int n : {2, 4, 8})
            apply_->addItem(QString("then improvise %1 bars").arg(n), n);
        connect(apply_, &QComboBox::activated, this, [this](int i) {
            s_->practice.scaleApplyBars = apply_->itemData(i).toInt();
            changed();
        });
        applyAction_ = tb->addWidget(apply_);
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

        // Pushes the theme switch to the right edge.
        auto* push = new QWidget;
        push->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        tb->addWidget(push);

        // Quick light / dark switch; Settings → Display also has "Match system".
        themeButton_ = new QPushButton;
        themeButton_->setObjectName("themeButton");
        themeButton_->setFocusPolicy(Qt::NoFocus);
        themeButton_->setCursor(Qt::PointingHandCursor);
        themeButton_->setFixedSize(34, 30);
        styleWidget(themeButton_, "QPushButton { background: transparent; color: #1d1a16; border: 1px solid transparent; border-radius: 4px;"
                                  "  font-size: 18px; padding: 0; }"
                                  "QPushButton:hover { background: #f6f0e1; border-color: #cfc4a8; color: #b83228; }");
        connect(themeButton_, &QPushButton::clicked, this, [this] {
            setThemeMode(gDark ? LightTheme : DarkTheme);
            changed();
        });
        tb->addWidget(themeButton_);
        refreshThemeButton();

        addToolBarBreak();
        tb = new QToolBar;
        tb->setMovable(false);
        styleWidget(tb, css);
        addToolBar(Qt::TopToolBarArea, tb);

        auto* routine = new QPushButton("☰  Today's routine");
        routine->setObjectName("routineButton");
        routine->setFocusPolicy(Qt::NoFocus);
        routine->setToolTip("A practice plan from 5 minutes to 2 hours, built from your practice log");
        styleWidget(routine, "background: #b83228;");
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

        melody_ = new QCheckBox("melody");
        melody_->setObjectName("melody");
        melody_->setFocusPolicy(Qt::NoFocus);
        melody_->setToolTip("Write the song's melody on a staff under the chords and play it (songs marked ♪ in the tune\n"
                            "picker). The Melody volume in Settings → Band sets how loud it is.");
        connect(melody_, &QCheckBox::toggled, this, [this](bool on) {
            showMelody_ = on;
            changed();
        });
        melodyAction_ = tb->addWidget(melody_);

        numerals_ = new QCheckBox("numerals");
        numerals_->setObjectName("numerals");
        numerals_->setFocusPolicy(Qt::NoFocus);
        numerals_->setToolTip("Pencil the Roman numerals (ii, V7, I …) above the chords. Off: work them out yourself");
        connect(numerals_, &QCheckBox::toggled, this, [this](bool on) {
            showNumerals_ = on;
            changed();
        });
        tb->addWidget(numerals_);

        call_ = new QCheckBox("trade 2s");
        call_->setFocusPolicy(Qt::NoFocus);
        call_->setToolTip("Call and response: the band plays a phrase, you answer it");
        connect(call_, &QCheckBox::toggled, this, [this](bool on) {
            s_->trainer.callResponse = on;
            changed();
        });
        tb->addWidget(call_);

        ramp_ = new QCheckBox("tempo ramp");
        ramp_->setObjectName("tempoRamp");
        ramp_->setFocusPolicy(Qt::NoFocus);
        connect(ramp_, &QCheckBox::toggled, this, [this](bool on) {
            s_->trainer.enabled = on;
            changed();
        });
        tb->addWidget(ramp_);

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
        refreshThemeButton();
        s_->apply();
        sheet_->showGuides = showGuides_;
        sheet_->showNumerals = showNumerals_;
        sheet_->showMelody = showMelody_;
        s_->mix.playMelody = showMelody_;
        {
            const QSignalBlocker b(key_);
            key_->clear();
            for (int k = 0; k < 12; ++k)
                key_->addItem(s_->note(k), k);
            key_->setCurrentIndex(s_->practice.key);
        }
        const Mode m = s_->practice.mode;
        const bool prog = m == Mode::FixedProgression || m == Mode::CycledProgression;
        const bool scale = scales::active(s_->practice);
        qualityAction_->setVisible((m == Mode::FixedChord || m == Mode::CycledChord) && !scale);
        patternAction_->setVisible(scale);
        rhythmAction_->setVisible(scale);
        applyAction_->setVisible(scale);
        keyLabel_->setVisible(m != Mode::RandomChord && m != Mode::DealersChoice);
        keyAction_->setVisible(m != Mode::RandomChord && m != Mode::DealersChoice);
        cycleAction_->setVisible(prog || scale);
        {
            const Song* song = prog && s_->practice.progression == kSongProgression ? findSong(s_->practice.song) : nullptr;
            melodyAction_->setVisible(song && !song->melody.isEmpty());
        }
        {
            const QSignalBlocker b1(quality_), b2(cycle_), b3(tempo_), b4(feel_), b6(guides_), b7(call_),
                b8(instrument_), b9(numerals_), b10(pattern_), b11(rhythm_), b12(apply_), b13(ramp_), b14(melody_);
            quality_->setCurrentIndex(s_->practice.quality);
            cycle_->setChecked(m == Mode::CycledProgression || (scale && m == Mode::CycledChord));
            pattern_->setCurrentIndex(s_->practice.scalePattern);
            rhythm_->setCurrentIndex(std::max(0, rhythm_->findData(s_->practice.scaleNotesPerBeat)));
            const int ai = apply_->findData(s_->practice.scaleApplyBars);
            if (ai < 0)
                apply_->addItem(QString("then improvise %1 bars").arg(s_->practice.scaleApplyBars), s_->practice.scaleApplyBars);
            apply_->setCurrentIndex(std::max(0, apply_->findData(s_->practice.scaleApplyBars)));
            tempo_->setValue(int(s_->isPlaying() ? s_->bpm() : s_->timing.bpm));
            const int f = feelIndex(*s_);
            feel_->setCurrentIndex(f >= 0 ? f : feel_->count() - 1);
            QPoint want(Progression, s_->practice.progression);
            if (s_->practice.progression == kSongProgression)
                want = QPoint(SongTune, songIndex(s_->practice.song));
            if (m == Mode::FixedChord)
                want = QPoint(OneChord, 0);
            else if (m == Mode::CycledChord)
                want = QPoint(MovingChord, 0);
            else if (m == Mode::RandomChord)
                want = QPoint(RandomChanges, 0);
            else if (m == Mode::DealersChoice)
                want = QPoint(Dealer, 0);
            if (scale)
                want = QPoint(ScaleTune, s_->practice.scale);
            currentTune_ = want;
            QString name = s_->materialName();
            for (const auto& e : tuneEntries())
                if (e.data == want)
                    name = e.title;
            tune_->setText(name);
            guides_->setChecked(showGuides_);
            numerals_->setChecked(showNumerals_);
            melody_->setChecked(showMelody_);
            call_->setChecked(s_->trainer.callResponse);
            ramp_->setChecked(s_->trainer.enabled);
            ramp_->setToolTip(QString("Speeds up by %1 BPM every %2 bars, up to %3 BPM (Settings → Trainers to change)")
                                  .arg(s_->trainer.step)
                                  .arg(s_->trainer.everyBars)
                                  .arg(s_->trainer.maxBpm));
            instrument_->setCurrentIndex(std::max(0, instrument_->findData(s_->transpose)));
        }
        if (settings_ && settings_->isVisible())
            settings_->sync();
        refreshTitle();
    }

    // Everything the Tune picker offers.
    static QVector<TuneEntry> tuneEntries()
    {
        QVector<TuneEntry> out;
        const auto& songs = songLibrary();
        for (int i = 0; i < songs.size(); ++i) {
            const Song& s = songs[i];
            QStringList d;
            if (!s.composer.isEmpty())
                d << s.composer;
            d << theory::noteName(s.key) + (s.minor ? " minor" : "");
            if (s.beatsPerBar != 4 || s.beatUnit != 4)
                d << QString("%1/%2").arg(s.beatsPerBar).arg(s.beatUnit);
            if (!s.melody.isEmpty())
                d << "♪ melody";
            out.push_back({s.title, d.join(" · "), kCatSongs, QPoint(SongTune, i)});
        }
        const auto& t = progressionTemplates();
        for (int i = 0; i < t.size(); ++i)
            out.push_back({t[i].name, t[i].romans, kCatProgressions, QPoint(Progression, i)});
        out.push_back({"My Tune", "your own changes: click bars on the page to write them", kCatProgressions,
                       QPoint(Progression, kCustomProgression)});
        for (int i = 0; i < scales::all().size(); ++i) {
            const auto& sc = scales::all()[i];
            out.push_back({sc.name, sc.degrees.join(" ") + "  ·  " + theory::qualities()[std::max(0, theory::qualityIndex(sc.quality))].displayName.toLower(),
                           kCatScales, QPoint(ScaleTune, i)});
        }
        out.push_back({"Vamp on one chord", "one chord, as long as you like", kCatExercises, QPoint(OneChord, 0)});
        out.push_back({"One chord round the keys", "a chord quality moving by 4ths, 5ths…", kCatExercises, QPoint(MovingChord, 0)});
        out.push_back({"Random changes", "a new random chord every few bars", kCatExercises, QPoint(RandomChanges, 0)});
        out.push_back({"Dealer's choice", "the app picks the tune, key, meter and tempo", kCatExercises, QPoint(Dealer, 0)});
        return out;
    }

    void refreshThemeButton()
    {
        themeButton_->setText(gDark ? "☀" : "☾");
        themeButton_->setToolTip(gDark ? "Light theme" : "Dark theme: easier on the eyes in the morning");
    }

    void openTunePicker() { picker_->popup(tune_, currentTune_); }

    void chooseTune(QPoint d)
    {
        s_->practice.scale = -1;
        switch (TuneKind(d.x())) {
        case Progression:
            s_->practice.progression = d.y();
            s_->practice.mode = cycle_->isChecked() ? Mode::CycledProgression : Mode::FixedProgression;
            break;
        case OneChord: s_->practice.mode = Mode::FixedChord; break;
        case MovingChord: s_->practice.mode = Mode::CycledChord; break;
        case RandomChanges: s_->practice.mode = Mode::RandomChord; break;
        case Dealer: s_->deal(); break;
        case SongTune: loadSong(songLibrary().value(d.y()).id); break;
        case ScaleTune:
            s_->practice.scale = d.y();
            s_->practice.mode = cycle_->isChecked() ? Mode::CycledChord : Mode::FixedChord;
            break;
        }
        changed();
    }

    // Sets the session up to play a song in its own key, tempo, meter and feel.
    void loadSong(const QString& id)
    {
        const Song* song = findSong(id);
        if (!song)
            return;
        PracticeSettings& p = s_->practice;
        p.progression = kSongProgression;
        p.song = song->id;
        p.key = song->key;
        p.mode = cycle_->isChecked() ? Mode::CycledProgression : Mode::FixedProgression;
        if (song->bpm > 0)
            s_->timing.bpm = song->bpm;
        s_->timing.beatsPerBar = song->beatsPerBar;
        s_->timing.beatUnit = song->beatUnit;
        s_->timing.grouping = song->grouping;
        int feel = feelIndexByName(song->feel);
        if (feel < 0 && song->beatsPerBar == 3)
            feel = feelIndexByName("Waltz");
        if (feel >= 0)
            applyFeel(*s_, feel);
    }

    static int feelIndexByName(const QString& name)
    {
        for (int i = 0; i < feels().size(); ++i)
            if (QString::fromUtf8(feels()[i].name).compare(name, Qt::CaseInsensitive) == 0)
                return i;
        return -1;
    }

    void openSongsFolder()
    {
        const QString dir = userSongsDir();
        QDir().mkpath(dir);
        // A starting point: copy the format guide in the first time.
        const QString guide = dir + "/README.md";
        if (!QFile::exists(guide))
            QFile::copy(":/songs/README.md", guide);
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
        statusLabel_->setText("Add .txt files there, then choose Reload songs.");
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
        const bool scale = scales::active(s_->practice);
        if (scale) {
            const auto& sc = scales::all()[s_->practice.scale];
            const int root = s_->isPlaying() && s_->hasChord() ? s_->current().chord.root : s_->practice.key;
            title = scales::rootName(sc, root, s_->transpose, s_->sharps) + " " + sc.name;
        }
        sheet_->title = title;
        const int f = feelIndex(*s_);
        QString sub = QString("%1  (♩ = %2)").arg(f >= 0 ? feels()[f].name : "Medium").arg(int(s_->isPlaying() ? s_->bpm() : s_->timing.bpm));
        if (m != Mode::DealersChoice && s_->practice.progression == kSongProgression)
            if (const Song* song = findSong(s_->practice.song); song && !song->composer.isEmpty())
                sub = song->composer + "  ·  " + sub;
        if (m == Mode::DealersChoice)
            sub = s_->dealDescription().section('\n', 0, 0);
        else if (s_->timing.beatsPerBar != 4 || s_->timing.beatUnit != 4)
            sub += QString("  in %1/%2").arg(s_->timing.beatsPerBar).arg(s_->timing.beatUnit);
        if (scale)
            sub += QString("  ·  %1, %2").arg(scales::patterns()[s_->practice.scalePattern].name,
                                              scales::rhythmName(s_->practice.scaleNotesPerBeat));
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
        styleWidget(banner_, "#banner { background: #fffdf4; border-bottom: 2px solid #b83228; }"
                               "QLabel { color: #1d1a16; }"
                               "QPushButton { background: transparent; color: #b83228; border: 1px solid #d8ceb4;"
                               "  border-radius: 4px; padding: 5px 14px; font-weight: bold; }"
                               "QPushButton:hover { background: #f3e6d0; }");
        auto* h = new QHBoxLayout(banner_);
        h->setContentsMargins(70, 12, 70, 12);
        auto* text = new QVBoxLayout;
        bannerTitle_ = new QLabel;
        bannerTitle_->setObjectName("bannerTitle");
        bannerTitle_->setFont(serif(18, true));
        text->addWidget(bannerTitle_);
        bannerGoal_ = new QLabel;
        bannerGoal_->setFont(serif(15, false, true));
        bannerGoal_->setWordWrap(true);
        text->addWidget(bannerGoal_);
        h->addLayout(text, 1);
        bannerClock_ = new QLabel;
        bannerClock_->setFont(serif(30, true));
        styleWidget(bannerClock_, "color: #b83228;");
        h->addWidget(bannerClock_);
        h->addSpacing(16);
        bannerPause_ = new QPushButton("Pause");
        bannerPause_->setFocusPolicy(Qt::NoFocus);
        connect(bannerPause_, &QPushButton::clicked, s_, &Session::toggle);
        h->addWidget(bannerPause_);
        bannerSkip_ = new QPushButton("Skip →");
        bannerSkip_->setObjectName("bannerSkip");
        bannerSkip_->setFocusPolicy(Qt::NoFocus);
        connect(bannerSkip_, &QPushButton::clicked, this, [this] {
            if (inSetlist())
                nextSetlistSong();
            else
                nextExercise();
        });
        h->addWidget(bannerSkip_);
        bannerEnd_ = new QPushButton("End");
        bannerEnd_->setObjectName("bannerEnd");
        bannerEnd_->setFocusPolicy(Qt::NoFocus);
        connect(bannerEnd_, &QPushButton::clicked, this, [this] {
            if (inRoutine())
                finishRoutine();
            else if (inSetlist())
                finishSetlist();
            else
                banner_->hide();
        });
        h->addWidget(bannerEnd_);
        banner_->hide();
        return banner_;
    }

    bool inRoutine() const { return index_ >= 0 && index_ < plan_.size(); }

    // ---- setlist: each song in turn, for N choruses, on the same page with the banner on top.

    bool inSetlist() const { return setlistIndex_ >= 0 && setlistIndex_ < setlistRun_.size(); }

    void startSetlist()
    {
        if (inRoutine()) {
            statusLabel_->setText("End the routine first.");
            return;
        }
        setlistRun_.clear();
        for (const QString& id : setlist_.songs)
            if (findSong(id))
                setlistRun_ << id;
        if (setlistRun_.isEmpty()) {
            statusLabel_->setText("The setlist is empty. Add songs with ＋ in the tune picker.");
            return;
        }
        if (!inSetlist())
            saved_ = {s_->practice, s_->timing, s_->mix, s_->trainer};
        s_->stop();
        setlistIndex_ = -1;
        done_.clear();
        routineClock_.start();
        nextSetlistSong();
    }

    void nextSetlistSong()
    {
        if (setlistIndex_ >= 0 && chorus_ > 0)
            done_ << findSong(setlistRun_[setlistIndex_])->title;
        s_->stop();
        if (++setlistIndex_ >= setlistRun_.size()) {
            finishSetlist();
            return;
        }
        const Song* song = findSong(setlistRun_[setlistIndex_]);
        loadSong(song->id);
        s_->practice.mode = Mode::FixedProgression; // songs as written: no moving key
        chorus_ = 0;
        lastSerial_ = -1;
        bannerPause_->show();
        bannerSkip_->show();
        bannerEnd_->setText("End");
        banner_->show();
        refreshSetlistBanner();
        changed();
        s_->start();
    }

    void refreshSetlistBanner()
    {
        if (!inSetlist())
            return;
        const Song* song = findSong(setlistRun_[setlistIndex_]);
        bannerTitle_->setText(QString("Setlist %1 of %2:  %3").arg(setlistIndex_ + 1).arg(setlistRun_.size()).arg(song->title));
        const QString next = setlistIndex_ + 1 < setlistRun_.size()
                                 ? QString("Next: %1.").arg(findSong(setlistRun_[setlistIndex_ + 1])->title)
                                 : QString("Last song.");
        bannerGoal_->setText(QString("%1 · %2").arg(song->composer.isEmpty() ? QString("Play it through") : song->composer, next));
        bannerClock_->setText(QString("%1/%2").arg(std::max(1, chorus_)).arg(setlist_.choruses));
    }

    // A chorus starts each time the song comes back round to its first chord. After the last chorus
    // the next song starts.
    void countChorus()
    {
        if (!inSetlist() || !s_->hasChord() || s_->chordSerial() == lastSerial_)
            return;
        lastSerial_ = s_->chordSerial();
        if (s_->current().step != 0)
            return;
        if (++chorus_ > setlist_.choruses) {
            // Defer: we're inside the session's signal.
            QTimer::singleShot(0, this, [this] {
                if (inSetlist())
                    nextSetlistSong();
            });
            return;
        }
        refreshSetlistBanner();
    }

    void finishSetlist()
    {
        if (inSetlist() && chorus_ > 0 && s_->isPlaying())
            done_ << findSong(setlistRun_[setlistIndex_])->title;
        s_->stop();
        setlistIndex_ = -1;
        restoreAfterRoutine();
        const int secs = int(routineClock_.elapsed() / 1000);
        bannerTitle_->setText(done_.isEmpty() ? "Setlist ended." : "Setlist done. Nice gig.");
        bannerGoal_->setText(done_.isEmpty() ? QString("Nothing played this time.")
                                             : QString("%1 · %2").arg(formatDuration(secs), done_.join(" · ")));
        bannerClock_->setText("✓");
        bannerPause_->hide();
        bannerSkip_->hide();
        bannerEnd_->setText("Close");
        changed();
    }

    void openRoutine()
    {
        if (inRoutine() || inSetlist()) {
            statusLabel_->setText(inRoutine() ? "A routine is already running." : "End the setlist first.");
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
        // Time's up: play on to the end of the form rather than cutting off mid-phrase.
        if (remainingMs_ <= 0 && s_->isPlaying()) {
            s_->finishAtEnd();
            bannerGoal_->setText("Time's up. Play it out to the end of the form…");
        }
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
    bool showNumerals_ = false;
    bool showMelody_ = true; // songs' melodies: shown on a staff and played (where a song has one)
    QPushButton* play_;
    QPushButton* tune_;
    QPushButton* themeButton_;
    TunePicker* picker_;
    QPoint currentTune_;
    QComboBox *quality_, *key_, *feel_, *instrument_;
    QAction *qualityAction_, *keyLabel_, *keyAction_, *cycleAction_, *patternAction_, *rhythmAction_, *applyAction_;
    QAction* melodyAction_ = nullptr;
    QComboBox *pattern_, *rhythm_, *apply_;
    QCheckBox *cycle_, *guides_, *numerals_, *call_, *ramp_, *melody_;
    QSpinBox* tempo_;
    QLabel* statusLabel_;
    SettingsDialog* settings_ = nullptr;
    HistoryDialog* history_ = nullptr;

    QFrame* banner_;
    QLabel *bannerTitle_, *bannerGoal_, *bannerClock_;
    QPushButton *bannerPause_, *bannerSkip_, *bannerEnd_;
    QVector<Exercise> plan_;
    Setlist setlist_;
    QStringList setlistRun_;
    int setlistIndex_ = -1, chorus_ = 0, lastSerial_ = -1;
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
