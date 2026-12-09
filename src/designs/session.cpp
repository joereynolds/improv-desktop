#include "session.h"

#include "audioengine.h"
#include "scales.h"
#include "songs.h"

#include <QSettings>

Session::Session(QObject* parent)
    : QObject(parent), engine_(new AudioEngine(this)), rng_(QRandomGenerator::securelySeeded())
{
    connect(engine_, &AudioEngine::beat, this, &Session::onBeat);
    connect(engine_, &AudioEngine::chordChanged, this, &Session::onChord);
    connect(engine_, &AudioEngine::finished, this, [this] {
        if (!playing_)
            return;
        stop();
        emit finished();
    });
    connect(engine_, &AudioEngine::tempoChanged, this, [this](double bpm) {
        liveBpm_ = bpm;
        emit tempoChanged(bpm);
    });
    if (!engine_->statusText().isEmpty() && !engine_->statusText().startsWith("Audio:"))
        QMetaObject::invokeMethod(this, [this] { emit error(engine_->statusText()); }, Qt::QueuedConnection);
}

Session::~Session()
{
    if (playing_)
        logSession();
    engine_->synth()->stopPlayback();
}

QStringList Session::modeNames()
{
    QStringList out;
    for (int m = 0; m <= int(Mode::DealersChoice); ++m)
        out << modeName(Mode(m));
    return out;
}

namespace {
struct Effective {
    PracticeSettings p;
    TimingSettings t;
};
} // namespace

static Effective effective(const Session& s, const DealtSession& d, bool hasDeal)
{
    Effective e{s.practice, s.timing};
    if (s.practice.mode == Mode::DealersChoice && hasDeal) {
        e.p = d.practice;
        e.t.bpm = s.bpm() > 0 && s.isPlaying() ? s.bpm() : d.bpm;
        e.t.beatsPerBar = d.beatsPerBar;
        e.t.beatUnit = d.beatUnit;
        e.t.grouping = d.grouping;
    }
    scales::sync(e.p, e.t.beatsPerBar); // a scale picks the vamp's chord and length, without touching your settings
    return e;
}

void Session::apply()
{
    if (practice.mode == Mode::DealersChoice && !hasDeal_) {
        dealt_ = dealSession(rng_, 80, 220);
        hasDeal_ = true;
    }
    if (!playing_)
        return;
    const Effective e = effective(*this, dealt_, hasDeal_);
    engine_->synth()->setPractice(e.p);
    TimingSettings t = e.t;
    if (practice.mode != Mode::DealersChoice)
        liveBpm_ = t.bpm;
    else
        t.bpm = liveBpm_;
    engine_->synth()->setTiming(t);
    engine_->synth()->setMix(mix);
    engine_->synth()->setTrainer(trainer);
}

void Session::start()
{
    if (playing_)
        return;
    if (practice.mode == Mode::DealersChoice && !hasDeal_) {
        dealt_ = dealSession(rng_, 80, 220);
        hasDeal_ = true;
    }
    const Effective e = effective(*this, dealt_, hasDeal_);
    playing_ = true;
    hasChord_ = false;
    countIn_ = true;
    upcoming_.clear();
    beat_ = -1;
    bar_ = 0;
    callPhase_ = 0;
    liveBpm_ = e.t.bpm;
    startBpm_ = int(liveBpm_);
    keysDone_.fill(false);
    keysTouched_.fill(false);
    currentKey_ = -1;
    beatsPerBar_ = e.t.beatsPerBar;
    grouping_ = e.t.grouping.isEmpty() ? defaultGrouping(e.t.beatsPerBar, e.t.beatUnit) : e.t.grouping;
    engine_->synth()->startPlayback(e.p, e.t, mix, trainer);
    clock_.start();
    emit started();
    emit chordChanged();
}

void Session::stop()
{
    if (!playing_)
        return;
    const int secs = elapsedSeconds();
    logSession();
    engine_->synth()->stopPlayback();
    playing_ = false;
    hasChord_ = false;
    beat_ = -1;
    callPhase_ = 0;
    // Keep any tempo the trainer reached so the next run continues from there.
    if (practice.mode != Mode::DealersChoice)
        timing.bpm = liveBpm_;
    emit stopped(secs >= 30 ? QString("Logged %1 of practice").arg(formatDuration(secs)) : QString());
    emit chordChanged();
}

