#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QThread>

#include "tabmodel.h"

class AudioSyncWorker;

class AudioSyncEngine : public QObject {
    Q_OBJECT

public:
    explicit AudioSyncEngine(QObject *parent = nullptr);
    ~AudioSyncEngine() override;

    void setDocument(const TabDocument &doc, int activeTrackIndex);
    void setActiveTrackIndex(int index);
    void setSpeedPercent(int percent);
    void setMetronomeEnabled(bool enabled);
    void setCountInBars(int bars);
    void setLoopState(bool enabled, int startMeasure, int endMeasure);
    void setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent);
    void setManualAudioOffset(bool enabled, int offsetMs);

    void play();
    void pause();
    void stop();
    void seekTo(int measureIndex, int beatIndex);
    void cancelDownload();

    bool isLoading() const { return m_loading; }
    QString statusMessage() const { return m_statusMessage; }
    int effectiveAudioOffsetMs() const { return m_effectiveAudioOffsetMs; }
    bool audioOffsetIsAuto() const { return m_audioOffsetIsAuto; }
    QString cacheFilePath() const;

signals:
    void playingChanged(bool playing);
    void playheadUpdated(int measureIndex, int beatIndex);
    void countInUpdated(bool active, int currentBeat, int totalBeats);
    void speedPercentUpdated(int percent);
    void audioOffsetChanged(int effectiveOffsetMs, bool isAuto);
    void audioCached(const QString &cacheKey);
    void loadingChanged(bool loading);
    void statusChanged(const QString &message);
    void playbackFinished();
    void errorOccurred(const QString &message);

private:
    enum class DownloadStage {
        Idle,
        Downloading,
        Decoding
    };

    void startDownloadAndDecode();
    void startDecodeProcess(const QString &inputPath, quint64 generation);
    void cleanupTempFiles();
    void terminateProcess();
    void setLoading(bool loading);
    void setStatus(const QString &message);
    QString computeCacheKey() const;
    QString audioCacheDir() const;
    QString legacyAudioCacheDir() const;
    QString ensureCachedFilePath();
    QString findDownloadedFile() const;

    QThread m_thread;
    AudioSyncWorker *m_worker = nullptr;

    TabDocument m_doc;
    QString m_loadedCachePath;
    bool m_loading = false;
    bool m_playWhenReady = false;
    QString m_statusMessage;
    int m_effectiveAudioOffsetMs = 0;
    bool m_audioOffsetIsAuto = true;

    DownloadStage m_stage = DownloadStage::Idle;
    quint64 m_downloadGeneration = 0;
    QProcess *m_process = nullptr;
    QString m_stderrTail;
    QString m_tempPrefix;
    QString m_tempBaseName;
    QString m_downloadedFile;
    QString m_tempWavPath;
    QString m_finalWavPath;
};
