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
        muted_ = false;
        releaseKind(VoiceKind::Piano);
        releaseKind(VoiceKind::Bass);
    }
    QMutexLocker elock(&eventMutex_);
    events_.clear();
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

    EngineEvent ev;
    ev.type = EngineEventType::ChordChange;
    ev.current = current_;
    for (int i = 0; i < 4 && i < int(queue_.size()); ++i)
        ev.upcoming.push_back(queue_[i]);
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

    if (beatsLeftInChord_ <= 0)
        startNextChord(frameOffset);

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
    }

    playClick(beatInBar_, false);
    playBass(frameOffset);
    playComp(true);

    EngineEvent ev;
    ev.type = EngineEventType::Beat;
    ev.bar = barIndex_;
    ev.beat = beatInBar_;
    ev.beatsPerBar = timing_.beatsPerBar;
    ev.grouping = grouping_;
    ev.muted = muted_;
    postEvent(std::move(ev), frameOffset);

    ++beatInChord_;
    --beatsLeftInChord_;
    if (++beatInBar_ >= timing_.beatsPerBar) {
        beatInBar_ = 0;
        ++barIndex_;
    }
}

void SynthDevice::onOffbeat(int)
{
    if (countInBeatsLeft_ > 0 || !hasCurrent_)
        return;
    playComp(false);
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
    if (mix_.bassStyle == BassStyle::Off || !hasCurrent_)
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
    if (mix_.comp == CompStyle::Off || !hasCurrent_)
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

void SynthDevice::noteOn(VoiceKind kind, int midi, float velocity, double holdSeconds)
{
    if (kind == VoiceKind::Bass)
        releaseKind(VoiceKind::Bass); // monophonic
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
        case VoiceKind::Click:
            env = std::exp(-v.t * 70.0);
            s = std::sin(ph) * 0.35;
            if (v.t > 0.12)
                v.active = false;
            break;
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
