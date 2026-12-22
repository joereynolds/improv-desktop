#include "synth.h"

#include <QMutexLocker>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr double kTwoPi = 6.283185307179586;
constexpr int kLookahead = 6;

double midiToFreq(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }
} // namespace

SynthDevice::SynthDevice(QObject* parent) : QIODevice(parent)
{
    rngState_ ^= quint32(std::chrono::steady_clock::now().time_since_epoch().count());
    if (rngState_ == 0)
        rngState_ = 1;
}

quint32 SynthDevice::nextRandom()
{
    quint32 x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return x;
}

void SynthDevice::configure(const QAudioFormat& format, int latencyFrames)
{
    QMutexLocker lock(&mutex_);
    format_ = format;
    sampleRate_ = format.sampleRate();
    channels_ = format.channelCount();
    bytesPerSample_ = format.bytesPerSample();
    latencyFrames_ = latencyFrames;
}

void SynthDevice::startPlayback(const PracticeSettings& practice, const TimingSettings& timing, const MixSettings& mix,
                                const TrainerSettings& trainer)
{
    {
        QMutexLocker lock(&mutex_);
        practice_ = practice;
        timing_ = timing;
        timing_.bpm = std::clamp(timing_.bpm, 20.0, 400.0);
        timing_.beatsPerBar = std::max(1, timing_.beatsPerBar);
        pendingTiming_.reset();
        mix_ = mix;
        trainer_ = trainer;
        QVector<int> g = timing_.grouping;
        int sum = 0;
        for (int v : g)
            sum += v;
        grouping_ = (sum == timing_.beatsPerBar && !g.isEmpty()) ? g : defaultGrouping(timing_.beatsPerBar, timing_.beatUnit);

        generator_.reset();
        queue_.clear();
        pendingRebuild_ = true;
        hasCurrent_ = false;
        releaseKind(VoiceKind::Drone);
        droneRoot_ = -1;
        countInTotal_ = std::max(0, timing_.countInBars) * timing_.beatsPerBar;
        countInBeatsLeft_ = countInTotal_;
        samplesToTick_ = 0.0;
        nextTickOffbeat_ = false;
        beatInBar_ = 0;
        barIndex_ = 0;
        beatsLeftInChord_ = 0;
        beatInChord_ = 0;
        muted_ = false;
        lastBassMidi_ = 40;
        leadMidi_ = 72;
        leadDirection_ = 1;
        callPhase_ = 0;
        lastGuideMidi_ = 64;
        currentGuide_ = {};
        finishing_ = false;
        playing_ = true;
    }
    QMutexLocker elock(&eventMutex_);
    events_.clear();
}

void SynthDevice::stopPlayback()
{
    {
        QMutexLocker lock(&mutex_);
        playing_ = false;
        finishing_ = false;
        muted_ = false;
        releaseKind(VoiceKind::Piano);
        releaseKind(VoiceKind::Bass);
        releaseKind(VoiceKind::Lead);
        releaseKind(VoiceKind::Guide);
        releaseKind(VoiceKind::Drone);
        releaseKind(VoiceKind::Tune);
        pendingMelody_.clear();
        droneRoot_ = -1;
    }
    QMutexLocker elock(&eventMutex_);
    events_.clear();
}

void SynthDevice::finishAtEnd()
{
    QMutexLocker lock(&mutex_);
    if (playing_)
        finishing_ = true;
}

bool SynthDevice::isPlaying() const
{
    QMutexLocker lock(&mutex_);
    return playing_;
}

void SynthDevice::setTiming(const TimingSettings& timing)
{
    QMutexLocker lock(&mutex_);
    const bool meterChanged = timing.beatsPerBar != timing_.beatsPerBar || timing.beatUnit != timing_.beatUnit ||
                              timing.grouping != timing_.grouping;
    timing_.bpm = std::clamp(timing.bpm, 20.0, 400.0);
    timing_.swing = std::clamp(timing.swing, 0.5, 0.8);
    timing_.countInBars = timing.countInBars;
    if (!meterChanged)
        return;
    if (playing_) {
        pendingTiming_ = timing; // applied at the next chord boundary so bars stay coherent
    } else {
        timing_ = timing;
    }
}

void SynthDevice::setMix(const MixSettings& mix)
{
    QMutexLocker lock(&mutex_);
    mix_ = mix;
    if (!mix_.gapEnabled)
        muted_ = false;
}

void SynthDevice::setTrainer(const TrainerSettings& trainer)
{
    QMutexLocker lock(&mutex_);
    trainer_ = trainer;
}

void SynthDevice::setPractice(const PracticeSettings& practice)
{
    QMutexLocker lock(&mutex_);
    practice_ = practice;
    pendingRebuild_ = true;
}

std::vector<EngineEvent> SynthDevice::takeDueEvents(std::chrono::steady_clock::time_point until)
{
    QMutexLocker lock(&eventMutex_);
    auto firstFuture = std::find_if(events_.begin(), events_.end(), [&](const EngineEvent& e) { return e.due > until; });
    std::vector<EngineEvent> due(std::make_move_iterator(events_.begin()), std::make_move_iterator(firstFuture));
    events_.erase(events_.begin(), firstFuture);
    return due;
}

