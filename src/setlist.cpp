#include "setlist.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

bool Setlist::toggle(const QString& id)
{
    if (songs.removeAll(id) > 0)
        return false;
    songs << id;
    return true;
}

void Setlist::move(int from, int to)
{
    if (from < 0 || from >= songs.size())
        return;
    to = std::clamp(to, 0, int(songs.size()) - 1);
    songs.move(from, to);
}

QString setlistPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/setlist.json";
}

Setlist loadSetlist(const QString& path)
{
    Setlist s;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return s;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    for (const auto& v : o.value("songs").toArray())
        if (const QString id = v.toString(); !id.isEmpty() && !s.songs.contains(id))
            s.songs << id;
    s.choruses = std::clamp(o.value("choruses").toInt(2), 1, 16);
    return s;
}

bool saveSetlist(const Setlist& s, const QString& path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    QJsonObject o;
    o["songs"] = QJsonArray::fromStringList(s.songs);
    o["choruses"] = s.choruses;
    f.write(QJsonDocument(o).toJson());
    return f.commit();
}
