#include "practicelog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

namespace {

QJsonObject toJson(const PracticeSession& s)
{
    QJsonArray keys;
    for (int k : s.keys)
        keys.append(k);
    return QJsonObject{
        {"start", s.start.toString(Qt::ISODate)},
        {"seconds", s.seconds},
        {"mode", s.mode},
        {"material", s.material},
        {"meter", s.meter},
        {"bpmStart", s.bpmStart},
        {"bpmEnd", s.bpmEnd},
        {"keys", keys},
    };
}

PracticeSession fromJson(const QJsonObject& o)
{
    PracticeSession s;
    s.start = QDateTime::fromString(o.value("start").toString(), Qt::ISODate);
    s.seconds = o.value("seconds").toInt();
    s.mode = o.value("mode").toString();
    s.material = o.value("material").toString();
    s.meter = o.value("meter").toString();
    s.bpmStart = o.value("bpmStart").toInt();
    s.bpmEnd = o.value("bpmEnd").toInt();
    for (const auto& k : o.value("keys").toArray())
        s.keys.push_back(k.toInt());
    return s;
}

} // namespace

PracticeLog::PracticeLog(QString path) : path_(std::move(path))
{
    QFile f(path_);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    for (const auto& v : doc.object().value("sessions").toArray()) {
        PracticeSession s = fromJson(v.toObject());
        if (s.start.isValid())
            sessions_.push_back(s);
    }
}

QString PracticeLog::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/practice-log.json";
}

bool PracticeLog::add(const PracticeSession& s)
{
    sessions_.push_back(s);
    return save();
}

bool PracticeLog::clear()
{
    sessions_.clear();
    return save();
}

bool PracticeLog::save() const
{
    QDir().mkpath(QFileInfo(path_).absolutePath());
    QJsonArray arr;
    for (const auto& s : sessions_)
        arr.append(toJson(s));
    QSaveFile f(path_); // atomic: a crash mid-write can't corrupt the history
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(QJsonObject{{"version", 1}, {"sessions", arr}}).toJson());
    return f.commit();
}

PracticeSummary summarize(const QVector<PracticeSession>& sessions, const QDate& today)
{
    PracticeSummary sum;
    const QDate weekStart = today.addDays(-6);
    QSet<QDate> days;
    for (const auto& s : sessions) {
        const QDate d = s.start.toLocalTime().date();
        sum.totalSeconds += s.seconds;
        days.insert(d);
        if (d >= weekStart && d <= today) {
            sum.weekSeconds += s.seconds;
            ++sum.weekSessions;
            sum.weekMaterialSeconds[s.material] += s.seconds;
            if (!s.keys.isEmpty()) {
                const int share = s.seconds / int(s.keys.size());
                for (int k : s.keys)
                    sum.weekKeySeconds[((k % 12) + 12) % 12] += share;
            }
        }
    }
    // A streak survives until the end of today: if you haven't practised yet today, count from yesterday.
    QDate d = days.contains(today) ? today : today.addDays(-1);
    while (days.contains(d)) {
        ++sum.streakDays;
        d = d.addDays(-1);
    }
    return sum;
}

QString formatDuration(int seconds)
{
    if (seconds < 60)
        return QString("%1s").arg(seconds);
    const int minutes = seconds / 60;
    if (minutes < 60)
        return QString("%1m").arg(minutes);
    return QString("%1h %2m").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}
