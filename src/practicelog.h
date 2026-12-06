#pragma once

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QString>
#include <QVector>

struct PracticeSession {
    QDateTime start;
    int seconds = 0;
    QString mode;      // e.g. "Cycled progression"
    QString material;  // e.g. "Major ii–V–I" or "Dm7"
    QString meter;     // e.g. "7/8"
    int bpmStart = 0;
    int bpmEnd = 0;
    QVector<int> keys; // concert pitch classes played through
};

// Practice history, stored as JSON. Small enough to load and rewrite whole.
class PracticeLog {
public:
    explicit PracticeLog(QString path = defaultPath());

    static QString defaultPath();

    const QVector<PracticeSession>& sessions() const { return sessions_; }
    bool add(const PracticeSession& s);
    bool clear();
    QString path() const { return path_; }

private:
    bool save() const;

    QString path_;
    QVector<PracticeSession> sessions_;
};

struct PracticeSummary {
    int totalSeconds = 0;
    int weekSeconds = 0;        // last 7 days including today
    int weekSessions = 0;
    int streakDays = 0;         // consecutive days with practice, ending today (or yesterday)
    QVector<int> weekKeySeconds = QVector<int>(12, 0); // time per concert key in the last 7 days
    QHash<QString, int> weekMaterialSeconds; // time per material ("Dorian scale", "Autumn Leaves" …) in the last 7 days
};

PracticeSummary summarize(const QVector<PracticeSession>& sessions, const QDate& today);

QString formatDuration(int seconds); // "1h 05m", "12m", "45s"
