#include "audiosyncengine.h"

#include <rubberband/RubberBandStretcher.h>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QMediaDevices>
#include <QMetaObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace {

constexpr int kSampleRate = 44100;
constexpr int kChannels = 2;
constexpr int kRenderBlockFrames = 256;
constexpr int kMinFeedFrames = 512;
constexpr int kMaxFeedFrames = 4096;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kMaxStderrChars = 4096;

double beatDurationQn(const Beat &beat) {
    const int dur = beat.duration > 0 ? beat.duration : 4;
    double qn = 4.0 / static_cast<double>(dur);
    if (beat.dotted)
        qn *= 1.5;
    if (beat.tuplet == 3)
        qn *= (2.0 / 3.0);
    else if (beat.tuplet > 1)
        qn *= static_cast<double>(beat.tuplet - 1) / static_cast<double>(beat.tuplet);
    return qn;
}

quint16 readLe16(const char *p) {
    return static_cast<quint16>(static_cast<quint8>(p[0]))
        | (static_cast<quint16>(static_cast<quint8>(p[1])) << 8);
}

quint32 readLe32(const char *p) {
    return static_cast<quint32>(static_cast<quint8>(p[0]))
        | (static_cast<quint32>(static_cast<quint8>(p[1])) << 8)
        | (static_cast<quint32>(static_cast<quint8>(p[2])) << 16)
        | (static_cast<quint32>(static_cast<quint8>(p[3])) << 24);
}

QString sanitizeVideoId(const QString &videoId) {
    QString out;
    out.reserve(videoId.size());
    for (QChar ch : videoId) {
        if ((ch >= QLatin1Char('a') && ch <= QLatin1Char('z'))
            || (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z'))
            || (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))
            || ch == QLatin1Char('_')
            || ch == QLatin1Char('-')) {
            out.append(ch);
        }
    }
    return out;
}

QString extractLastErrorLine(const QString &stderrText) {
    const QStringList lines = stderrText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (int i = static_cast<int>(lines.size()) - 1; i >= 0; --i) {
        const QString line = lines[i].trimmed();
        if (!line.isEmpty())
            return line;
    }
    return {};
}

QString stripVersionSuffix(const QString &title) {
    static const QRegularExpression kVersionSuffix(
        QStringLiteral(R"(\s*\((?:ver(?:sion)?\.?\s*)?\d+\)\s*$)"),
        QRegularExpression::CaseInsensitiveOption);
    QString out = title.trimmed();
    out.remove(kVersionSuffix);
    return out.trimmed();
}

struct MeasureTimeline {
    int sourceMeasureIndex = 0;
    double startQn = 0.0;
    double endQn = 4.0;
    double linearStartSec = 0.0;
    double linearEndSec = 2.0;
    int tempo = 120;
    int timeSigNum = 4;
    int timeSigDen = 4;
};

struct TrackBeatSpan {
    int slotIndex = 0;
    int measureIndex = 0;
    int beatIndex = 0;
    double startQn = 0.0;
    double endQn = 0.0;
};

struct SyncAnchor {
    double qn = 0.0;
    double timeSec = 0.0;
};

struct ClickState {
    bool active = false;
    bool accent = false;
    int sampleIndex = 0;
    int totalSamples = 0;
};

}

class AudioSyncWorker : public QObject {
    Q_OBJECT

public:
    explicit AudioSyncWorker(QObject *parent = nullptr);
    ~AudioSyncWorker() override;

    qint64 renderFrames(float *interleavedOut, qint64 maxFrames);

public slots:
    void setDocument(const TabDocument &doc, int activeTrackIndex);
    void setActiveTrackIndex(int index);
    void setSpeedPercent(int percent);
    void setMetronomeEnabled(bool enabled);
    void setCountInBars(int bars);
    void setLoopState(bool enabled, int startMeasure, int endMeasure);
    void setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent);
    void setManualAudioOffset(bool enabled, int offsetMs);

    void loadAudioFile(const QString &filePath, bool autoPlay);
    void unloadAudio();
    void play();
    void pause();
    void stop();
    void seekTo(int measureIndex, int beatIndex);
    void shutdown();

signals:
    void playingChanged(bool playing);
    void playheadUpdated(int measureIndex, int beatIndex);
    void countInUpdated(bool active, int currentBeat, int totalBeats);
    void speedPercentUpdated(int percent);
    void audioOffsetUpdated(int effectiveOffsetMs, bool isAuto);
    void playbackFinished();
    void errorOccurred(const QString &message);

private:
    class AudioStreamDevice : public QIODevice {
    public:
        explicit AudioStreamDevice(AudioSyncWorker *worker, QObject *parent = nullptr)
            : QIODevice(parent), m_worker(worker) {}

        qint64 readData(char *data, qint64 maxlen) override {
            const qint64 bytesPerFrame = static_cast<qint64>(sizeof(float) * kChannels);
            const qint64 frames = maxlen / bytesPerFrame;
            if (frames <= 0)
                return 0;
            const qint64 written = m_worker->renderFrames(reinterpret_cast<float *>(data), frames);
            return written * bytesPerFrame;
        }

        qint64 writeData(const char *, qint64) override { return -1; }
        qint64 bytesAvailable() const override { return 32768 + QIODevice::bytesAvailable(); }
        bool isSequential() const override { return true; }

    private:
        AudioSyncWorker *m_worker = nullptr;
    };

    bool openWavFile(const QString &filePath, QString *errorOut);
    void closeWavFile();
    bool ensureStretcherReady();
    bool ensureAudioSinkStarted();
    void stopAudioSink();
    void rebuildTimeline();
    double effectiveOffsetSec() const;
    void emitAudioOffset();
    double detectLeadingSilenceSec(QFile &file, qint64 dataOffset, qint64 totalFrames) const;
    double linearQnToSec(double qn) const;
    double linearSecToQn(double sec) const;
    double qnToAudioSec(double qn) const;
    double audioSecToQn(double sec) const;
    int measureIndexAtQn(double qn) const;
    int firstSlotForMeasure(int measureIndex) const;
    int loopEndSlotForMeasure(int startSlot, int endMeasureIndex) const;
    void resetMetronomeForQn(double qn);
    void resetStreamPositionForSec(double sec);
    void emitPlayheadForQn(double qn, bool force = false);
    void triggerClick(bool accent);
    void mixClick(float *interleaved, int frameCount);
    void finishPlaybackOnEnd();
    bool feedStretcherUpTo(qint64 boundaryFrame);

    QAudioSink *m_audioSink = nullptr;
    AudioStreamDevice *m_streamDevice = nullptr;
    std::unique_ptr<RubberBand::RubberBandStretcher> m_stretcher;

    QFile m_wavFile;
    QString m_loadedPath;
    qint64 m_dataOffset = 0;
    qint64 m_totalFrames = 0;
    double m_audioDurationSec = 0.0;
    qint64 m_readFrame = 0;
    bool m_fedFinal = false;
    qint64 m_discardOutputFrames = 0;
    double m_detectedOnsetSec = 0.0;
    double m_firstTabNoteSec = 0.0;
    bool m_hasManualAudioOffset = false;
    int m_manualAudioOffsetMs = 0;

    TabDocument m_doc;
    int m_activeTrackIndex = 0;
    QVector<MeasureTimeline> m_measures;
    QVector<QVector<TrackBeatSpan>> m_trackBeats;
    QVector<SyncAnchor> m_syncAnchors;
    double m_totalQn = 0.0;
    double m_totalLinearSec = 0.0;

    bool m_playing = false;
    double m_audioPosSec = 0.0;
    double m_pendingSeekQn = 0.0;

    int m_speedPercent = 100;
    bool m_metronomeEnabled = false;
    int m_countInBars = 0;
    bool m_loopEnabled = false;
    int m_loopStartMeasure = -1;
    int m_loopEndMeasure = -1;
    bool m_gradualSpeedupEnabled = false;
    int m_gradualStartPercent = 50;
    int m_gradualStepPercent = 5;
    int m_gradualTargetPercent = 100;

    bool m_inCountIn = false;
    int m_countInTotalBeats = 0;
    int m_countInCurrentBeat = 0;
    double m_countInBeatQn = 1.0;
    double m_countInTempo = 120.0;
    int m_countInBeatsPerBar = 4;
    double m_countInElapsedQn = 0.0;
    int m_countInNextClickIndex = 0;

    double m_nextMetronomeQn = 0.0;
    double m_nextMetronomeAudioSec = 0.0;
    int m_nextMetronomeBeatInMeasure = 0;
    int m_nextMetronomeMeasure = 0;
    ClickState m_click;

    int m_lastEmittedMeasure = -1;
    int m_lastEmittedBeat = -1;
    int m_samplesSincePlayheadEmit = 0;

    QVector<float> m_interleavedIn;
    QVector<float> m_inLeft;
    QVector<float> m_inRight;
    QVector<float> m_outLeft;
    QVector<float> m_outRight;
};

