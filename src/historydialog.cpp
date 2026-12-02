#include "historydialog.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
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

    table_ = new QTableWidget(0, 6);
    table_->setHorizontalHeaderLabels({"When", "Length", "Mode", "What", "Tempo", "Keys"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setAlternatingRowColors(true);
    v->addWidget(table_, 1);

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

    table_->setRowCount(0);
    for (int i = int(sessions.size()) - 1; i >= 0; --i) { // newest first
        const PracticeSession& s = sessions[i];
        const int row = table_->rowCount();
        table_->insertRow(row);
        QStringList keyNames;
        for (int k : s.keys)
            keyNames << theory::noteName(k + transpose, sharps);
        const QString tempo = s.bpmStart == s.bpmEnd || s.bpmEnd == 0 ? QString::number(s.bpmStart)
                                                                      : QString("%1→%2").arg(s.bpmStart).arg(s.bpmEnd);
        const QStringList cells{s.start.toLocalTime().toString("ddd d MMM, HH:mm"), formatDuration(s.seconds), s.mode,
                                s.material + (s.meter.isEmpty() || s.meter == "4/4" ? "" : "  (" + s.meter + ")"),
                                tempo, keyNames.join(" ")};
        for (int c = 0; c < cells.size(); ++c)
            table_->setItem(row, c, new QTableWidgetItem(cells[c]));
    }
}
