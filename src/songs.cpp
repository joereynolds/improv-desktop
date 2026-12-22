#include "songs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

struct Library {
    QVector<Song> songs;
    QStringList errors;
};

Library& library()
{
    static Library lib;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        reloadSongs();
    }
    return lib;
}

void addSongsFrom(const QString& dir, QVector<Song>& out, QStringList& errors)
{
    const QFileInfoList files = QDir(dir).entryInfoList({"*.txt"}, QDir::Files, QDir::Name);
    for (const QFileInfo& fi : files) {
        QFile f(fi.filePath());
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            errors << QString("%1: can't open it").arg(fi.fileName());
            continue;
        }
        Song song = parseSong(QString::fromUtf8(f.readAll()), fi.completeBaseName());
        song.source = fi.filePath();
        if (!song.error.isEmpty()) {
            errors << QString("%1: %2").arg(fi.fileName(), song.error);
            continue;
        }
        // A user file replaces a built-in song with the same name.
        auto same = std::find_if(out.begin(), out.end(), [&](const Song& s) { return s.id == song.id; });
        if (same != out.end())
            *same = song;
        else
            out << song;
    }
}

QVector<int> parseGrouping(const QString& text)
{
    QVector<int> g;
    for (const QString& part : text.split('+', Qt::SkipEmptyParts)) {
        bool ok = false;
        const int n = part.trimmed().toInt(&ok);
        if (!ok || n <= 0)
            return {};
        g << n;
    }
    return g;
}

} // namespace

Song parseSong(const QString& text, const QString& id)
{
    Song song;
    song.id = id;
    song.title = id;
    bool haveKey = false;
    QStringList chordLines;
    QVector<QPair<int, QString>> melodyLines; // (line number, text), parsed once the key and meter are known

    // Header lines are "name: value" with a known lowercase name; everything else that isn't blank or a
    // "#" comment line is chords. Section markers like "A:" or "Bridge:" are left for the progression parser.
    static const QStringList kHeaders = {"title", "composer", "key", "tempo", "time", "grouping", "feel"};
    static const QRegularExpression header("^([a-z]+):\\s*(.*)$");
    const QStringList lines = text.split('\n');
    for (int n = 0; n < lines.size(); ++n) {
        // Only whole lines are comments: "#" also means sharp (F#m7).
        QString line = lines[n].trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const auto m = header.match(line);
        if (m.hasMatch() && m.captured(1) == "melody") {
            melodyLines.push_back({n + 1, m.captured(2)});
            continue;
        }
        if (m.hasMatch() && kHeaders.contains(m.captured(1))) {
            const QString name = m.captured(1), value = m.captured(2).trimmed();
            if (name == "title") {
                song.title = value;
            } else if (name == "composer") {
                song.composer = value;
            } else if (name == "key") {
                // "Gm", "G minor", "Bb", "B♭ major"…
                QString k = value;
                const bool minorWord = k.contains("minor", Qt::CaseInsensitive);
                k.remove(QRegularExpression("\\s*(major|minor)\\s*", QRegularExpression::CaseInsensitiveOption));
                const auto chord = theory::parseChord(k);
                if (!chord) {
                    song.error = QString("line %1: unknown key \"%2\"").arg(n + 1).arg(value);
                    return song;
                }
                song.key = chord->root;
                song.keyLetter = std::max(0, int(QString("CDEFGAB").indexOf(k.trimmed().left(1).toUpper())));
                const QString q = theory::qualities()[chord->quality].id;
                song.minor = minorWord || (q.startsWith('m') && !q.startsWith("maj"));
                haveKey = true;
            } else if (name == "tempo") {
                song.bpm = value.toInt();
                if (song.bpm < 20 || song.bpm > 400) {
                    song.error = QString("line %1: tempo should be a number from 20 to 400").arg(n + 1);
                    return song;
                }
            } else if (name == "time") {
                const QStringList parts = value.split('/');
                const int beats = parts.value(0).trimmed().toInt(), unit = parts.value(1).trimmed().toInt();
                if (parts.size() != 2 || beats < 1 || beats > 16 || (unit != 2 && unit != 4 && unit != 8 && unit != 16)) {
                    song.error = QString("line %1: time should look like 4/4, 3/4 or 7/8").arg(n + 1);
                    return song;
                }
                song.beatsPerBar = beats;
                song.beatUnit = unit;
            } else if (name == "grouping") {
                song.grouping = parseGrouping(value);
                if (song.grouping.isEmpty()) {
                    song.error = QString("line %1: grouping should look like 3+2").arg(n + 1);
                    return song;
                }
            } else if (name == "feel") {
                song.feel = value;
            }
            continue;
        }
        // Each line is whole bars, so make sure it ends with a bar line before joining.
        if (!line.endsWith('|'))
            line += " |";
        chordLines << line;
    }

    if (chordLines.isEmpty()) {
        song.error = "no chords";
        return song;
    }
    const ParseResult parsed = parseProgression(chordLines.join(' '));
    if (!parsed.error.isEmpty()) {
        song.error = parsed.error;
        return song;
    }
    if (!haveKey) {
        song.key = parsed.steps.first().offset;
        song.keyLetter = std::max(0, int(QString("CDEFGAB").indexOf(chordLines.first().trimmed().left(1))));
    }
    if (!song.grouping.isEmpty()) {
        int sum = 0;
        for (int g : song.grouping)
            sum += g;
        if (sum != song.beatsPerBar) {
            song.error = QString("grouping adds up to %1, but there are %2 beats in a bar").arg(sum).arg(song.beatsPerBar);
            return song;
        }
    }
    song.steps = parsed.steps;
    for (auto& s : song.steps)
        s.offset = theory::mod12(s.offset - song.key);

    // The melody: every bar of the tune, in order.
    for (const auto& [line, text] : melodyLines) {
        const QString err = melody::parse(text, song.key, song.keyLetter, song.barQuarters(), song.melody);
        if (!err.isEmpty()) {
            song.error = QString("line %1: %2").arg(line).arg(err);
            return song;
        }
    }
    const int bars = int(std::lround(songBars(song)));
    if (!song.melody.isEmpty() && song.melody.size() != bars) {
        song.error = QString("the melody has %1 bars but the chords have %2").arg(song.melody.size()).arg(bars);
        return song;
    }
    return song;
}