AudioSyncWorker::AudioSyncWorker(QObject *parent)
    : QObject(parent)
    , m_interleavedIn(kMaxFeedFrames * kChannels, 0.0f)
    , m_inLeft(kMaxFeedFrames, 0.0f)
    , m_inRight(kMaxFeedFrames, 0.0f)
    , m_outLeft(kMaxFeedFrames, 0.0f)
    , m_outRight(kMaxFeedFrames, 0.0f) {}

AudioSyncWorker::~AudioSyncWorker() {
    shutdown();
}

void AudioSyncWorker::shutdown() {
    m_playing = false;
    stopAudioSink();
    m_stretcher.reset();
    closeWavFile();
}

bool AudioSyncWorker::openWavFile(const QString &filePath, QString *errorOut) {
    closeWavFile();

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not open decoded audio file.");
        return false;
    }

    char riffHeader[12];
    if (file.read(riffHeader, sizeof(riffHeader)) != sizeof(riffHeader)
        || std::memcmp(riffHeader, "RIFF", 4) != 0
        || std::memcmp(riffHeader + 8, "WAVE", 4) != 0) {
        if (errorOut)
            *errorOut = QStringLiteral("Cached audio file is not a valid WAV file.");
        return false;
    }

    bool hasFmt = false;
    bool hasData = false;
    quint16 audioFormat = 0;
    quint16 numChannels = 0;
    quint32 sampleRate = 0;
    quint16 bitsPerSample = 0;
    qint64 dataOffset = 0;
    qint64 dataSize = 0;

    while (!file.atEnd()) {
        char chunkHeader[8];
        if (file.read(chunkHeader, sizeof(chunkHeader)) != sizeof(chunkHeader))
            break;
        const quint32 chunkSize = readLe32(chunkHeader + 4);
        const qint64 chunkDataPos = file.pos();

        if (std::memcmp(chunkHeader, "fmt ", 4) == 0 && chunkSize >= 16) {
            QByteArray fmt = file.read(qMin<qint64>(chunkSize, 40));
            if (fmt.size() >= 16) {
                audioFormat = readLe16(fmt.constData());
                numChannels = readLe16(fmt.constData() + 2);
                sampleRate = readLe32(fmt.constData() + 4);
                bitsPerSample = readLe16(fmt.constData() + 14);
                if (audioFormat == 0xFFFE && fmt.size() >= 40) {
                    const quint16 subFormat = readLe16(fmt.constData() + 24);
                    audioFormat = subFormat;
                }
                hasFmt = true;
            }
        } else if (std::memcmp(chunkHeader, "data", 4) == 0) {
            dataOffset = chunkDataPos;
            dataSize = static_cast<qint64>(chunkSize);
            hasData = true;
        }

        const qint64 nextPos = chunkDataPos + static_cast<qint64>(chunkSize) + (chunkSize & 1u);
        if (nextPos > file.size())
            break;
        file.seek(nextPos);
        if (hasFmt && hasData)
            break;
    }

    if (!hasFmt || !hasData) {
        if (errorOut)
            *errorOut = QStringLiteral("Cached audio file is missing format or audio data.");
        return false;
    }

    if (audioFormat != 3 || bitsPerSample != 32 || numChannels != kChannels || sampleRate != kSampleRate) {
        if (errorOut)
            *errorOut = QStringLiteral("Cached audio format mismatch (expected 44.1kHz stereo float PCM).");
        return false;
    }

    const qint64 bytesPerFrame = static_cast<qint64>(sizeof(float) * kChannels);
    const qint64 availableBytes = qMin<qint64>(dataSize, file.size() - dataOffset);
    const qint64 totalFrames = availableBytes / bytesPerFrame;
    if (totalFrames <= 0) {
        if (errorOut)
            *errorOut = QStringLiteral("Cached audio file is empty.");
        return false;
    }

    m_detectedOnsetSec = detectLeadingSilenceSec(file, dataOffset, totalFrames);

    file.close();
    m_wavFile.setFileName(filePath);
    if (!m_wavFile.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not reopen decoded audio file for streaming.");
        return false;
    }

    m_loadedPath = filePath;
    m_dataOffset = dataOffset;
    m_totalFrames = totalFrames;
    m_audioDurationSec = static_cast<double>(totalFrames) / static_cast<double>(kSampleRate);
    m_readFrame = 0;
    m_fedFinal = false;
    return true;
}

void AudioSyncWorker::closeWavFile() {
    if (m_wavFile.isOpen())
        m_wavFile.close();
    m_loadedPath.clear();
    m_dataOffset = 0;
    m_totalFrames = 0;
    m_audioDurationSec = 0.0;
    m_readFrame = 0;
    m_fedFinal = false;
    m_discardOutputFrames = 0;
    m_detectedOnsetSec = 0.0;
}

bool AudioSyncWorker::ensureStretcherReady() {
    if (!m_stretcher) {
        m_stretcher = std::make_unique<RubberBand::RubberBandStretcher>(
            kSampleRate,
            kChannels,
            RubberBand::RubberBandStretcher::OptionProcessRealTime
                | RubberBand::RubberBandStretcher::OptionChannelsTogether
                | RubberBand::RubberBandStretcher::OptionEngineFaster);
    }
    m_stretcher->setPitchScale(1.0);
    m_stretcher->setTimeRatio(100.0 / static_cast<double>(m_speedPercent));
    return true;
}

bool AudioSyncWorker::ensureAudioSinkStarted() {
    if (m_audioSink && m_audioSink->state() == QAudio::ActiveState)
        return true;

    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.isNull()) {
        emit errorOccurred(QStringLiteral("No audio output device available."));
        return false;
    }

    QAudioFormat format;
    format.setSampleRate(kSampleRate);
    format.setChannelCount(kChannels);
    format.setSampleFormat(QAudioFormat::Float);

    if (!device.isFormatSupported(format)) {
        emit errorOccurred(QStringLiteral("Audio output device does not support 44.1kHz stereo float audio."));
        return false;
    }

    stopAudioSink();

    m_streamDevice = new AudioStreamDevice(this, this);
    m_streamDevice->open(QIODevice::ReadOnly);

    m_audioSink = new QAudioSink(device, format, this);
    m_audioSink->setBufferSize(kSampleRate * kChannels * static_cast<int>(sizeof(float)) / 20);
    m_audioSink->start(m_streamDevice);

    if (m_audioSink->error() != QAudio::NoError) {
        emit errorOccurred(QStringLiteral("Failed to start audio output stream."));
        stopAudioSink();
        return false;
    }

    return true;
}

void AudioSyncWorker::stopAudioSink() {
    if (m_audioSink) {
        m_audioSink->stop();
        delete m_audioSink;
        m_audioSink = nullptr;
    }
    if (m_streamDevice) {
        m_streamDevice->close();
        delete m_streamDevice;
        m_streamDevice = nullptr;
    }
}

void AudioSyncWorker::setDocument(const TabDocument &doc, int activeTrackIndex) {
    const bool wasPlaying = m_playing;
    m_playing = false;
    m_inCountIn = false;
    stopAudioSink();
    closeWavFile();
    if (m_stretcher)
        m_stretcher->reset();

    m_doc = doc;
    m_activeTrackIndex = activeTrackIndex;
    m_hasManualAudioOffset = doc.hasAudioOffset;
    m_manualAudioOffsetMs = qBound(-15000, doc.audioOffsetMs, 15000);
    m_pendingSeekQn = 0.0;
    m_audioPosSec = 0.0;
    m_lastEmittedMeasure = -1;
    m_lastEmittedBeat = -1;
    m_click = ClickState{};

    rebuildTimeline();
    emitAudioOffset();
    resetMetronomeForQn(0.0);

    if (wasPlaying)
        emit playingChanged(false);
    emit countInUpdated(false, 0, 0);
}

void AudioSyncWorker::setActiveTrackIndex(int index) {
    m_activeTrackIndex = index;
    emitPlayheadForQn(audioSecToQn(m_audioPosSec), true);
}

void AudioSyncWorker::setSpeedPercent(int percent) {
    m_speedPercent = qBound(25, percent, 200);
    if (m_stretcher)
        m_stretcher->setTimeRatio(100.0 / static_cast<double>(m_speedPercent));
}

void AudioSyncWorker::setMetronomeEnabled(bool enabled) {
    m_metronomeEnabled = enabled;
}

void AudioSyncWorker::setCountInBars(int bars) {
    m_countInBars = (bars == 1 || bars == 2) ? bars : 0;
}

void AudioSyncWorker::setLoopState(bool enabled, int startMeasure, int endMeasure) {
    m_loopEnabled = enabled;
    m_loopStartMeasure = startMeasure;
    m_loopEndMeasure = endMeasure;
}

void AudioSyncWorker::setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent) {
    m_gradualSpeedupEnabled = enabled;
    m_gradualStartPercent = qBound(25, startPercent, 200);
    m_gradualStepPercent = qBound(1, stepPercent, 50);
    m_gradualTargetPercent = qBound(m_gradualStartPercent, targetPercent, 200);
}