void Session::finishAtEnd()
{
    if (playing_)
        engine_->synth()->finishAtEnd();
}

void Session::deal(int minBpm, int maxBpm)
{
    practice.mode = Mode::DealersChoice;
    dealt_ = dealSession(rng_, minBpm, maxBpm);
    hasDeal_ = true;
    liveBpm_ = dealt_.bpm;
    if (playing_) {
        stop();
        start();
    }
}

QString Session::dealDescription() const
{
    return hasDeal_ ? describeDeal(dealt_, transpose, sharps) : QString();
}

int Session::visibleUpcoming() const
{
    if (lookAhead > 0)
        return std::min<int>(lookAhead, upcoming_.size());
    return nextRevealed() ? 1 : 0; // surprise: just the next chord, during the last bar
}

bool Session::nextRevealed() const
{
    if (upcoming_.isEmpty())
        return false;
    if (!upcoming_.first().progression.isEmpty())
        return true;
    if (!hasChord_)
        return true; // count-in preview
    return beatsIntoChord_ > current_.beats - beatsPerBar_;
}

QVector<Session::Tone> Session::tones(const theory::Chord& c) const
{
    QVector<Tone> out;
    const auto& q = theory::qualities()[c.quality];
    for (int i = 0; i < q.intervals.size(); ++i)
        out.push_back({theory::spellChordTone(c.root + transpose, q.intervals[i], q.degreeLabels[i], sharps),
                       q.degreeLabels[i], theory::isGuideToneLabel(q.degreeLabels[i])});
    return out;
}

QStringList Session::scales(const theory::Chord& c) const
{
    QStringList out;
    for (const auto& s : theory::qualities()[c.quality].scales)
        out << note(c.root) + " " + s.name;
    return out;
}

QString Session::guideToneText() const
{
    if (!hasChord_ || guide_.midi < 0)
        return {};
    const auto& q = theory::qualities()[current_.chord.quality];
    if (guide_.intervalIndex < 0 || guide_.intervalIndex >= q.intervals.size())
        return {};
    const QString label = q.degreeLabels[guide_.intervalIndex];
    return theory::spellChordTone(current_.chord.root + transpose, q.intervals[guide_.intervalIndex], label, sharps) +
           " (" + label + ")";
}

QString Session::roman(const ChordEvent& e) const
{
    if (e.progression.isEmpty() || e.step < 0 || e.step >= e.progression.size() || !e.hasKey)
        return {};
    const ProgressionStep& s = e.progression[e.step];
    return romanNumeral(s.offset, s.quality);
}

QString Session::materialName() const
{
    const PracticeSettings p = effective(*this, dealt_, hasDeal_).p;
    if (scales::active(p)) {
        const QString name = scales::all()[p.scale].name;
        return p.mode == Mode::CycledChord ? name + " scale, " + intervalName(p.cycleInterval) : name + " scale";
    }
    switch (p.mode) {
    case Mode::FixedProgression:
    case Mode::CycledProgression:
        if (isPlaying() && !current_.progressionName.isEmpty())
            return current_.progressionName;
        if (p.progression >= 0)
            return progressionTemplates().value(p.progression).name;
        if (p.progression == kSongProgression)
            if (const Song* song = findSong(p.song))
                return song->title;
        return p.customName.isEmpty() ? QString("Custom progression") : p.customName;
    case Mode::FixedChord: return name({p.key, p.quality});
    case Mode::CycledChord:
        return theory::qualities()[p.quality].displayName + ", " + intervalName(p.cycleInterval);
    default: return "Random chords";
    }
}

void Session::onBeat(const EngineEvent& ev)
{
    if (!playing_)
        return;
    beatClock_.start();
    beat_ = ev.beat;
    bar_ = ev.bar;
    countIn_ = ev.countIn;
    beatsPerBar_ = ev.beatsPerBar;
    grouping_ = ev.grouping;
    muted_ = ev.muted;
    callPhase_ = ev.countIn ? 0 : ev.callPhase;
    if (!ev.countIn)
        ++beatsIntoChord_;
    emit beat();
}