void SynthDevice::postEvent(EngineEvent ev, int frameOffset)
{
    const double seconds = double(latencyFrames_.load() + frameOffset) / sampleRate_;
    ev.due = blockStart_ + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                               std::chrono::duration<double>(seconds));
    QMutexLocker lock(&eventMutex_);
    events_.push_back(std::move(ev));
}

double SynthDevice::tickLengthSamples(bool offbeat) const
{
    const double beat = sampleRate_ * secondsPerBeat();
    return offbeat ? beat * (1.0 - timing_.swing) : beat * timing_.swing;
}

bool SynthDevice::isGroupStart(int beatInBar) const
{
    int pos = 0;
    for (int g : grouping_) {
        if (pos == beatInBar)
            return true;
        pos += g;
    }
    return false;
}

int SynthDevice::placeNear(int pc, int reference, int lo, int hi) const
{
    int best = -1;
    for (int m = lo; m <= hi; ++m) {
        if (theory::mod12(m) != pc)
            continue;
        if (best < 0 || std::abs(m - reference) < std::abs(best - reference))
            best = m;
    }
    return best < 0 ? lo + theory::mod12(pc - lo) : best;
}

void SynthDevice::rebuildGenerator()
{
    generator_ = std::make_unique<Generator>(practice_, timing_.beatsPerBar, nextRandom());
    queue_.clear();
}

void SynthDevice::refillQueue()
{
    while (int(queue_.size()) < kLookahead)
        queue_.push_back(generator_->next());
}

void SynthDevice::tick(int frameOffset)
{
    const bool off = nextTickOffbeat_;
    if (off)
        onOffbeat(frameOffset);
    else
        onBeat(frameOffset);
    samplesToTick_ += tickLengthSamples(off);
    nextTickOffbeat_ = !off;
}

void SynthDevice::startNextChord(int frameOffset)
{
    if (pendingTiming_) {
        timing_.beatsPerBar = std::max(1, pendingTiming_->beatsPerBar);
        timing_.beatUnit = pendingTiming_->beatUnit;
        timing_.grouping = pendingTiming_->grouping;
        pendingTiming_.reset();
        int sum = 0;
        for (int v : timing_.grouping)
            sum += v;
        grouping_ = (sum == timing_.beatsPerBar && !timing_.grouping.isEmpty())
                        ? timing_.grouping
                        : defaultGrouping(timing_.beatsPerBar, timing_.beatUnit);
        pendingRebuild_ = true;
        if (beatInBar_ != 0) {
            beatInBar_ = 0;
            ++barIndex_;
        }
    }
    if (pendingRebuild_ || !generator_) {
        rebuildGenerator();
        pendingRebuild_ = false;
    }
    refillQueue();
    current_ = queue_.front();
    queue_.pop_front();
    refillQueue();
    hasCurrent_ = true;
    beatsLeftInChord_ = current_.beats;
    beatInChord_ = 0;
    releaseKind(VoiceKind::Piano);

    // Scale practice: the scale's chord held as a constant drone (m7♭5 for Locrian …): the root low,
    // the rest of the chord in close position above it (no second root, so a ♭9 doesn't sit a half step from it).
    // It only changes when the chord does.
    if (practice_.drone) {
        const int chordId = current_.chord.root * 100 + current_.chord.quality;
        if (chordId != droneRoot_) {
            releaseKind(VoiceKind::Drone);
            droneRoot_ = chordId;
            const int low = 43 + theory::mod12(current_.chord.root - 43); // G2..F♯3
            noteOn(VoiceKind::Drone, low, 0.9f, -1.0);
            const auto& info = theory::qualities()[current_.chord.quality];
            const float each = 0.75f / float(std::max<qsizetype>(1, info.intervals.size()));
            for (int interval : info.intervals) {
                if (theory::mod12(interval) == 0)
                    continue;
                const int pc = theory::mod12(current_.chord.root + interval);
                noteOn(VoiceKind::Drone, 55 + theory::mod12(pc - 55), each * 2.0f, -1.0); // G3..F♯4
            }
        }
    } else if (droneRoot_ >= 0) {
        releaseKind(VoiceKind::Drone);
        droneRoot_ = -1;
    }

    EngineEvent ev;
    ev.type = EngineEventType::ChordChange;
    ev.current = current_;
    for (int i = 0; i < 4 && i < int(queue_.size()); ++i)
        ev.upcoming.push_back(queue_[i]);
    // Guide tones: progressions use the same smooth line the display draws; other modes continue
    // from the previous guide tone.
    if (!current_.progression.isEmpty() && current_.step >= 0)
        currentGuide_ = guideToneLine(progressionChords(current_.progression, current_.keyRoot)).value(current_.step);
    else
        currentGuide_ = nearestGuideTone(current_.chord, lastGuideMidi_);
    if (currentGuide_.midi > 0)
        lastGuideMidi_ = currentGuide_.midi;
    playGuideTone();
    ev.guideTone = currentGuide_;
    ev.generatorError = generator_->error();
    postEvent(std::move(ev), frameOffset);
}