void AudioSyncWorker::setManualAudioOffset(bool enabled, int offsetMs) {
    const double curQn = audioSecToQn(m_audioPosSec);
    m_hasManualAudioOffset = enabled;
    m_manualAudioOffsetMs = qBound(-15000, offsetMs, 15000);
    emitAudioOffset();
    if (m_wavFile.isOpen()) {
        resetStreamPositionForSec(qBound(0.0, qnToAudioSec(curQn), m_audioDurationSec));
        resetMetronomeForQn(curQn);
    }
}

void AudioSyncWorker::loadAudioFile(const QString &filePath, bool autoPlay) {
    if (m_loadedPath != filePath || !m_wavFile.isOpen()) {
        QString err;
        if (!openWavFile(filePath, &err)) {
            emit errorOccurred(err);
            emit playingChanged(false);
            return;
        }
        emitAudioOffset();
        const double targetSec = qBound(0.0, qnToAudioSec(m_pendingSeekQn), m_audioDurationSec);
        resetStreamPositionForSec(targetSec);
        resetMetronomeForQn(audioSecToQn(m_audioPosSec));
    }

    if (autoPlay)
        play();
}

void AudioSyncWorker::unloadAudio() {
    const bool wasPlaying = m_playing;
    m_playing = false;
    m_inCountIn = false;
    stopAudioSink();
    closeWavFile();
    if (m_stretcher)
        m_stretcher->reset();
    emit countInUpdated(false, 0, 0);
    if (wasPlaying)
        emit playingChanged(false);
}

void AudioSyncWorker::play() {
    if (m_playing || m_measures.isEmpty() || !m_wavFile.isOpen())
        return;

    if (!ensureStretcherReady()) {
        emit playingChanged(false);
        return;
    }

    const int loopStartSlot = (m_loopEnabled && m_loopStartMeasure >= 0 && m_loopEndMeasure >= m_loopStartMeasure)
        ? firstSlotForMeasure(m_loopStartMeasure)
        : -1;
    const int loopEndSlot = loopStartSlot >= 0
        ? loopEndSlotForMeasure(loopStartSlot, m_loopEndMeasure)
        : -1;
    if (loopStartSlot >= 0 && loopEndSlot >= loopStartSlot) {
        const double loopStartSec = qBound(0.0, qnToAudioSec(m_measures[loopStartSlot].startQn), m_audioDurationSec);
        const double loopEndSec = qBound(loopStartSec, qnToAudioSec(m_measures[loopEndSlot].endQn), m_audioDurationSec);
        if (m_audioPosSec < loopStartSec || m_audioPosSec >= loopEndSec) {
            resetStreamPositionForSec(loopStartSec);
            resetMetronomeForQn(m_measures[loopStartSlot].startQn);
        }
    } else if (m_audioPosSec >= m_audioDurationSec - 1e-3) {
        const double startSec = qBound(0.0, qnToAudioSec(0.0), m_audioDurationSec);
        resetStreamPositionForSec(startSec);
        resetMetronomeForQn(0.0);
    }

    if (m_countInBars > 0) {
        const int startMeasure = measureIndexAtQn(audioSecToQn(m_audioPosSec));
        const MeasureTimeline &mt = m_measures[startMeasure];
        m_inCountIn = true;
        m_countInBeatsPerBar = qMax(1, mt.timeSigNum);
        m_countInTotalBeats = m_countInBars * m_countInBeatsPerBar;
        m_countInCurrentBeat = 0;
        m_countInBeatQn = 4.0 / static_cast<double>(qMax(1, mt.timeSigDen));
        m_countInTempo = static_cast<double>(qMax(20, mt.tempo));
        m_countInElapsedQn = 0.0;
        m_countInNextClickIndex = 0;
        emit countInUpdated(true, 1, m_countInTotalBeats);
    } else {
        m_inCountIn = false;
        emit countInUpdated(false, 0, 0);
    }

    m_playing = true;
    if (!ensureAudioSinkStarted()) {
        m_playing = false;
        m_inCountIn = false;
        emit countInUpdated(false, 0, 0);
        emit playingChanged(false);
        return;
    }

    emit playingChanged(true);
    emitPlayheadForQn(audioSecToQn(m_audioPosSec), true);
}

void AudioSyncWorker::pause() {
    if (!m_playing)
        return;
    m_playing = false;
    m_inCountIn = false;
    stopAudioSink();
    emit countInUpdated(false, 0, 0);
    emit playingChanged(false);
}

void AudioSyncWorker::stop() {
    const bool wasPlaying = m_playing;
    m_playing = false;
    m_inCountIn = false;
    stopAudioSink();

    const int loopStartSlot = m_loopEnabled ? firstSlotForMeasure(m_loopStartMeasure) : -1;
    const int targetSlot = loopStartSlot >= 0 ? loopStartSlot : 0;
    const double targetQn = m_measures.isEmpty() ? 0.0 : m_measures[targetSlot].startQn;
    m_pendingSeekQn = targetQn;

    if (m_wavFile.isOpen())
        resetStreamPositionForSec(qBound(0.0, qnToAudioSec(targetQn), m_audioDurationSec));
    else
        m_audioPosSec = qnToAudioSec(targetQn);
    resetMetronomeForQn(targetQn);

    emit countInUpdated(false, 0, 0);
    if (wasPlaying)
        emit playingChanged(false);
    emitPlayheadForQn(targetQn, true);
}

void AudioSyncWorker::seekTo(int measureIndex, int beatIndex) {
    if (m_measures.isEmpty())
        return;

    const int targetSlot = firstSlotForMeasure(measureIndex);
    if (targetSlot < 0)
        return;

    const int targetMeasure = m_measures[targetSlot].sourceMeasureIndex;
    double targetQn = m_measures[targetSlot].startQn;

    if (m_activeTrackIndex >= 0 && m_activeTrackIndex < m_trackBeats.size()) {
        const QVector<TrackBeatSpan> &spans = m_trackBeats[m_activeTrackIndex];
        for (const TrackBeatSpan &span : spans) {
            if (span.slotIndex == targetSlot && span.measureIndex == targetMeasure && span.beatIndex == beatIndex) {
                targetQn = span.startQn;
                break;
            }
        }
    }

    m_pendingSeekQn = targetQn;
    m_inCountIn = false;
    if (m_wavFile.isOpen())
        resetStreamPositionForSec(qBound(0.0, qnToAudioSec(targetQn), m_audioDurationSec));
    else
        m_audioPosSec = qnToAudioSec(targetQn);
    resetMetronomeForQn(targetQn);
    emit countInUpdated(false, 0, 0);
    emitPlayheadForQn(targetQn, true);
}