void Session::onChord(const EngineEvent& ev)
{
    if (!playing_)
        return;
    if (!ev.generatorError.isEmpty())
        emit error("Custom progression: " + ev.generatorError);
    upcoming_ = ev.upcoming;
    beatsIntoChord_ = 0;
    if (!ev.preview) {
        hasChord_ = true;
        ++chordSerial_;
        current_ = ev.current;
        guide_ = ev.guideTone;
        int key = -1;
        if (current_.hasKey)
            key = current_.keyRoot;
        else if (practice.mode == Mode::FixedChord || practice.mode == Mode::CycledChord)
            key = current_.chord.root;
        if (key != currentKey_) {
            if (currentKey_ >= 0)
                keysDone_[currentKey_] = true;
            currentKey_ = key;
            if (key >= 0)
                keysTouched_[key] = true;
        }
    }
    emit chordChanged();
}

void Session::logSession()
{
    const int secs = elapsedSeconds();
    if (secs < 30)
        return;
    const Effective e = effective(*this, dealt_, hasDeal_);
    PracticeSession s;
    s.start = QDateTime::currentDateTime().addSecs(-secs);
    s.seconds = secs;
    s.mode = scales::active(e.p) ? QString("Scales")
                                 : modeName(e.p.mode) + (practice.mode == Mode::DealersChoice ? " (dealt)" : "");
    s.material = materialName();
    s.meter = QString("%1/%2").arg(e.t.beatsPerBar).arg(e.t.beatUnit);
    s.bpmStart = startBpm_;
    s.bpmEnd = int(liveBpm_);
    for (int k = 0; k < 12; ++k)
        if (keysTouched_[k])
            s.keys.push_back(k);
    log_.add(s);
}

void Session::save(QSettings& st) const
{
    const PracticeSettings& p = practice;
    st.setValue("mode", int(p.mode == Mode::DealersChoice ? Mode::FixedProgression : p.mode));
    st.setValue("key", p.key);
    st.setValue("quality", theory::qualities()[p.quality].id);
    st.setValue("progression", p.progression);
    st.setValue("song", p.song);
    st.setValue("customProgression", p.customProgression);
    st.setValue("customName", p.customName);
    st.setValue("cycleInterval", p.cycleInterval);
    st.setValue("barsPerChord", p.barsPerChord);
    st.setValue("scale", p.scale >= 0 ? scales::all().value(p.scale).id : QString());
    st.setValue("scalePattern", scales::patterns().value(p.scalePattern).id);
    st.setValue("scaleNotesPerBeat", p.scaleNotesPerBeat);
    st.setValue("scaleApplyBars", p.scaleApplyBars);
    QStringList rq;
    for (int q : p.randomQualities)
        rq << theory::qualities()[q].id;
    st.setValue("randomQualities", rq);
    st.setValue("bpm", timing.bpm);
    st.setValue("beatsPerBar", timing.beatsPerBar);
    st.setValue("beatUnit", timing.beatUnit);
    QStringList g;
    for (int x : timing.grouping)
        g << QString::number(x);
    st.setValue("grouping", g.join('+'));
    st.setValue("swing", timing.swing);
    st.setValue("countInBars", timing.countInBars);
    st.setValue("master", mix.master);
    st.setValue("chords", mix.chords);
    st.setValue("bass", mix.bass);
    st.setValue("click", mix.click);
    st.setValue("drums", mix.drums);
    st.setValue("melody", mix.melody);
    st.setValue("drumStyle", int(mix.drumStyle));
    st.setValue("comp", int(mix.comp));
    st.setValue("bassStyle", int(mix.bassStyle));
    st.setValue("gapEnabled", mix.gapEnabled);
    st.setValue("gapPlayBars", mix.gapPlayBars);
    st.setValue("gapMuteBars", mix.gapMuteBars);
    st.setValue("rampEnabled", trainer.enabled);
    st.setValue("rampEvery", trainer.everyBars);
    st.setValue("rampStep", trainer.step);
    st.setValue("rampMax", trainer.maxBpm);
    st.setValue("callResponse", trainer.callResponse);
    st.setValue("callBars", trainer.callBars);
    st.setValue("playGuideTones", trainer.playGuideTones);
    st.setValue("transpose", transpose);
    st.setValue("sharps", sharps);
    st.setValue("bassClef", bassClef);
    st.setValue("lookAhead", lookAhead);
}