void SynthDevice::onBeat(int frameOffset)
{
    if (countInBeatsLeft_ > 0) {
        const int idx = countInTotal_ - countInBeatsLeft_;
        const int b = idx % timing_.beatsPerBar;
        if (idx == 0) {
            // Let the player see what's coming while they count in.
            if (pendingRebuild_ || !generator_) {
                rebuildGenerator();
                pendingRebuild_ = false;
            }
            refillQueue();
            EngineEvent preview;
            preview.type = EngineEventType::ChordChange;
            preview.preview = true;
            for (int i = 0; i < 4 && i < int(queue_.size()); ++i)
                preview.upcoming.push_back(queue_[i]);
            preview.generatorError = generator_->error();
            postEvent(std::move(preview), frameOffset);
        }
        playClick(b, true);
        EngineEvent ev;
        ev.type = EngineEventType::Beat;
        ev.bar = idx / timing_.beatsPerBar - countInTotal_ / timing_.beatsPerBar;
        ev.beat = b;
        ev.beatsPerBar = timing_.beatsPerBar;
        ev.grouping = grouping_;
        ev.countIn = true;
        postEvent(std::move(ev), frameOffset);
        --countInBeatsLeft_;
        return;
    }

    if (beatsLeftInChord_ <= 0) {
        // Finishing: stop once the last chord has had its full length, on a bar line, and in a
        // progression only when the next chord would start the form again.
        if (finishing_ && hasCurrent_ && beatInBar_ == 0 && (queue_.empty() || queue_.front().step <= 0)) {
            playing_ = false;
            finishing_ = false;
            releaseKind(VoiceKind::Piano);
            releaseKind(VoiceKind::Bass);
            releaseKind(VoiceKind::Lead);
            releaseKind(VoiceKind::Guide);
            releaseKind(VoiceKind::Drone);
            releaseKind(VoiceKind::Tune);
            pendingMelody_.clear();
            droneRoot_ = -1;
            EngineEvent ev;
            ev.type = EngineEventType::Stopped;
            postEvent(std::move(ev), frameOffset);
            return;
        }
        startNextChord(frameOffset);
    }

    if (beatInBar_ == 0) {
        const int cycle = std::max(1, mix_.gapPlayBars) + std::max(1, mix_.gapMuteBars);
        muted_ = mix_.gapEnabled && (barIndex_ % cycle) >= std::max(1, mix_.gapPlayBars);
        if (trainer_.enabled && barIndex_ > 0 && trainer_.everyBars > 0 && barIndex_ % trainer_.everyBars == 0 &&
            timing_.bpm < trainer_.maxBpm) {
            timing_.bpm = std::min<double>(timing_.bpm + trainer_.step, trainer_.maxBpm);
            EngineEvent t;
            t.type = EngineEventType::Tempo;
            t.bpm = timing_.bpm;
            postEvent(std::move(t), frameOffset);
        }
        const int newPhase = trainer_.callResponse
                                 ? ((barIndex_ % (2 * std::max(1, trainer_.callBars))) < std::max(1, trainer_.callBars) ? 1 : 2)
                                 : 0;
        if (newPhase != 1)
            releaseKind(VoiceKind::Lead);
        callPhase_ = newPhase;
    }

    playClick(beatInBar_, false);
    playBass(frameOffset);
    playComp(true);
    playDrums(true);
    playLead(true);
    scheduleMelody(frameOffset);

    EngineEvent ev;
    ev.type = EngineEventType::Beat;
    ev.bar = barIndex_;
    ev.beat = beatInBar_;
    ev.beatsPerBar = timing_.beatsPerBar;
    ev.grouping = grouping_;
    ev.muted = muted_;
    ev.callPhase = callPhase_;
    postEvent(std::move(ev), frameOffset);

    ++beatInChord_;
    --beatsLeftInChord_;
    if (++beatInBar_ >= timing_.beatsPerBar) {
        beatInBar_ = 0;
        ++barIndex_;
    }
}

// Songs' melodies: the notes starting in this beat, each at its place within it. An off-beat eighth is
// swung like the rest of the band.
void SynthDevice::scheduleMelody(int)
{
    if (!mix_.playMelody || current_.melody.isEmpty())
        return;
    const double spb = secondsPerBeat() * sampleRate_;
    for (const LeadNote& n : current_.melody) {
        if (n.start < beatInChord_ - 1e-6 || n.start >= beatInChord_ + 1 - 1e-6)
            continue;
        double frac = n.start - beatInChord_;
        if (std::abs(frac - 0.5) < 1e-6)
            frac = timing_.swing;
        // Hold for most of the written length, so repeated notes are heard as separate notes.
        const double hold = std::max(0.06, n.length * secondsPerBeat() * 0.92 - 0.02);
        pendingMelody_.push_back({frac * spb, n.midi, hold}); // counted from this frame
    }
}

