#pragma once

// The setlist: songs you're working on, in order, kept in the app data folder (setlist.json).

#include <QString>
#include <QStringList>

struct Setlist {
    QStringList songs;  // song ids, in playing order
    int choruses = 2;   // how many times through each song when practising the setlist

    bool contains(const QString& id) const { return songs.contains(id); }
    // Adds the song at the end, or removes it if it's already there. Returns true if it's now in.
    bool toggle(const QString& id);
    void move(int from, int to);
};

QString setlistPath();
Setlist loadSetlist(const QString& path = setlistPath());
bool saveSetlist(const Setlist& s, const QString& path = setlistPath());
