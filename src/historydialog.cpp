#include "historydialog.h"

#include <algorithm>

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QMap>
#include <QSet>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "keycoveragewidget.h"
#include "theory.h"

HistoryDialog::HistoryDialog(PracticeLog* log, QWidget* parent) : QDialog(parent), log_(log)
{
    setWindowTitle("Practice log");
    auto* v = new QVBoxLayout(this);

    summary_ = new QLabel;
    summary_->setTextFormat(Qt::RichText);
    summary_->setStyleSheet("font-size: 16px;");
    v->addWidget(summary_);

    auto* keysTitle = new QLabel("<b>Keys practised in the last 7 days</b>");
    v->addWidget(keysTitle);
    keys_ = new KeyCoverageWidget;
    keys_->setToolTip("Darker green = more time. Hover over a key for details.");
    v->addWidget(keys_);
    keysNote_ = new QLabel;
    keysNote_->setWordWrap(true);
    keysNote_->setStyleSheet("color: #9aa0a8;");
    v->addWidget(keysNote_);

    tree_ = new QTreeWidget;
    tree_->setColumnCount(6);
    tree_->setHeaderLabels({"When", "Length", "Mode", "What", "Tempo", "Keys"});
    tree_->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    tree_->header()->setStretchLastSection(false);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tree_->setAlternatingRowColors(true);
    tree_->setUniformRowHeights(true);
    tree_->setExpandsOnDoubleClick(false);
    tree_->setToolTip("Click a day to see its sessions.");
    // A single click on a day opens or closes it.
    connect(tree_, &QTreeWidget::itemClicked, this, [](QTreeWidgetItem* item, int) {
        if (item->childCount() > 0)
            item->setExpanded(!item->isExpanded());
    });
    v->addWidget(tree_, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* clear = buttons->addButton("Clear history…", QDialogButtonBox::ResetRole);
    connect(clear, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, "Clear practice history",
                                  "Delete your entire practice history? This can't be undone.") == QMessageBox::Yes) {
            log_->clear();
            refresh(transpose_, sharps_);
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    v->addWidget(buttons);
    resize(820, 560);
}

void HistoryDialog::refresh(int transpose, bool sharps)
{
    transpose_ = transpose;
    sharps_ = sharps;
    const auto& sessions = log_->sessions();
    const PracticeSummary sum = summarize(sessions, QDate::currentDate());

    summary_->setText(QString("This week: <b>%1</b> over %2 session%3 &nbsp;·&nbsp; Streak: <b>%4 day%5</b>"
                              " &nbsp;·&nbsp; All time: %6")
                          .arg(formatDuration(sum.weekSeconds))
                          .arg(sum.weekSessions)
                          .arg(sum.weekSessions == 1 ? "" : "s")
                          .arg(sum.streakDays)
                          .arg(sum.streakDays == 1 ? "" : "s")
                          .arg(formatDuration(sum.totalSeconds)));

    // Chips in written order for the player's instrument; data is in concert pitch.
    const int maxSecs = *std::max_element(sum.weekKeySeconds.begin(), sum.weekKeySeconds.end());
    QVector<KeyCoverageWidget::Chip> chips;
    QStringList untouched;
    for (int written = 0; written < 12; ++written) {
        const int concert = theory::mod12(written - transpose);
        const int secs = sum.weekKeySeconds[concert];
        KeyCoverageWidget::Chip c;
        c.label = theory::noteName(written, sharps);
        c.intensity = maxSecs > 0 ? (secs > 0 ? 0.25 + 0.75 * double(secs) / maxSecs : 0.0) : 0.0;
        c.tooltip = secs > 0 ? QString("%1: about %2 this week").arg(c.label, formatDuration(secs))
                             : QString("%1: not practised this week").arg(c.label);
        if (secs == 0)
            untouched << c.label;
        chips << c;
    }
    keys_->setChips(chips);
    if (maxSecs == 0)
        keysNote_->setText("No key-specific practice logged this week yet.");
    else if (untouched.isEmpty())
        keysNote_->setText("All 12 keys this week. Great coverage!");
    else
        keysNote_->setText("Not touched this week: " + untouched.join(", ") +
                           ". Try a cycled mode to get round them.");

    tree_->clear();
    const auto keyList = [&](const QVector<int>& keys) {
        QStringList names;
        for (int k : keys)
            names << theory::noteName(k + transpose, sharps);
        return names.join(" ");
    };

    // Group by local date, newest day first; sessions within a day newest first.
    QMap<QDate, QVector<int>> byDay;
    for (int i = int(sessions.size()) - 1; i >= 0; --i)
        byDay[sessions[i].start.toLocalTime().date()].append(i);

    const QDate today = QDate::currentDate();
    QFont bold = tree_->font();
    bold.setBold(true);
    for (auto it = byDay.constEnd(); it != byDay.constBegin();) {
        --it;
        const QDate day = it.key();
        int total = 0;
        QStringList modes, materials;
        QVector<int> keys;
        for (int i : it.value()) {
            const PracticeSession& s = sessions[i];
            total += s.seconds;
            if (!s.mode.isEmpty() && !modes.contains(s.mode))
                modes << s.mode;
            if (!s.material.isEmpty() && !materials.contains(s.material))
                materials << s.material;
            for (int k : s.keys)
                if (!keys.contains(k))
                    keys << k;
        }
        std::sort(keys.begin(), keys.end());

        QString label = day == today ? "Today" : day == today.addDays(-1) ? "Yesterday" : day.toString("ddd d MMM");
        if (day.year() != today.year())
            label += day.toString(" yyyy");
        const int n = int(it.value().size());
        auto* dayItem = new QTreeWidgetItem(tree_, {label, formatDuration(total),
                                                    QString("%1 session%2").arg(n).arg(n == 1 ? "" : "s"),
                                                    materials.join(", "), QString(), keyList(keys)});
        dayItem->setFont(0, bold); // date and total stand out; the rest stays readable
        dayItem->setFont(1, bold);
        dayItem->setToolTip(2, modes.join(", "));
        dayItem->setToolTip(3, materials.join("\n"));

        for (int i : it.value()) {
            const PracticeSession& s = sessions[i];
            const QString tempo = s.bpmStart == s.bpmEnd || s.bpmEnd == 0
                                      ? QString::number(s.bpmStart)
                                      : QString("%1→%2").arg(s.bpmStart).arg(s.bpmEnd);
            const QString what = s.material + (s.meter.isEmpty() || s.meter == "4/4" ? "" : "  (" + s.meter + ")");
            auto* item = new QTreeWidgetItem(dayItem, {s.start.toLocalTime().toString("HH:mm"),
                                                       formatDuration(s.seconds), s.mode, what, tempo,
                                                       keyList(s.keys)});
            item->setToolTip(3, what);
        }
    }
}