void SynthDevice::onOffbeat(int)
{
    if (countInBeatsLeft_ > 0 || !hasCurrent_)
        return;
    playComp(false);
    playDrums(false);
    playLead(false);
}

void SynthDevice::playClick(int beatInBar, bool countIn)
{
    float level = mix_.click;
    if (countIn)
        level = std::max(level, 0.5f); // the count-in must always be audible
    if (level <= 0.001f)
        return;
    int midi;
    float vel;
    if (beatInBar == 0) {
        midi = 93; // A6
        vel = 1.0f;
    } else if (isGroupStart(beatInBar)) {
        midi = 88;
        vel = 0.75f;
    } else {
        midi = 81;
        vel = 0.5f;
    }
    noteOn(VoiceKind::Click, midi, vel * level, -1.0);
}

void SynthDevice::playBass(int)
{
    if (mix_.bassStyle == BassStyle::Off || !hasCurrent_ || practice_.drone)
        return;
    const auto& info = theory::qualities()[current_.chord.quality];
    const int root = current_.chord.root;
    const double beatSec = secondsPerBeat();
    const bool chordStart = beatInChord_ == 0;

    switch (mix_.bassStyle) {
    case BassStyle::Root:
        if (chordStart || beatInBar_ == 0) {
            lastBassMidi_ = placeNear(root, lastBassMidi_, 33, 47);
            noteOn(VoiceKind::Bass, lastBassMidi_, chordStart ? 1.0f : 0.8f, -1.0);
        }
        break;
    case BassStyle::RootFifth: {
        bool second = grouping_.size() > 1 ? isGroupStart(beatInBar_)
                                           : (timing_.beatsPerBar >= 4 && beatInBar_ == timing_.beatsPerBar / 2);
        if (chordStart || beatInBar_ == 0) {
            lastBassMidi_ = placeNear(root, lastBassMidi_, 33, 47);
            noteOn(VoiceKind::Bass, lastBassMidi_, 1.0f, -1.0);
        } else if (second) {
            const int fifth = theory::mod12(root + (info.intervals.size() > 2 ? info.intervals[2] : 7));
            lastBassMidi_ = placeNear(fifth, lastBassMidi_, 31, 50);
            noteOn(VoiceKind::Bass, lastBassMidi_, 0.85f, -1.0);
        }
        break;
    }
    case BassStyle::Walking: {
        int midi;
        if (chordStart) {
            midi = placeNear(root, lastBassMidi_, 28, 48);
        } else if (beatsLeftInChord_ == 1 && !queue_.empty()) {
            // Chromatic approach into the next chord's root.
            const int target = placeNear(queue_.front().chord.root, lastBassMidi_, 30, 48);
            midi = target + ((random01() < 0.5) ? -1 : 1);
        } else {
            const QVector<int> pcs = theory::chordPitchClasses(current_.chord);
            int pc;
            int guard = 0;
            do {
                pc = pcs[int(nextRandom() % quint32(std::min<qsizetype>(pcs.size(), 4)))];
            } while (pc == theory::mod12(lastBassMidi_) && ++guard < 8);
            midi = placeNear(pc, lastBassMidi_ + ((random01() < 0.5) ? 3 : -3), 28, 50);
        }
        lastBassMidi_ = midi;
        noteOn(VoiceKind::Bass, midi, chordStart ? 1.0f : 0.85f, beatSec * 0.92);
        break;
    }
    case BassStyle::Off:
        break;
    }
}

