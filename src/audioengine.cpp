#include "audioengine.h"

#include <QAudioDevice>
#include <QAudioSink>
#include <QMediaDevices>

AudioEngine::AudioEngine(QObject* parent) : QObject(parent)
{
    qRegisterMetaType<EngineEvent>("EngineEvent");

    thread_.setObjectName("audio");
    thread_.start(QThread::TimeCriticalPriority);

    synth_ = new SynthDevice;
    synth_->moveToThread(&thread_);
    QMetaObject::invokeMethod(synth_, [this] { openOutput(); }, Qt::BlockingQueuedConnection);

    poll_.setTimerType(Qt::PreciseTimer);
    poll_.setInterval(4);
    connect(&poll_, &QTimer::timeout, this, &AudioEngine::pollEvents);
    poll_.start();
}

AudioEngine::~AudioEngine()
{
    poll_.stop();
    QMetaObject::invokeMethod(synth_, [this] { closeOutput(); }, Qt::BlockingQueuedConnection);
    thread_.quit();
    thread_.wait();
}

void AudioEngine::openOutput()
{
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.isNull()) {
        status_ = "No audio output device found — running silently.";
        return;
    }
    QAudioFormat format;
    format.setSampleRate(48000);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Float);
    if (!device.isFormatSupported(format)) {
        format.setSampleFormat(QAudioFormat::Int16);
        if (!device.isFormatSupported(format))
            format = device.preferredFormat();
    }

    sink_ = new QAudioSink(device, format);
    // ~30 ms buffer: tight enough for responsive changes, roomy enough to avoid dropouts.
    const int frames = format.sampleRate() * 30 / 1000;
    sink_->setBufferSize(qsizetype(frames) * format.bytesPerFrame());

    synth_->configure(format, frames);
    synth_->open(QIODevice::ReadOnly);
    sink_->start(synth_);

    // The backend may round the buffer size; use what it actually chose for UI sync.
    const qsizetype actual = sink_->bufferSize();
    if (actual > 0 && format.bytesPerFrame() > 0)
        synth_->configure(format, int(actual / format.bytesPerFrame()));

    if (sink_->error() != QAudio::NoError)
        status_ = QString("Audio error (%1) on %2").arg(int(sink_->error())).arg(device.description());
    else
        status_ = QString("Audio: %1 · %2 Hz · %3 ms buffer")
                      .arg(device.description())
                      .arg(format.sampleRate())
                      .arg(actual / format.bytesPerFrame() * 1000 / format.sampleRate());
}

void AudioEngine::closeOutput()
{
    if (sink_) {
        sink_->stop();
        delete sink_;
        sink_ = nullptr;
    }
    synth_->close();
    delete synth_;
    synth_ = nullptr;
}

void AudioEngine::pollEvents()
{
    if (!synth_)
        return;
    for (EngineEvent& ev : synth_->takeDueEvents()) {
        switch (ev.type) {
        case EngineEventType::Beat:
            emit beat(ev);
            break;
        case EngineEventType::ChordChange:
            emit chordChanged(ev);
            break;
        case EngineEventType::Tempo:
            emit tempoChanged(ev.bpm);
            break;
        case EngineEventType::Stopped:
            emit finished();
            break;
        }
    }
}
