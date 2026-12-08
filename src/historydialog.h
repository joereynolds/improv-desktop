#pragma once

#include <QDialog>

#include "practicelog.h"

class KeyCoverageWidget;
class QLabel;
class QTreeWidget;

// Practice history: weekly summary, streak, which keys you've covered (and avoided), and sessions grouped by day
// (expand a day to see its sessions).
class HistoryDialog : public QDialog {
    Q_OBJECT
public:
    HistoryDialog(PracticeLog* log, QWidget* parent = nullptr);

    // Spelling for key names (written pitch for transposing instruments).
    void refresh(int transpose, bool sharps);

private:
    PracticeLog* log_;
    QLabel* summary_;
    QLabel* keysNote_;
    KeyCoverageWidget* keys_;
    QTreeWidget* tree_;
    int transpose_ = 0;
    bool sharps_ = false;
};