void AudioSyncWorker::rebuildTimeline() {
    m_measures.clear();
    m_trackBeats.clear();
    m_syncAnchors.clear();
    m_totalQn = 0.0;
    m_totalLinearSec = 0.0;

    int maxMeasures = 0;
    for (const Track &t : m_doc.tracks)
        maxMeasures = qMax(maxMeasures, static_cast<int>(t.measures.size()));

    const QVector<int> order = buildPlaybackMeasureOrder(m_doc);
    if (maxMeasures == 0 || order.isEmpty())
        return;

    m_measures.resize(order.size());
    int lastTempo = 120;
    int lastNum = 4;
    int lastDen = 4;
    double cursorQn = 0.0;
    double cursorSec = 0.0;

    for (int slotIdx = 0; slotIdx < order.size(); ++slotIdx) {
        const int srcMeasure = order[slotIdx];
        int tempo = lastTempo;
        int num = lastNum;
        int den = lastDen;
        for (const Track &t : m_doc.tracks) {
            if (srcMeasure < t.measures.size()) {
                const Measure &meas = t.measures[srcMeasure];
                if (meas.tempo > 0)
                    tempo = meas.tempo;
                if (meas.timeSigNum > 0)
                    num = meas.timeSigNum;
                if (meas.timeSigDen > 0)
                    den = meas.timeSigDen;
                break;
            }
        }
        lastTempo = tempo;
        lastNum = num;
        lastDen = den;

        const double measureLenQn = static_cast<double>(num) * (4.0 / static_cast<double>(den));
        const double measureDurSec = measureLenQn * (60.0 / static_cast<double>(qMax(20, tempo)));
        m_measures[slotIdx] = MeasureTimeline{srcMeasure, cursorQn, cursorQn + measureLenQn, cursorSec, cursorSec + measureDurSec, tempo, num, den};
        cursorQn += measureLenQn;
        cursorSec += measureDurSec;
    }
    m_totalQn = cursorQn;
    m_totalLinearSec = cursorSec;

    m_trackBeats.resize(m_doc.tracks.size());
    for (int ti = 0; ti < m_doc.tracks.size(); ++ti) {
        const Track &track = m_doc.tracks[ti];
        for (int slotIdx = 0; slotIdx < m_measures.size(); ++slotIdx) {
            const MeasureTimeline &mt = m_measures[slotIdx];
            const int mi = mt.sourceMeasureIndex;
            if (mi < 0 || mi >= track.measures.size())
                continue;
            const Measure &meas = track.measures[mi];
            double beatOffset = 0.0;
            for (int bi = 0; bi < meas.beats.size(); ++bi) {
                const double durQn = beatDurationQn(meas.beats[bi]);
                const double beatStart = mt.startQn + beatOffset;
                const double beatEnd = qMin(mt.endQn, beatStart + durQn);
                beatOffset += durQn;
                m_trackBeats[ti].append(TrackBeatSpan{slotIdx, mi, bi, beatStart, beatEnd});
            }
        }
    }

    QVector<SyncPoint> sorted = m_doc.syncPoints;
    std::stable_sort(sorted.begin(), sorted.end(), [](const SyncPoint &a, const SyncPoint &b) {
        if (a.measureIndex != b.measureIndex)
            return a.measureIndex < b.measureIndex;
        return a.timeSec < b.timeSec;
    });

    for (const SyncPoint &sp : sorted) {
        if (sp.timeSec < 0.0 || !std::isfinite(sp.timeSec))
            continue;
        if (sp.measureIndex < 0 || sp.measureIndex > maxMeasures)
            continue;
        const int anchorSlot = sp.measureIndex < maxMeasures ? firstSlotForMeasure(sp.measureIndex) : -1;
        const double anchorQn = (sp.measureIndex == maxMeasures || anchorSlot < 0)
            ? m_totalQn
            : m_measures[anchorSlot].startQn;

        if (!m_syncAnchors.isEmpty()) {
            SyncAnchor &prev = m_syncAnchors.last();
            if (std::abs(anchorQn - prev.qn) < 1e-6) {
                prev.timeSec = sp.timeSec;
                continue;
            }
            if (sp.timeSec <= prev.timeSec)
                continue;
        }
        m_syncAnchors.append(SyncAnchor{anchorQn, sp.timeSec});
    }

    double firstNoteQn = -1.0;
    for (int ti = 0; ti < m_trackBeats.size(); ++ti) {
        const Track &track = m_doc.tracks[ti];
        for (const TrackBeatSpan &span : m_trackBeats[ti]) {
            if (span.measureIndex >= track.measures.size())
                continue;
            const Measure &meas = track.measures[span.measureIndex];
            if (span.beatIndex >= meas.beats.size())
                continue;
            const Beat &beat = meas.beats[span.beatIndex];
            if (!beat.rest && !beat.notes.isEmpty()) {
                if (firstNoteQn < 0.0 || span.startQn < firstNoteQn)
                    firstNoteQn = span.startQn;
                break;
            }
        }
    }
    m_firstTabNoteSec = firstNoteQn > 0.0 ? linearQnToSec(firstNoteQn) : 0.0;
}

double AudioSyncWorker::effectiveOffsetSec() const {
    if (m_hasManualAudioOffset)
        return static_cast<double>(m_manualAudioOffsetMs) / 1000.0;
    if (m_syncAnchors.isEmpty())
        return qMax(0.0, m_detectedOnsetSec - m_firstTabNoteSec);
    return 0.0;
}

void AudioSyncWorker::emitAudioOffset() {
    const int offsetMs = static_cast<int>(std::llround(effectiveOffsetSec() * 1000.0));
    emit audioOffsetUpdated(offsetMs, !m_hasManualAudioOffset);
}

double AudioSyncWorker::detectLeadingSilenceSec(QFile &file, qint64 dataOffset, qint64 totalFrames) const {
    constexpr qint64 kHopFrames = 441;
    constexpr qint64 kMaxScanFrames = kSampleRate * 30;
    constexpr float kRmsThreshold = 0.020f;
    constexpr float kPeakThreshold = 0.035f;

    const qint64 scanLimit = qMin<qint64>(totalFrames, kMaxScanFrames);
    const qint64 maxHops = scanLimit / kHopFrames;
    if (maxHops <= 0)
        return 0.0;

    QVector<float> buf(kHopFrames * kChannels, 0.0f);
    if (!file.seek(dataOffset))
        return 0.0;

    int consecutiveActive = 0;
    qint64 firstActiveHop = -1;
    const qint64 hopBytes = kHopFrames * static_cast<qint64>(sizeof(float) * kChannels);

    for (qint64 hop = 0; hop < maxHops; ++hop) {
        if (file.read(reinterpret_cast<char *>(buf.data()), hopBytes) != hopBytes)
            break;

        double sumSq = 0.0;
        float peak = 0.0f;
        for (qint64 i = 0; i < kHopFrames * kChannels; ++i) {
            const float s = buf[i];
            sumSq += static_cast<double>(s) * static_cast<double>(s);
            const float absS = std::abs(s);
            if (absS > peak)
                peak = absS;
        }
        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(kHopFrames * kChannels)));

        if (rms > kRmsThreshold || peak > kPeakThreshold) {
            if (consecutiveActive == 0)
                firstActiveHop = hop;
            ++consecutiveActive;
            if (consecutiveActive >= 2)
                return qMax(0.0, static_cast<double>(firstActiveHop - 1) * 0.010);
        } else {
            consecutiveActive = 0;
            firstActiveHop = -1;
        }
    }
    return 0.0;
}

double AudioSyncWorker::linearQnToSec(double qn) const {
    if (m_measures.isEmpty())
        return 0.0;
    if (qn <= 0.0)
        return 0.0;
    if (qn >= m_totalQn) {
        const MeasureTimeline &last = m_measures.last();
        return m_totalLinearSec + (qn - m_totalQn) * (60.0 / static_cast<double>(qMax(20, last.tempo)));
    }
    const int mi = measureIndexAtQn(qn);
    const MeasureTimeline &mt = m_measures[mi];
    const double spanQn = qMax(1e-6, mt.endQn - mt.startQn);
    const double frac = qBound(0.0, (qn - mt.startQn) / spanQn, 1.0);
    return mt.linearStartSec + frac * (mt.linearEndSec - mt.linearStartSec);
}

double AudioSyncWorker::linearSecToQn(double sec) const {
    if (m_measures.isEmpty() || sec <= 0.0)
        return 0.0;
    if (sec >= m_totalLinearSec)
        return m_totalQn;
    auto it = std::upper_bound(
        m_measures.begin(),
        m_measures.end(),
        sec,
        [](double target, const MeasureTimeline &mt) { return target < mt.linearEndSec; });
    if (it == m_measures.end())
        return m_totalQn;
    const double spanSec = qMax(1e-6, it->linearEndSec - it->linearStartSec);
    const double frac = qBound(0.0, (sec - it->linearStartSec) / spanSec, 1.0);
    return it->startQn + frac * (it->endQn - it->startQn);
}

double AudioSyncWorker::qnToAudioSec(double qn) const {
    const double offset = effectiveOffsetSec();
    if (m_syncAnchors.isEmpty())
        return qMax(0.0, linearQnToSec(qn) + offset);

    const SyncAnchor &first = m_syncAnchors.first();
    if (qn <= first.qn) {
        const double deltaLin = linearQnToSec(first.qn) - linearQnToSec(qn);
        return qMax(0.0, first.timeSec - deltaLin + offset);
    }

    const SyncAnchor &last = m_syncAnchors.last();
    if (qn >= last.qn) {
        const double deltaLin = linearQnToSec(qn) - linearQnToSec(last.qn);
        return qMax(0.0, last.timeSec + deltaLin + offset);
    }

    auto it = std::upper_bound(
        m_syncAnchors.begin(),
        m_syncAnchors.end(),
        qn,
        [](double target, const SyncAnchor &a) { return target < a.qn; });
    const SyncAnchor &b = *it;
    const SyncAnchor &a = *(it - 1);
    const double spanQn = qMax(1e-6, b.qn - a.qn);
    const double frac = qBound(0.0, (qn - a.qn) / spanQn, 1.0);
    return qMax(0.0, a.timeSec + frac * (b.timeSec - a.timeSec) + offset);
}

double AudioSyncWorker::audioSecToQn(double sec) const {
    const double adjSec = sec - effectiveOffsetSec();
    if (m_syncAnchors.isEmpty())
        return linearSecToQn(adjSec);

    const SyncAnchor &first = m_syncAnchors.first();
    if (adjSec <= first.timeSec) {
        if (first.qn <= 1e-6)
            return 0.0;
        const double linAtFirst = linearQnToSec(first.qn);
        const double deltaSec = first.timeSec - adjSec;
        return linearSecToQn(qMax(0.0, linAtFirst - deltaSec));
    }

    const SyncAnchor &last = m_syncAnchors.last();
    if (adjSec >= last.timeSec) {
        const double linAtLast = linearQnToSec(last.qn);
        return linearSecToQn(linAtLast + (adjSec - last.timeSec));
    }

    auto it = std::upper_bound(
        m_syncAnchors.begin(),
        m_syncAnchors.end(),
        adjSec,
        [](double target, const SyncAnchor &a) { return target < a.timeSec; });
    const SyncAnchor &b = *it;
    const SyncAnchor &a = *(it - 1);
    const double spanSec = qMax(1e-6, b.timeSec - a.timeSec);
    const double frac = qBound(0.0, (adjSec - a.timeSec) / spanSec, 1.0);
    return a.qn + frac * (b.qn - a.qn);
}