void SynthDevice::playComp(bool onBeatTick)
{
    if (mix_.comp == CompStyle::Off || !hasCurrent_ || practice_.drone)
        return;
    const double beatSec = secondsPerBeat();
    // On the offbeat tick, onBeat() has already advanced the counters: the beat we're "and"-ing is one back.
    const int beatOfTick = onBeatTick ? beatInBar_ : (beatInBar_ + timing_.beatsPerBar - 1) % timing_.beatsPerBar;
    const int chordBeatOfTick = onBeatTick ? beatInChord_ : beatInChord_ - 1;
    const bool chordStart = onBeatTick && beatInChord_ == 0;

    bool hit = false;
    double hold = -1.0;
    float vel = 0.8f;
    switch (mix_.comp) {
    case CompStyle::Sustain:
        if (chordStart) {
            hit = true;
            vel = 0.9f;
        } else if (onBeatTick && beatOfTick == 0) {
            hit = true; // gentle re-strike each bar so long chords don't fade out
            vel = 0.55f;
        }
        break;
    case CompStyle::Quarters:
        if (onBeatTick) {
            hit = true;
            hold = beatSec * 0.7;
            vel = chordStart ? 0.85f : (isGroupStart(beatOfTick) ? 0.7f : 0.55f);
        }
        break;
    case CompStyle::Charleston:
        if (chordStart || (onBeatTick && beatOfTick == 0)) {
            hit = true;
            hold = beatSec * 0.9;
            vel = 0.85f;
        } else if (!onBeatTick && beatOfTick == 1 && chordBeatOfTick >= 1) {
            hit = true;
            hold = beatSec * 0.45;
            vel = 0.75f;
        }
        break;
    case CompStyle::Random:
        if (chordStart) {
            hit = true;
            hold = beatSec * (0.6 + random01());
            vel = 0.85f;
        } else if (random01() < (onBeatTick ? 0.18 : 0.26)) {
            hit = true;
            hold = beatSec * (0.3 + random01() * 0.9);
            vel = float(0.55 + random01() * 0.3);
        }
        break;
    case CompStyle::Bossa: {
        // Two-bar bossa guitar figure on the eighth-note grid; other meters accent the group starts.
        static const bool barA[8] = {true, false, false, true, false, false, true, false};
        static const bool barB[8] = {false, false, true, false, false, true, false, false};
        const int slot = beatOfTick * 2 + (onBeatTick ? 0 : 1);
        const int barOfTick = (!onBeatTick && beatInBar_ == 0) ? barIndex_ - 1 : barIndex_;
        if (timing_.beatsPerBar == 4)
            hit = chordStart || (barOfTick % 2 == 0 ? barA : barB)[slot];
        else
            hit = chordStart || (onBeatTick && isGroupStart(beatOfTick)) || (!onBeatTick && beatOfTick % 2 == 1);
        hold = beatSec * 0.45;
        vel = 0.7f;
        break;
    }
    case CompStyle::Funk: {
        // Short, percussive stabs with a syncopated "and of 2".
        static const bool stabs[8] = {true, false, false, true, false, false, true, true};
        const int slot = beatOfTick * 2 + (onBeatTick ? 0 : 1);
        if (timing_.beatsPerBar == 4)
            hit = chordStart || stabs[slot];
        else
            hit = chordStart || (!onBeatTick && isGroupStart(beatOfTick));
        hold = beatSec * 0.18;
        vel = slot == 0 ? 0.85f : 0.7f;
        break;
    }
    case CompStyle::Waltz:
        // "Oom-pah-pah": the bass takes beat 1, chords on the other beats.
        if (chordStart && beatOfTick != 0) {
            hit = true;
        } else if (onBeatTick && beatOfTick != 0) {
            hit = true;
        }
        hold = beatSec * 0.55;
        vel = 0.6f;
        break;
    case CompStyle::Off:
        break;
    }
    if (!hit)
        return;

    releaseKind(VoiceKind::Piano);
    const auto& info = theory::qualities()[current_.chord.quality];
    const bool rootless = mix_.bassStyle != BassStyle::Off && mix_.bass > 0.01f && info.intervals.size() >= 4;
    for (int i = 0; i < info.intervals.size(); ++i) {
        if (rootless && i == 0)
            continue;
        const int pc = theory::mod12(current_.chord.root + info.intervals[i]);
        const int midi = 55 + theory::mod12(pc - 55); // G3..F♯4 close voicing
        noteOn(VoiceKind::Piano, midi, vel, hold);
    }
}

void SynthDevice::playDrums(bool onBeatTick)
{
    if (mix_.drumStyle == DrumStyle::Off || mix_.drums <= 0.001f || !hasCurrent_ || practice_.drone)
        return;
    const int bpb = timing_.beatsPerBar;
    const int beatOfTick = onBeatTick ? beatInBar_ : (beatInBar_ + bpb - 1) % bpb;
    const int barOfTick = (!onBeatTick && beatInBar_ == 0) ? barIndex_ - 1 : barIndex_;
    const int slot = beatOfTick * 2 + (onBeatTick ? 0 : 1);
    const bool fourFour = bpb == 4;
    const bool groupStart = onBeatTick && isGroupStart(beatOfTick);
    // Backbeat: beats 2 and 4 in 4/4; elsewhere the start of the last group, or every other beat.
    const bool backbeat = onBeatTick && (grouping_.size() > 1 ? (beatOfTick != 0 && groupStart && beatOfTick ==
                                                                     bpb - grouping_.last())
                                                               : beatOfTick % 2 == 1);
    auto hit = [this](VoiceKind k, float vel) { noteOn(k, 60, vel, -1.0); };

    switch (mix_.drumStyle) {
    case DrumStyle::Swing: {
        // Ride "ding, ding-a ding": every beat, plus the swung "and" after beats 2 and 4.
        const bool skip = !onBeatTick && (fourFour ? beatOfTick % 2 == 1
                                                   : (beatOfTick + 1 < bpb && isGroupStart(beatOfTick + 1)) ||
                                                         beatOfTick == bpb - 1);
        if (onBeatTick)
            hit(VoiceKind::Ride, beatOfTick == 0 ? 0.8f : 0.65f);
        else if (skip)
            hit(VoiceKind::Ride, 0.45f);
        if (backbeat)
            hit(VoiceKind::Hat, 0.55f); // hi-hat foot
        if (onBeatTick)
            hit(VoiceKind::Kick, 0.22f); // feathered bass drum
        break;
    }
    case DrumStyle::Straight:
        hit(VoiceKind::Hat, onBeatTick ? 0.6f : 0.4f);
        if (fourFour ? (slot == 0 || slot == 4 || slot == 5) : groupStart && !backbeat)
            hit(VoiceKind::Kick, slot == 5 ? 0.6f : 0.9f);
        if (backbeat)
            hit(VoiceKind::Snare, 0.8f);
        break;
    case DrumStyle::Bossa: {
        hit(VoiceKind::Hat, onBeatTick ? 0.35f : 0.25f);
        static const bool kick[8] = {true, false, false, true, true, false, false, true};
        if (fourFour ? kick[slot] : groupStart)
            hit(VoiceKind::Kick, (slot == 0 || slot == 4) ? 0.75f : 0.5f);
        // 3-2 bossa clave on the cross-stick, over two bars.
        static const bool claveA[8] = {true, false, false, true, false, false, true, false};
        static const bool claveB[8] = {false, false, true, false, true, false, false, false};
        if (fourFour ? (barOfTick % 2 == 0 ? claveA : claveB)[slot] : (onBeatTick && !groupStart))
            hit(VoiceKind::Rim, 0.7f);
        break;
    }
    case DrumStyle::Funk: {
        hit(VoiceKind::Hat, onBeatTick ? 0.6f : 0.45f);
        static const bool kick[8] = {true, false, false, true, false, true, false, false};
        if (fourFour ? kick[slot] : groupStart)
            hit(VoiceKind::Kick, 0.9f);
        if (backbeat)
            hit(VoiceKind::Snare, 0.85f);
        else if (!onBeatTick && random01() < 0.15)
            hit(VoiceKind::Snare, 0.18f); // ghost note
        break;
    }
    case DrumStyle::Off:
        break;
    }
}