void reloadSongs()
{
    Library& lib = library();
    lib.songs.clear();
    lib.errors.clear();
    addSongsFrom(":/songs", lib.songs, lib.errors);
    addSongsFrom(userSongsDir(), lib.songs, lib.errors);
    std::sort(lib.songs.begin(), lib.songs.end(), [](const Song& a, const Song& b) {
        // Ignore a leading article, as song lists do: "A Night in Tunisia" files under N.
        // Leading punctuation is ignored too: 'Round Midnight files under R.
        auto key = [](QString t) {
            while (!t.isEmpty() && !t.at(0).isLetterOrNumber())
                t.remove(0, 1);
            for (const char* article : {"The ", "An ", "A "})
                if (t.startsWith(QLatin1String(article)))
                    return t.mid(int(strlen(article)));
            return t;
        };
        return QString::localeAwareCompare(key(a.title), key(b.title)) < 0;
    });
}

const QVector<Song>& songLibrary() { return library().songs; }
QStringList songErrors() { return library().errors; }

int songIndex(const QString& id)
{
    const auto& songs = songLibrary();
    for (int i = 0; i < songs.size(); ++i)
        if (songs[i].id == id)
            return i;
    return -1;
}

const Song* findSong(const QString& id)
{
    const int i = songIndex(id);
    return i < 0 ? nullptr : &songLibrary()[i];
}

QString userSongsDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/songs";
}

double songBars(const Song& song)
{
    double bars = 0;
    for (const auto& s : song.steps)
        bars += s.bars;
    return bars;
}