int AudioSyncWorker::measureIndexAtQn(double qn) const {
    if (m_measures.isEmpty())
        return 0;
    auto it = std::upper_bound(
        m_measures.begin(),
        m_measures.end(),
        qn,
        [](double target, const MeasureTimeline &mt) { return target < mt.endQn; });
    if (it == m_measures.end())
        return static_cast<int>(m_measures.size()) - 1;
    return static_cast<int>(std::distance(m_measures.begin(), it));
}

int AudioSyncWorker::firstSlotForMeasure(int measureIndex) const {
    if (m_measures.isEmpty())
        return -1;
    const int clamped = qMax(0, measureIndex);
    for (int i = 0; i < m_measures.size(); ++i) {
        if (m_measures[i].sourceMeasureIndex == clamped)
            return i;
    }
    return static_cast<int>(m_measures.size()) - 1;
}

int AudioSyncWorker::loopEndSlotForMeasure(int startSlot, int endMeasureIndex) const {
    if (m_measures.isEmpty() || startSlot < 0 || startSlot >= m_measures.size())
        return -1;
    for (int i = startSlot; i < m_measures.size(); ++i) {
        if (m_measures[i].sourceMeasureIndex == endMeasureIndex)
            return i;
    }
    return firstSlotForMeasure(endMeasureIndex);
}

void AudioSyncWorker::resetMetronomeForQn(double qn) {
    if (m_measures.isEmpty())
        return;

    const int mi = measureIndexAtQn(qn);
    const MeasureTimeline &mt = m_measures[mi];
    const double beatStep = 4.0 / static_cast<double>(qMax(1, mt.timeSigDen));
    const double rel = qMax(0.0, qn - mt.startQn);
    const int beatIdx = static_cast<int>(std::ceil((rel - 1e-6) / beatStep));
    if (beatIdx >= mt.timeSigNum) {
        m_nextMetronomeMeasure = mi + 1;
        m_nextMetronomeBeatInMeasure = 0;
        m_nextMetronomeQn = (m_nextMetronomeMeasure < m_measures.size())
            ? m_measures[m_nextMetronomeMeasure].startQn
            : m_totalQn + 1.0;
    } else {
        m_nextMetronomeMeasure = mi;
        m_nextMetronomeBeatInMeasure = beatIdx;
        m_nextMetronomeQn = mt.startQn + beatIdx * beatStep;
    }
    m_nextMetronomeAudioSec = qnToAudioSec(m_nextMetronomeQn);
}

void AudioSyncWorker::resetStreamPositionForSec(double sec) {
    m_audioPosSec = qBound(0.0, sec, m_audioDurationSec);
    m_readFrame = qBound<qint64>(0, std::llround(m_audioPosSec * static_cast<double>(kSampleRate)), m_totalFrames);
    m_fedFinal = false;
    m_discardOutputFrames = 0;
    if (m_stretcher) {
        m_stretcher->reset();
        m_stretcher->setPitchScale(1.0);
        m_stretcher->setTimeRatio(100.0 / static_cast<double>(m_speedPercent));
        qint64 padRemaining = static_cast<qint64>(m_stretcher->getPreferredStartPad());
        if (padRemaining > 0) {
            std::fill_n(m_inLeft.data(), kMaxFeedFrames, 0.0f);
            std::fill_n(m_inRight.data(), kMaxFeedFrames, 0.0f);
            const float *inPtrs[2] = {m_inLeft.data(), m_inRight.data()};
            while (padRemaining > 0) {
                const qint64 chunk = qMin<qint64>(padRemaining, kMaxFeedFrames);
                m_stretcher->process(inPtrs, static_cast<size_t>(chunk), false);
                padRemaining -= chunk;
            }
        }
        m_discardOutputFrames = static_cast<qint64>(m_stretcher->getStartDelay());
    }
}

void AudioSyncWorker::emitPlayheadForQn(double qn, bool force) {
    if (m_measures.isEmpty())
        return;

    const int slotIdx = measureIndexAtQn(qn);
    const int mi = m_measures[slotIdx].sourceMeasureIndex;
    int bi = 0;

    if (m_activeTrackIndex >= 0 && m_activeTrackIndex < m_trackBeats.size()) {
        const QVector<TrackBeatSpan> &spans = m_trackBeats[m_activeTrackIndex];
        auto it = std::upper_bound(
            spans.begin(),
            spans.end(),
            qn,
            [](double target, const TrackBeatSpan &s) { return target < s.startQn; });
        if (it != spans.begin()) {
            --it;
            if (it->slotIndex == slotIdx)
                bi = it->beatIndex;
        }
    }

    if (force || mi != m_lastEmittedMeasure || bi != m_lastEmittedBeat) {
        m_lastEmittedMeasure = mi;
        m_lastEmittedBeat = bi;
        emit playheadUpdated(mi, bi);
    }
}

void AudioSyncWorker::triggerClick(bool accent) {
    m_click.active = true;
    m_click.accent = accent;
    m_click.sampleIndex = 0;
    m_click.totalSamples = accent ? (kSampleRate * 28 / 1000) : (kSampleRate * 20 / 1000);
}

void AudioSyncWorker::mixClick(float *interleaved, int frameCount) {
    if (!m_click.active)
        return;

    const double freq = m_click.accent ? 1320.0 : 880.0;
    const double gain = m_click.accent ? 0.34 : 0.22;
    const double decayRate = m_click.accent ? 140.0 : 180.0;

    for (int i = 0; i < frameCount && m_click.active; ++i) {
        const double t = static_cast<double>(m_click.sampleIndex) / static_cast<double>(kSampleRate);
        const double env = std::exp(-t * decayRate);
        const float sample = static_cast<float>(std::sin(kTwoPi * freq * t) * env * gain);
        interleaved[i * 2] = qBound(-1.0f, interleaved[i * 2] + sample, 1.0f);
        interleaved[i * 2 + 1] = qBound(-1.0f, interleaved[i * 2 + 1] + sample, 1.0f);
        ++m_click.sampleIndex;
        if (m_click.sampleIndex >= m_click.totalSamples)
            m_click.active = false;
    }
}

void AudioSyncWorker::finishPlaybackOnEnd() {
    m_playing = false;
    const double startSec = qBound(0.0, qnToAudioSec(0.0), m_audioDurationSec);
    resetStreamPositionForSec(startSec);
    resetMetronomeForQn(0.0);
    QMetaObject::invokeMethod(this, [this]() {
        stopAudioSink();
        emit playingChanged(false);
        emit playbackFinished();
    }, Qt::QueuedConnection);
}

bool AudioSyncWorker::feedStretcherUpTo(qint64 boundaryFrame) {
    if (!m_stretcher || m_fedFinal || !m_wavFile.isOpen())
        return false;

    const size_t req = m_stretcher->getSamplesRequired();
    const qint64 feedFrames = qBound(
        static_cast<qint64>(kMinFeedFrames),
        static_cast<qint64>(req),
        static_cast<qint64>(kMaxFeedFrames));
    const qint64 remaining = boundaryFrame - m_readFrame;

    if (remaining <= 0) {
        std::fill_n(m_inLeft.data(), kRenderBlockFrames, 0.0f);
        std::fill_n(m_inRight.data(), kRenderBlockFrames, 0.0f);
        const float *inPtrs[2] = {m_inLeft.data(), m_inRight.data()};
        m_stretcher->process(inPtrs, kRenderBlockFrames, true);
        m_fedFinal = true;
        return true;
    }

    const qint64 toRead = qMin<qint64>(feedFrames, remaining);
    const qint64 byteOffset = m_dataOffset + m_readFrame * static_cast<qint64>(sizeof(float) * kChannels);
    if (!m_wavFile.seek(byteOffset)) {
        m_fedFinal = true;
        return false;
    }

    const qint64 bytesRequested = toRead * static_cast<qint64>(sizeof(float) * kChannels);
    const qint64 bytesRead = m_wavFile.read(reinterpret_cast<char *>(m_interleavedIn.data()), bytesRequested);
    const qint64 framesRead = bytesRead / static_cast<qint64>(sizeof(float) * kChannels);

    if (framesRead <= 0) {
        std::fill_n(m_inLeft.data(), kRenderBlockFrames, 0.0f);
        std::fill_n(m_inRight.data(), kRenderBlockFrames, 0.0f);
        const float *inPtrs[2] = {m_inLeft.data(), m_inRight.data()};
        m_stretcher->process(inPtrs, kRenderBlockFrames, true);
        m_fedFinal = true;
        return true;
    }

    for (qint64 i = 0; i < framesRead; ++i) {
        m_inLeft[i] = m_interleavedIn[i * 2];
        m_inRight[i] = m_interleavedIn[i * 2 + 1];
    }

    m_readFrame += framesRead;
    const bool isFinal = (m_readFrame >= boundaryFrame);
    const float *inPtrs[2] = {m_inLeft.data(), m_inRight.data()};
    m_stretcher->process(inPtrs, static_cast<size_t>(framesRead), isFinal);
    if (isFinal)
        m_fedFinal = true;
    return true;
}