void SynthDevice::playLead(bool onBeatTick)
{
    if (callPhase_ != 1 || !hasCurrent_)
        return;
    const int bpb = timing_.beatsPerBar;
    const int beatOfTick = onBeatTick ? beatInBar_ : (beatInBar_ + bpb - 1) % bpb;
    const int barOfTick = (!onBeatTick && beatInBar_ == 0) ? barIndex_ - 1 : barIndex_;
    const int callBars = std::max(1, trainer_.callBars);
    const int barInCall = barOfTick % (2 * callBars);
    const bool phraseStart = onBeatTick && barInCall == 0 && beatOfTick == 0;

    // Leave the last beat of the call empty so the phrase has a clear ending before your turn.
    if (barInCall == callBars - 1 && beatOfTick == bpb - 1) {
        releaseKind(VoiceKind::Lead);
        return;
    }
    if (!phraseStart && random01() >= (onBeatTick ? 0.6 : 0.42))
        return;

    const auto& q = theory::qualities()[current_.chord.quality];
    const int root = current_.chord.root;
    QVector<int> scalePcs;
    for (int iv : (q.scales.isEmpty() ? q.intervals : q.scales.first().intervals))
        scalePcs.push_back(theory::mod12(root + iv));
    const QVector<int> chordPcs = theory::chordPitchClasses(current_.chord);

    if (leadMidi_ > 82)
        leadDirection_ = -1;
    else if (leadMidi_ < 64)
        leadDirection_ = 1;
    else if (random01() < 0.25)
        leadDirection_ = -leadDirection_;

    int midi;
    if (phraseStart || (onBeatTick && random01() < 0.5)) {
        // Strong beats: land on a chord tone near where the line is heading.
        const int aim = leadMidi_ + leadDirection_ * 2;
        midi = -1;
        for (int m = 60; m <= 86; ++m)
            if (chordPcs.contains(theory::mod12(m)) && (midi < 0 || std::abs(m - aim) < std::abs(midi - aim)))
                midi = m;
    } else {
        // Otherwise step (or skip) through the scale.
        const int steps = random01() < 0.75 ? 1 : 2;
        midi = leadMidi_;
        for (int s = 0; s < steps; ++s) {
            do {
                midi += leadDirection_;
            } while (!scalePcs.contains(theory::mod12(midi)) && midi > 50 && midi < 96);
        }
    }
    leadMidi_ = midi;
    const double beat = secondsPerBeat();
    const double hold = onBeatTick ? beat * (random01() < 0.3 ? 1.6 : 0.85) : beat * 0.45;
    noteOn(VoiceKind::Lead, midi, onBeatTick ? 0.85f : 0.7f, hold);
}

void SynthDevice::playGuideTone()
{
    releaseKind(VoiceKind::Guide);
    if (trainer_.playGuideTones && currentGuide_.midi > 0)
        noteOn(VoiceKind::Guide, currentGuide_.midi, 0.8f, -1.0);
}

float SynthDevice::noise()
{
    return float((nextRandom() >> 8) * (2.0 / 16777216.0) - 1.0);
}

