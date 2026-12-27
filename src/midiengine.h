#pragma once

#include <QObject>
#include <QString>
#include <QThread>

#include "tabmodel.h"

class MidiWorker;

QString gmInstrumentName(int program, bool isDrums);

class MidiEngine : public QObject {
    Q_OBJECT

public:
    explicit MidiEngine(QObject *parent = nullptr);
    ~MidiEngine() override;

    void setDocument(const TabDocument &doc, int activeTrackIndex);
    void setActiveTrackIndex(int index);
    void setTrackMix(int trackIndex, double volume, bool muted, bool solo);
    void setSpeedPercent(int percent);
    void setTransposeSemitones(int semitones);
    void setMetronomeEnabled(bool enabled);
    void setCountInBars(int bars);
    void setLoopState(bool enabled, int startMeasure, int endMeasure);
    void setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent);

    void play();
    void pause();
    void stop();
    void seekTo(int measureIndex, int beatIndex);

signals:
    void playingChanged(bool playing);
    void playheadUpdated(int measureIndex, int beatIndex);
    void countInUpdated(bool active, int currentBeat, int totalBeats);
    void speedPercentUpdated(int percent);
    void playbackFinished();
    void errorOccurred(const QString &message);

private:
    QThread m_thread;
    MidiWorker *m_worker = nullptr;
};