qint64 AudioSyncWorker::renderFrames(float *interleavedOut, qint64 maxFrames) {
    if (!m_playing || m_measures.isEmpty() || !m_wavFile.isOpen() || !m_stretcher) {
        std::memset(interleavedOut, 0, static_cast<size_t>(maxFrames * kChannels) * sizeof(float));
        return maxFrames;
    }

    qint64 framesDone = 0;
    int guardIterations = 0;
    constexpr int kMaxGuardIterations = 64;

    while (framesDone < maxFrames && guardIterations++ < kMaxGuardIterations) {
        const qint64 framesNeeded = maxFrames - framesDone;
        float *outPtr = interleavedOut + framesDone * kChannels;

        if (!m_playing) {
            std::memset(outPtr, 0, static_cast<size_t>(framesNeeded * kChannels) * sizeof(float));
            framesDone += framesNeeded;
            break;
        }

        if (m_inCountIn) {
            const int blockFrames = static_cast<int>(qMin<qint64>(kRenderBlockFrames, framesNeeded));
            const double effectiveBpm = m_countInTempo * (static_cast<double>(m_speedPercent) / 100.0);
            const double blockQn = (effectiveBpm / 60.0) * (static_cast<double>(blockFrames) / static_cast<double>(kSampleRate));
            const double nextElapsed = m_countInElapsedQn + blockQn;

            while (m_countInNextClickIndex < m_countInTotalBeats
                   && m_countInNextClickIndex * m_countInBeatQn <= nextElapsed + 1e-6) {
                const bool accent = (m_countInNextClickIndex % m_countInBeatsPerBar) == 0;
                triggerClick(accent);
                m_countInCurrentBeat = m_countInNextClickIndex + 1;
                emit countInUpdated(true, m_countInCurrentBeat, m_countInTotalBeats);
                ++m_countInNextClickIndex;
            }

            std::memset(outPtr, 0, static_cast<size_t>(blockFrames * kChannels) * sizeof(float));
            mixClick(outPtr, blockFrames);

            m_countInElapsedQn = nextElapsed;
            const double totalCountInQn = static_cast<double>(m_countInTotalBeats) * m_countInBeatQn;
            if (m_countInElapsedQn >= totalCountInQn) {
                m_inCountIn = false;
                emit countInUpdated(false, 0, 0);
            }

            framesDone += blockFrames;
            continue;
        }

        const int loopStartSlot = (m_loopEnabled && m_loopStartMeasure >= 0 && m_loopEndMeasure >= m_loopStartMeasure)
            ? firstSlotForMeasure(m_loopStartMeasure)
            : -1;
        const int loopEndSlot = loopStartSlot >= 0
            ? loopEndSlotForMeasure(loopStartSlot, m_loopEndMeasure)
            : -1;
        const bool loopActive = loopStartSlot >= 0 && loopEndSlot >= loopStartSlot;
        const double loopStartSec = loopActive
            ? qBound(0.0, qnToAudioSec(m_measures[loopStartSlot].startQn), m_audioDurationSec)
            : 0.0;
        const double boundarySec = loopActive
            ? qBound(loopStartSec, qnToAudioSec(m_measures[loopEndSlot].endQn), m_audioDurationSec)
            : m_audioDurationSec;
        const qint64 boundaryFrame = qBound<qint64>(
            0,
            std::llround(boundarySec * static_cast<double>(kSampleRate)),
            m_totalFrames);

        int avail = m_stretcher->available();
        if (avail == 0 && !m_fedFinal) {
            if (!feedStretcherUpTo(boundaryFrame))
                break;
            avail = m_stretcher->available();
        }

        if (avail > 0 && m_discardOutputFrames > 0) {
            const size_t toDiscard = qMin<size_t>(
                static_cast<size_t>(avail),
                qMin<size_t>(static_cast<size_t>(m_discardOutputFrames), static_cast<size_t>(kMaxFeedFrames)));
            float *outPtrs[2] = {m_outLeft.data(), m_outRight.data()};
            const size_t got = m_stretcher->retrieve(outPtrs, toDiscard);
            m_discardOutputFrames -= static_cast<qint64>(got);
            continue;
        }

        if (avail > 0) {
            const size_t toGet = qMin<size_t>(
                static_cast<size_t>(avail),
                qMin<size_t>(static_cast<size_t>(framesNeeded), static_cast<size_t>(kMaxFeedFrames)));
            float *outPtrs[2] = {m_outLeft.data(), m_outRight.data()};
            const size_t got = m_stretcher->retrieve(outPtrs, toGet);
            if (got > 0) {
                const double speedScale = static_cast<double>(m_speedPercent) / 100.0;
                const double advanceSec = (static_cast<double>(got) / static_cast<double>(kSampleRate)) * speedScale;
                const double targetSec = qMin(boundarySec, m_audioPosSec + advanceSec);

                while (m_nextMetronomeAudioSec < targetSec && m_nextMetronomeAudioSec < boundarySec) {
                    if (m_metronomeEnabled)
                        triggerClick(m_nextMetronomeBeatInMeasure == 0);
                    ++m_nextMetronomeBeatInMeasure;
                    if (m_nextMetronomeMeasure < m_measures.size()) {
                        const MeasureTimeline &mmt = m_measures[m_nextMetronomeMeasure];
                        if (m_nextMetronomeBeatInMeasure >= mmt.timeSigNum) {
                            ++m_nextMetronomeMeasure;
                            m_nextMetronomeBeatInMeasure = 0;
                            m_nextMetronomeQn = (m_nextMetronomeMeasure < m_measures.size())
                                ? m_measures[m_nextMetronomeMeasure].startQn
                                : m_totalQn + 1.0;
                        } else {
                            const double beatStep = 4.0 / static_cast<double>(qMax(1, mmt.timeSigDen));
                            m_nextMetronomeQn = mmt.startQn + m_nextMetronomeBeatInMeasure * beatStep;
                        }
                        m_nextMetronomeAudioSec = qnToAudioSec(m_nextMetronomeQn);
                    } else {
                        break;
                    }
                }

                for (size_t i = 0; i < got; ++i) {
                    outPtr[i * 2] = m_outLeft[i];
                    outPtr[i * 2 + 1] = m_outRight[i];
                }
                mixClick(outPtr, static_cast<int>(got));

                framesDone += static_cast<qint64>(got);
                m_audioPosSec = targetSec;
                m_samplesSincePlayheadEmit += static_cast<int>(got);
                if (m_samplesSincePlayheadEmit >= 1024) {
                    m_samplesSincePlayheadEmit = 0;
                    double queuedSec = 0.0;
                    if (m_audioSink) {
                        const qint64 queuedBytes = qMax<qint64>(0, m_audioSink->bufferSize() - m_audioSink->bytesFree());
                        const double bytesPerSec = static_cast<double>(kSampleRate * kChannels) * static_cast<double>(sizeof(float));
                        queuedSec = qBound(0.0, (static_cast<double>(queuedBytes) / bytesPerSec) * speedScale, 0.25);
                    }
                    emitPlayheadForQn(audioSecToQn(qMax(0.0, m_audioPosSec - queuedSec)));
                }
            }
        }

        const bool reachedEnd = (m_audioPosSec >= boundarySec - 1e-4)
            || (m_fedFinal && m_stretcher->available() <= 0);
        if (reachedEnd) {
            if (loopActive) {
                resetStreamPositionForSec(loopStartSec);
                if (m_gradualSpeedupEnabled && m_speedPercent < m_gradualTargetPercent) {
                    m_speedPercent = qMin(m_gradualTargetPercent, m_speedPercent + m_gradualStepPercent);
                    m_stretcher->setTimeRatio(100.0 / static_cast<double>(m_speedPercent));
                    emit speedPercentUpdated(m_speedPercent);
                }
                const double loopStartQn = m_measures[loopStartSlot].startQn;
                resetMetronomeForQn(loopStartQn);
                emitPlayheadForQn(loopStartQn, true);
            } else {
                if (framesDone < maxFrames) {
                    std::memset(
                        interleavedOut + framesDone * kChannels,
                        0,
                        static_cast<size_t>((maxFrames - framesDone) * kChannels) * sizeof(float));
                    framesDone = maxFrames;
                }
                finishPlaybackOnEnd();
                break;
            }
        }
    }

    if (framesDone < maxFrames) {
        std::memset(
            interleavedOut + framesDone * kChannels,
            0,
            static_cast<size_t>((maxFrames - framesDone) * kChannels) * sizeof(float));
    }
    return maxFrames;
}