void SynthDevice::noteOn(VoiceKind kind, int midi, float velocity, double holdSeconds)
{
    if (kind == VoiceKind::Bass || kind == VoiceKind::Lead || kind == VoiceKind::Guide || kind == VoiceKind::Tune)
        releaseKind(kind); // monophonic
    Voice* slot = nullptr;
    for (auto& v : voices_) {
        if (!v.active) {
            slot = &v;
            break;
        }
    }
    if (!slot) { // steal the oldest voice
        slot = &voices_[0];
        for (auto& v : voices_)
            if (v.t > slot->t)
                slot = &v;
    }
    *slot = Voice{};
    slot->active = true;
    slot->kind = kind;
    slot->freq = midiToFreq(midi);
    slot->velocity = velocity;
    slot->holdSeconds = holdSeconds;
}

void SynthDevice::releaseKind(VoiceKind kind)
{
    for (auto& v : voices_)
        if (v.active && v.kind == kind && v.releaseT < 0)
            v.releaseT = v.t;
}

float SynthDevice::renderSample()
{
    const double dt = 1.0 / sampleRate_;
    double out = 0.0;
    const double pianoGain = mix_.chords * 0.14;
    const double bassGain = mix_.bass * 0.42;

    for (auto& v : voices_) {
        if (!v.active)
            continue;
        if (v.holdSeconds >= 0 && v.releaseT < 0 && v.t >= v.holdSeconds)
            v.releaseT = v.t;

        double s = 0.0;
        double env = 0.0;
        const double ph = kTwoPi * v.phase;
        switch (v.kind) {
        case VoiceKind::Piano: {
            // 2-operator FM electric piano with a short metallic "tine" transient.
            const double attack = v.t < 0.003 ? v.t / 0.003 : 1.0;
            env = attack * (0.6 * std::exp(-v.t * 1.3) + 0.4 * std::exp(-v.t * 0.3));
            const double index = 0.3 + 1.5 * std::exp(-v.t * 6.0);
            s = std::sin(ph + index * std::sin(kTwoPi * v.modPhase));
            s += 0.07 * std::exp(-v.t * 30.0) * std::sin(ph * 7.0);
            s *= pianoGain;
            if (v.releaseT >= 0)
                env *= std::exp(-(v.t - v.releaseT) * 9.0);
            if (v.t > 12.0 || (v.releaseT >= 0 && v.t - v.releaseT > 0.8))
                v.active = false;
            break;
        }
        case VoiceKind::Bass: {
            const double attack = v.t < 0.005 ? v.t / 0.005 : 1.0;
            env = attack * (0.5 + 0.5 * std::exp(-v.t * 4.0));
            s = std::sin(ph) + 0.5 * std::sin(2 * ph) + 0.22 * std::sin(3 * ph) +
                0.15 * std::exp(-v.t * 15.0) * std::sin(4 * ph);
            s *= bassGain;
            if (v.releaseT >= 0)
                env *= std::exp(-(v.t - v.releaseT) * 25.0);
            if (v.t > 12.0 || (v.releaseT >= 0 && v.t - v.releaseT > 0.4))
                v.active = false;
            break;
        }
        case VoiceKind::Drone: {
            // An organ-like tone that never fades: slow swell, a gentle beat, a long release.
            const double attack = v.t < 0.4 ? v.t / 0.4 : 1.0;
            env = attack * (1.0 + 0.04 * std::sin(kTwoPi * 0.3 * v.t));
            s = std::sin(ph) + 0.4 * std::sin(2 * ph) + 0.15 * std::sin(3 * ph) + 0.06 * std::sin(4 * ph);
            s *= mix_.chords * 0.11;
            if (v.releaseT >= 0)
                env *= std::exp(-(v.t - v.releaseT) * 5.0);
            if (v.releaseT >= 0 && v.t - v.releaseT > 1.5)
                v.active = false;
            break;
        }
        case VoiceKind::Click:
            env = std::exp(-v.t * 70.0);
            s = std::sin(ph) * 0.35;
            if (v.t > 0.12)
                v.active = false;
            break;
        case VoiceKind::Lead:
        case VoiceKind::Tune:
        case VoiceKind::Guide: {
            // A soft, flute-like voice with delayed vibrato. Guide tones are mellower and quieter.
            const bool lead = v.kind != VoiceKind::Guide;
            const double attackTime = lead ? 0.015 : 0.06;
            const double attack = v.t < attackTime ? v.t / attackTime : 1.0;
            env = attack * (0.75 + 0.25 * std::exp(-v.t * 3.0));
            const double vibrato = 0.5 * std::min(1.0, v.t * 2.0) * std::sin(kTwoPi * 5.0 * v.t);
            s = std::sin(ph + vibrato) + (lead ? 0.15 : 0.06) * std::sin(2 * ph) + (lead ? 0.05 : 0.0) * std::sin(3 * ph);
            s *= mix_.melody * (lead ? 0.24 : 0.17);
            if (v.releaseT >= 0)
                env *= std::exp(-(v.t - v.releaseT) * (lead ? 14.0 : 8.0));
            if (v.t > 30.0 || (v.releaseT >= 0 && v.t - v.releaseT > 0.6))
                v.active = false;
            break;
        }
        case VoiceKind::Kick:
            v.freq = 45.0 + 95.0 * std::exp(-v.t * 30.0); // pitch drop gives the thump
            env = std::exp(-v.t * 9.0);
            s = std::sin(ph) * mix_.drums * 0.9;
            if (v.t > 0.5)
                v.active = false;
            break;
        case VoiceKind::Snare: {
            const double n = noise();
            v.filter += 0.3 * (n - v.filter);
            env = 1.0;
            s = (0.55 * (n - v.filter) * std::exp(-v.t * 22.0) +
                 0.35 * std::sin(kTwoPi * 185.0 * v.t) * std::exp(-v.t * 35.0)) *
                mix_.drums * 0.5;
            if (v.t > 0.35)
                v.active = false;
            break;
        }
        case VoiceKind::Hat: {
            const double n = noise();
            v.filter += 0.6 * (n - v.filter);
            env = std::exp(-v.t * 70.0);
            s = (n - v.filter) * mix_.drums * 0.22;
            if (v.t > 0.12)
                v.active = false;
            break;
        }
        case VoiceKind::Ride: {
            const double n = noise();
            v.filter += 0.5 * (n - v.filter);
            env = 1.0;
            s = (0.3 * (n - v.filter) * std::exp(-v.t * 6.0) +
                 0.12 * (std::sin(kTwoPi * 3170.0 * v.t) + std::sin(kTwoPi * 4920.0 * v.t)) * std::exp(-v.t * 5.0) +
                 0.1 * std::sin(kTwoPi * 820.0 * v.t) * std::exp(-v.t * 12.0)) *
                mix_.drums * 0.25;
            if (v.t > 1.2)
                v.active = false;
            break;
        }
        case VoiceKind::Rim: {
            const double n = noise();
            v.filter += 0.5 * (n - v.filter);
            env = 1.0;
            s = (0.6 * std::sin(kTwoPi * 1650.0 * v.t) * std::exp(-v.t * 90.0) +
                 0.4 * (n - v.filter) * std::exp(-v.t * 120.0)) *
                mix_.drums * 0.45;
            if (v.t > 0.08)
                v.active = false;
            break;
        }
        }
        out += s * env * v.velocity;

        v.phase += v.freq * dt;
        if (v.phase >= 1.0)
            v.phase -= 1.0;
        v.modPhase += v.freq * dt; // 1:1 modulator ratio
        if (v.modPhase >= 1.0)
            v.modPhase -= 1.0;
        v.t += dt;
    }

    const float target = muted_ ? 0.0f : 1.0f;
    gain_ += (target - gain_) * 0.002f; // ~10 ms fade for the gap trainer
    if (std::abs(target - gain_) < 1e-5f)
        gain_ = target; // snap so the fade never decays into denormals
    return float(std::tanh(out * mix_.master * gain_));
}