void Session::load(QSettings& st)
{
    PracticeSettings& p = practice;
    p.mode = Mode(std::clamp(st.value("mode", int(p.mode)).toInt(), 0, int(Mode::RandomChord)));
    p.key = theory::mod12(st.value("key", p.key).toInt());
    p.quality = std::max(0, theory::qualityIndex(st.value("quality", theory::qualities()[p.quality].id).toString()));
    p.progression = st.value("progression", p.progression).toInt();
    p.song = st.value("song", p.song).toString();
    if (p.progression == kSongProgression ? !findSong(p.song)
                                          : p.progression != kCustomProgression
                                                && (p.progression < 0 || p.progression >= progressionTemplates().size()))
        p.progression = 0;
    p.customProgression = st.value("customProgression", p.customProgression).toString();
    p.customName = st.value("customName", p.customName).toString();
    p.cycleInterval = st.value("cycleInterval", p.cycleInterval).toInt();
    p.barsPerChord = std::clamp(st.value("barsPerChord", p.barsPerChord).toInt(), 1, 16);
    p.scale = scales::indexOf(st.value("scale").toString());
    p.scalePattern = std::max(0, scales::patternIndex(st.value("scalePattern").toString()));
    p.scaleNotesPerBeat = std::clamp(st.value("scaleNotesPerBeat", p.scaleNotesPerBeat).toInt(), 1, 4);
    p.scaleApplyBars = std::clamp(st.value("scaleApplyBars", p.scaleApplyBars).toInt(), 0, 16);
    p.randomQualities.clear();
    for (const QString& id : st.value("randomQualities").toStringList())
        if (const int q = theory::qualityIndex(id); q >= 0)
            p.randomQualities << q;
    timing.bpm = std::clamp(st.value("bpm", timing.bpm).toDouble(), 30.0, 400.0);
    timing.beatsPerBar = std::clamp(st.value("beatsPerBar", timing.beatsPerBar).toInt(), 1, 16);
    timing.beatUnit = st.value("beatUnit", timing.beatUnit).toInt() == 8 ? 8 : 4;
    timing.grouping = parseGrouping(st.value("grouping").toString(), timing.beatsPerBar);
    timing.swing = std::clamp(st.value("swing", timing.swing).toDouble(), 0.5, 0.75);
    timing.countInBars = std::clamp(st.value("countInBars", timing.countInBars).toInt(), 0, 4);
    mix.master = st.value("master", mix.master).toFloat();
    mix.chords = st.value("chords", mix.chords).toFloat();
    mix.bass = st.value("bass", mix.bass).toFloat();
    mix.click = st.value("click", mix.click).toFloat();
    mix.drums = st.value("drums", mix.drums).toFloat();
    mix.melody = st.value("melody", mix.melody).toFloat();
    mix.drumStyle = DrumStyle(std::clamp(st.value("drumStyle", int(mix.drumStyle)).toInt(), 0, int(DrumStyle::Funk)));
    mix.comp = CompStyle(std::clamp(st.value("comp", int(mix.comp)).toInt(), 0, int(CompStyle::Waltz)));
    mix.bassStyle = BassStyle(std::clamp(st.value("bassStyle", int(mix.bassStyle)).toInt(), 0, int(BassStyle::Off)));
    mix.gapEnabled = st.value("gapEnabled", mix.gapEnabled).toBool();
    mix.gapPlayBars = st.value("gapPlayBars", mix.gapPlayBars).toInt();
    mix.gapMuteBars = st.value("gapMuteBars", mix.gapMuteBars).toInt();
    trainer.enabled = st.value("rampEnabled", trainer.enabled).toBool();
    trainer.everyBars = st.value("rampEvery", trainer.everyBars).toInt();
    trainer.step = st.value("rampStep", trainer.step).toInt();
    trainer.maxBpm = st.value("rampMax", trainer.maxBpm).toInt();
    trainer.callResponse = st.value("callResponse", trainer.callResponse).toBool();
    trainer.callBars = st.value("callBars", trainer.callBars).toInt();
    trainer.playGuideTones = st.value("playGuideTones", trainer.playGuideTones).toBool();
    transpose = theory::mod12(st.value("transpose", transpose).toInt());
    sharps = st.value("sharps", sharps).toBool();
    bassClef = st.value("bassClef", bassClef).toBool();
    lookAhead = std::clamp(st.value("lookAhead", lookAhead).toInt(), 0, 4);
}