AudioSyncEngine::AudioSyncEngine(QObject *parent)
    : QObject(parent)
    , m_worker(new AudioSyncWorker()) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);

    connect(m_worker, &AudioSyncWorker::playingChanged, this, &AudioSyncEngine::playingChanged);
    connect(m_worker, &AudioSyncWorker::playheadUpdated, this, &AudioSyncEngine::playheadUpdated);
    connect(m_worker, &AudioSyncWorker::countInUpdated, this, &AudioSyncEngine::countInUpdated);
    connect(m_worker, &AudioSyncWorker::speedPercentUpdated, this, &AudioSyncEngine::speedPercentUpdated);
    connect(m_worker, &AudioSyncWorker::audioOffsetUpdated, this, [this](int offsetMs, bool isAuto) {
        if (m_effectiveAudioOffsetMs == offsetMs && m_audioOffsetIsAuto == isAuto)
            return;
        m_effectiveAudioOffsetMs = offsetMs;
        m_audioOffsetIsAuto = isAuto;
        emit audioOffsetChanged(offsetMs, isAuto);
    });
    connect(m_worker, &AudioSyncWorker::playbackFinished, this, &AudioSyncEngine::playbackFinished);
    connect(m_worker, &AudioSyncWorker::errorOccurred, this, &AudioSyncEngine::errorOccurred);

    m_thread.start();
}

AudioSyncEngine::~AudioSyncEngine() {
    ++m_downloadGeneration;
    m_playWhenReady = false;
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(500);
        delete m_process;
        m_process = nullptr;
    }
    cleanupTempFiles();

    if (m_thread.isRunning()) {
        QMetaObject::invokeMethod(m_worker, &AudioSyncWorker::shutdown, Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
    }
}

void AudioSyncEngine::setDocument(const TabDocument &doc, int activeTrackIndex) {
    cancelDownload();
    m_doc = doc;
    m_loadedCachePath.clear();
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, doc, activeTrackIndex]() { worker->setDocument(doc, activeTrackIndex); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setActiveTrackIndex(int index) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, index]() { worker->setActiveTrackIndex(index); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setSpeedPercent(int percent) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, percent]() { worker->setSpeedPercent(percent); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setMetronomeEnabled(bool enabled) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled]() { worker->setMetronomeEnabled(enabled); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setCountInBars(int bars) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, bars]() { worker->setCountInBars(bars); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setLoopState(bool enabled, int startMeasure, int endMeasure) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled, startMeasure, endMeasure]() {
            worker->setLoopState(enabled, startMeasure, endMeasure);
        },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled, startPercent, stepPercent, targetPercent]() {
            worker->setGradualSpeedup(enabled, startPercent, stepPercent, targetPercent);
        },
        Qt::QueuedConnection);
}

void AudioSyncEngine::setManualAudioOffset(bool enabled, int offsetMs) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled, offsetMs]() { worker->setManualAudioOffset(enabled, offsetMs); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::play() {
    if (!m_doc.isValid())
        return;

    const QString key = computeCacheKey();
    if (key.isEmpty()) {
        emit errorOccurred(QStringLiteral("This tab has no YouTube video ID, artist, or title to search."));
        return;
    }

    const QString cachePath = ensureCachedFilePath();
    if (!cachePath.isEmpty()) {
        emit audioCached(key);
        if (m_loadedCachePath == cachePath) {
            setStatus(QString());
            QMetaObject::invokeMethod(m_worker, &AudioSyncWorker::play, Qt::QueuedConnection);
            return;
        }
        m_loadedCachePath = cachePath;
        setStatus(QString());
        QMetaObject::invokeMethod(
            m_worker,
            [worker = m_worker, cachePath]() { worker->loadAudioFile(cachePath, true); },
            Qt::QueuedConnection);
        return;
    }

    if (m_loading) {
        m_playWhenReady = true;
        return;
    }

    m_playWhenReady = true;
    startDownloadAndDecode();
}

void AudioSyncEngine::pause() {
    m_playWhenReady = false;
    QMetaObject::invokeMethod(m_worker, &AudioSyncWorker::pause, Qt::QueuedConnection);
}

void AudioSyncEngine::stop() {
    cancelDownload();
    QMetaObject::invokeMethod(m_worker, &AudioSyncWorker::stop, Qt::QueuedConnection);
}

void AudioSyncEngine::seekTo(int measureIndex, int beatIndex) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, measureIndex, beatIndex]() { worker->seekTo(measureIndex, beatIndex); },
        Qt::QueuedConnection);
}

void AudioSyncEngine::cancelDownload() {
    m_playWhenReady = false;
    if (m_stage == DownloadStage::Idle && !m_process)
        return;

    ++m_downloadGeneration;
    m_stage = DownloadStage::Idle;
    terminateProcess();
    cleanupTempFiles();
    setLoading(false);
    setStatus(QString());
}

QString AudioSyncEngine::cacheFilePath() const {
    const QString key = computeCacheKey();
    if (key.isEmpty())
        return {};
    return QDir(audioCacheDir()).filePath(key + QStringLiteral(".wav"));
}

QString AudioSyncEngine::audioCacheDir() const {
    const QString dataRoot = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    return QDir(dataRoot).filePath(QStringLiteral("omariff/audio"));
}

QString AudioSyncEngine::legacyAudioCacheDir() const {
    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    return QDir(cacheRoot).filePath(QStringLiteral("omariff/audio"));
}

QString AudioSyncEngine::ensureCachedFilePath() {
    const QString key = computeCacheKey();
    if (key.isEmpty())
        return {};

    const QString targetPath = QDir(audioCacheDir()).filePath(key + QStringLiteral(".wav"));
    if (QFileInfo::exists(targetPath) && QFileInfo(targetPath).size() > 44)
        return targetPath;

    const QString legacyPath = QDir(legacyAudioCacheDir()).filePath(key + QStringLiteral(".wav"));
    if (QFileInfo::exists(legacyPath) && QFileInfo(legacyPath).size() > 44) {
        if (!QDir().mkpath(audioCacheDir()))
            return legacyPath;
        if (QFileInfo::exists(targetPath))
            QFile::remove(targetPath);
        if (QFile::rename(legacyPath, targetPath))
            return targetPath;
        if (QFile::copy(legacyPath, targetPath)) {
            QFile::remove(legacyPath);
            return targetPath;
        }
        return legacyPath;
    }

    return {};
}

QString AudioSyncEngine::computeCacheKey() const {
    const QString savedKey = sanitizeVideoId(m_doc.audioCacheKey.trimmed());
    if (!savedKey.isEmpty())
        return savedKey;

    const QString videoId = sanitizeVideoId(m_doc.youtubeVideoId.trimmed());
    if (!videoId.isEmpty())
        return videoId;

    const QString artist = m_doc.artist.trimmed().toLower();
    const QString title = stripVersionSuffix(m_doc.title).toLower();
    if (artist.isEmpty() && title.isEmpty())
        return {};

    const QByteArray payload = (artist + QLatin1Char('\n') + title).toUtf8();
    const QByteArray digest = QCryptographicHash::hash(payload, QCryptographicHash::Sha1).toHex();
    return QStringLiteral("search-") + QString::fromLatin1(digest.left(16));
}

