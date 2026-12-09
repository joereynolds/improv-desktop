#pragma once

#include <QObject>
#include <QThread>
#include <QTimer>

#include "synth.h"

class QAudioSink;

// Owns the audio output. The sink and synth live on a dedicated thread so UI work can never
// starve the audio callback; sequencer events come back to the UI thread via a short polling
// timer, released when the matching audio actually reaches the speakers.
class AudioEngine : public QObject {
    Q_OBJECT
public:
    explicit AudioEngine(QObject* parent = nullptr);
    ~AudioEngine() override;

    SynthDevice* synth() const { return synth_; } // thread-safe API
    QString statusText() const { return status_; }

signals:
    void beat(const EngineEvent& ev);
    void chordChanged(const EngineEvent& ev);
    void tempoChanged(double bpm);
    void finished(); // the synth reached the end asked for by finishAtEnd()
    void statusChanged(const QString& text);

private:
    void openOutput(); // runs on the audio thread
    void closeOutput();
    void pollEvents();

    QThread thread_;
    SynthDevice* synth_ = nullptr;
    QAudioSink* sink_ = nullptr;
    QTimer poll_;
    QString status_;
};