qint64 SynthDevice::readData(char* data, qint64 maxlen)
{
    QMutexLocker lock(&mutex_);
    const int frameBytes = bytesPerSample_ * channels_;
    if (frameBytes <= 0)
        return 0;
    const qint64 frames = maxlen / frameBytes;
    blockStart_ = std::chrono::steady_clock::now();
    const auto fmt = format_.sampleFormat();

    char* p = data;
    for (qint64 f = 0; f < frames; ++f) {
        if (playing_) {
            while (samplesToTick_ <= 0.0)
                tick(int(f));
            samplesToTick_ -= 1.0;
            for (auto it = pendingMelody_.begin(); it != pendingMelody_.end();) {
                if (it->samplesLeft <= 0.0) {
                    if (!muted_)
                        noteOn(VoiceKind::Tune, it->midi, 0.9f, it->holdSeconds);
                    it = pendingMelody_.erase(it);
                } else {
                    it->samplesLeft -= 1.0;
                    ++it;
                }
            }
        }
        const float s = renderSample();
        for (int c = 0; c < channels_; ++c) {
            switch (fmt) {
            case QAudioFormat::Float:
                std::memcpy(p, &s, 4);
                break;
            case QAudioFormat::Int16: {
                const qint16 v = qint16(std::clamp(s, -1.0f, 1.0f) * 32767.0f);
                std::memcpy(p, &v, 2);
                break;
            }
            case QAudioFormat::Int32: {
                const qint32 v = qint32(double(std::clamp(s, -1.0f, 1.0f)) * 2147483647.0);
                std::memcpy(p, &v, 4);
                break;
            }
            case QAudioFormat::UInt8:
                *reinterpret_cast<quint8*>(p) = quint8(128 + std::clamp(s, -1.0f, 1.0f) * 127.0f);
                break;
            default:
                std::memset(p, 0, bytesPerSample_);
                break;
            }
            p += bytesPerSample_;
        }
    }
    return frames * frameBytes;
}