void AudioSyncEngine::startDownloadAndDecode() {
    const QString key = computeCacheKey();
    if (key.isEmpty()) {
        emit errorOccurred(QStringLiteral("This tab has no YouTube video ID, artist, or title to search."));
        return;
    }

    const QString dirPath = audioCacheDir();
    if (!QDir().mkpath(dirPath)) {
        emit errorOccurred(QStringLiteral("Could not create audio cache directory: %1").arg(dirPath));
        return;
    }

    const QString nonce = QUuid::createUuid().toString(QUuid::Id128);
    m_tempBaseName = QStringLiteral("%1.%2").arg(key, nonce);
    m_tempPrefix = QDir(dirPath).filePath(m_tempBaseName);
    m_downloadedFile.clear();
    m_tempWavPath = m_tempPrefix + QStringLiteral(".tmp.wav");
    m_finalWavPath = QDir(dirPath).filePath(key + QStringLiteral(".wav"));
    m_stderrTail.clear();

    const QString videoId = sanitizeVideoId(m_doc.youtubeVideoId.trimmed());
    QString target;
    if (!videoId.isEmpty()) {
        target = QStringLiteral("https://www.youtube.com/watch?v=%1").arg(videoId);
        setStatus(QStringLiteral("Downloading original audio from YouTube…"));
    } else {
        const QString query = QStringLiteral("%1 %2 audio").arg(m_doc.artist.trimmed(), stripVersionSuffix(m_doc.title)).trimmed();
        target = QStringLiteral("ytsearch1:%1").arg(query);
        setStatus(QStringLiteral("Searching and downloading audio from YouTube…"));
    }

    const QStringList args = {
        QStringLiteral("--no-playlist"),
        QStringLiteral("--no-progress"),
        QStringLiteral("-f"),
        QStringLiteral("bestaudio/best"),
        QStringLiteral("-o"),
        m_tempPrefix + QStringLiteral(".part.%(ext)s"),
        QStringLiteral("--"),
        target
    };

    const quint64 generation = ++m_downloadGeneration;
    m_stage = DownloadStage::Downloading;
    setLoading(true);

    auto *proc = new QProcess(this);
    m_process = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, &QProcess::readyReadStandardError, this, [this, proc, generation]() {
        if (generation != m_downloadGeneration)
            return;
        m_stderrTail.append(QString::fromUtf8(proc->readAllStandardError()));
        if (m_stderrTail.size() > kMaxStderrChars)
            m_stderrTail = m_stderrTail.right(kMaxStderrChars);
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, generation](QProcess::ProcessError err) {
        if (generation != m_downloadGeneration || err != QProcess::FailedToStart)
            return;
        m_process = nullptr;
        proc->deleteLater();
        m_stage = DownloadStage::Idle;
        m_playWhenReady = false;
        cleanupTempFiles();
        setLoading(false);
        setStatus(QString());
        emit errorOccurred(QStringLiteral("Could not start yt-dlp. Make sure yt-dlp is installed and on PATH."));
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, generation](int exitCode, QProcess::ExitStatus exitStatus) {
                if (generation != m_downloadGeneration) {
                    proc->deleteLater();
                    return;
                }
                m_stderrTail.append(QString::fromUtf8(proc->readAllStandardError()));
                m_process = nullptr;
                proc->deleteLater();

                if (exitStatus != QProcess::NormalExit || exitCode != 0) {
                    const QString detail = extractLastErrorLine(m_stderrTail);
                    m_stage = DownloadStage::Idle;
                    m_playWhenReady = false;
                    cleanupTempFiles();
                    setLoading(false);
                    setStatus(QString());
                    emit errorOccurred(detail.isEmpty()
                        ? QStringLiteral("Failed to download audio from YouTube.")
                        : QStringLiteral("yt-dlp failed: %1").arg(detail));
                    return;
                }

                const QString downloaded = findDownloadedFile();
                if (downloaded.isEmpty()) {
                    m_stage = DownloadStage::Idle;
                    m_playWhenReady = false;
                    cleanupTempFiles();
                    setLoading(false);
                    setStatus(QString());
                    emit errorOccurred(QStringLiteral("yt-dlp finished, but no downloaded audio file was found."));
                    return;
                }

                m_downloadedFile = downloaded;
                startDecodeProcess(downloaded, generation);
            });

    proc->start(QStringLiteral("yt-dlp"), args);
}

void AudioSyncEngine::startDecodeProcess(const QString &inputPath, quint64 generation) {
    m_stage = DownloadStage::Decoding;
    m_stderrTail.clear();
    setStatus(QStringLiteral("Decoding audio to 44.1kHz stereo WAV…"));

    const QStringList args = {
        QStringLiteral("-y"),
        QStringLiteral("-i"),
        inputPath,
        QStringLiteral("-vn"),
        QStringLiteral("-ar"),
        QString::number(kSampleRate),
        QStringLiteral("-ac"),
        QString::number(kChannels),
        QStringLiteral("-c:a"),
        QStringLiteral("pcm_f32le"),
        QStringLiteral("-f"),
        QStringLiteral("wav"),
        m_tempWavPath
    };

    auto *proc = new QProcess(this);
    m_process = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, &QProcess::readyReadStandardError, this, [this, proc, generation]() {
        if (generation != m_downloadGeneration)
            return;
        m_stderrTail.append(QString::fromUtf8(proc->readAllStandardError()));
        if (m_stderrTail.size() > kMaxStderrChars)
            m_stderrTail = m_stderrTail.right(kMaxStderrChars);
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, generation](QProcess::ProcessError err) {
        if (generation != m_downloadGeneration || err != QProcess::FailedToStart)
            return;
        m_process = nullptr;
        proc->deleteLater();
        m_stage = DownloadStage::Idle;
        m_playWhenReady = false;
        cleanupTempFiles();
        setLoading(false);
        setStatus(QString());
        emit errorOccurred(QStringLiteral("Could not start ffmpeg. Make sure ffmpeg is installed and on PATH."));
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, generation](int exitCode, QProcess::ExitStatus exitStatus) {
                if (generation != m_downloadGeneration) {
                    proc->deleteLater();
                    return;
                }
                m_stderrTail.append(QString::fromUtf8(proc->readAllStandardError()));
                m_process = nullptr;
                proc->deleteLater();

                if (exitStatus != QProcess::NormalExit || exitCode != 0) {
                    const QString detail = extractLastErrorLine(m_stderrTail);
                    m_stage = DownloadStage::Idle;
                    m_playWhenReady = false;
                    cleanupTempFiles();
                    setLoading(false);
                    setStatus(QString());
                    emit errorOccurred(detail.isEmpty()
                        ? QStringLiteral("Failed to decode downloaded audio.")
                        : QStringLiteral("ffmpeg failed: %1").arg(detail));
                    return;
                }

                if (!m_downloadedFile.isEmpty()) {
                    QFile::remove(m_downloadedFile);
                    m_downloadedFile.clear();
                }

                if (!QFileInfo::exists(m_tempWavPath) || QFileInfo(m_tempWavPath).size() <= 44) {
                    m_stage = DownloadStage::Idle;
                    m_playWhenReady = false;
                    cleanupTempFiles();
                    setLoading(false);
                    setStatus(QString());
                    emit errorOccurred(QStringLiteral("Decoded audio file is missing or empty."));
                    return;
                }

                if (QFileInfo::exists(m_finalWavPath))
                    QFile::remove(m_finalWavPath);

                if (!QFile::rename(m_tempWavPath, m_finalWavPath)) {
                    m_stage = DownloadStage::Idle;
                    m_playWhenReady = false;
                    cleanupTempFiles();
                    setLoading(false);
                    setStatus(QString());
                    emit errorOccurred(QStringLiteral("Could not save decoded audio into cache."));
                    return;
                }

                const QString readyPath = m_finalWavPath;
                const QString cachedKey = QFileInfo(readyPath).completeBaseName();
                const bool autoPlay = m_playWhenReady;
                m_playWhenReady = false;
                m_stage = DownloadStage::Idle;
                m_tempPrefix.clear();
                m_tempBaseName.clear();
                m_tempWavPath.clear();
                m_loadedCachePath = readyPath;
                setLoading(false);
                setStatus(QString());
                emit audioCached(cachedKey);

                QMetaObject::invokeMethod(
                    m_worker,
                    [worker = m_worker, readyPath, autoPlay]() { worker->loadAudioFile(readyPath, autoPlay); },
                    Qt::QueuedConnection);
            });

    proc->start(QStringLiteral("ffmpeg"), args);
}

QString AudioSyncEngine::findDownloadedFile() const {
    if (m_tempBaseName.isEmpty())
        return {};
    const QDir dir(audioCacheDir());
    const QString prefix = m_tempBaseName + QStringLiteral(".part.");
    const QStringList entries = dir.entryList(QStringList{prefix + QStringLiteral("*")}, QDir::Files);
    for (const QString &name : entries) {
        if (name.endsWith(QStringLiteral(".part")) || name.endsWith(QStringLiteral(".ytdl")))
            continue;
        return dir.filePath(name);
    }
    return {};
}

void AudioSyncEngine::terminateProcess() {
    if (!m_process)
        return;
    QProcess *proc = m_process;
    m_process = nullptr;
    proc->disconnect(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), proc, &QObject::deleteLater);
    if (proc->state() != QProcess::NotRunning)
        proc->kill();
    else
        proc->deleteLater();
}

void AudioSyncEngine::cleanupTempFiles() {
    if (!m_downloadedFile.isEmpty()) {
        QFile::remove(m_downloadedFile);
        m_downloadedFile.clear();
    }
    if (!m_tempWavPath.isEmpty()) {
        QFile::remove(m_tempWavPath);
        m_tempWavPath.clear();
    }
    if (!m_tempBaseName.isEmpty()) {
        const QDir dir(audioCacheDir());
        const QStringList entries = dir.entryList(QStringList{m_tempBaseName + QStringLiteral(".*")}, QDir::Files);
        for (const QString &name : entries)
            QFile::remove(dir.filePath(name));
    }
    m_tempPrefix.clear();
    m_tempBaseName.clear();
    m_finalWavPath.clear();
}

void AudioSyncEngine::setLoading(bool loading) {
    if (m_loading == loading)
        return;
    m_loading = loading;
    emit loadingChanged(loading);
}

void AudioSyncEngine::setStatus(const QString &message) {
    if (m_statusMessage == message)
        return;
    m_statusMessage = message;
    emit statusChanged(message);
}

#include "audiosyncengine.moc"
