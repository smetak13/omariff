#include "tunerengine.h"
#include "tabmodel.h"

#include <fftw3.h>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QElapsedTimer>
#include <QIODevice>
#include <QMediaDevices>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QVariantMap>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

constexpr int kFftSize = 4096;
constexpr int kWindowSize = kFftSize / 2;
constexpr int kRingSize = kFftSize * 2;
constexpr int kPreferredSampleRate = 44100;
constexpr double kMinFrequency = 30.0;
constexpr double kMaxFrequency = 1400.0;
constexpr double kYinThreshold = 0.15;
constexpr double kYinFallbackMax = 0.35;
constexpr double kNoiseGateRms = 0.004;
constexpr double kInTuneCents = 5.0;
constexpr qint64 kHoldDurationMs = 450;
constexpr qint64 kMinEmitIntervalMs = 28;
constexpr int kMedianSize = 5;

QMutex &fftwPlanMutex() {
    static QMutex mutex;
    return mutex;
}

double midiToFrequency(double midiNote) {
    return 440.0 * std::pow(2.0, (midiNote - 69.0) / 12.0);
}

QAudioDevice findAudioInput(const QByteArray &deviceId) {
    const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
    if (inputs.isEmpty())
        return {};
    if (!deviceId.isEmpty()) {
        for (const QAudioDevice &dev : inputs) {
            if (dev.id() == deviceId)
                return dev;
        }
    }
    const QAudioDevice def = QMediaDevices::defaultAudioInput();
    if (!def.isNull())
        return def;
    return inputs.constFirst();
}

QAudioFormat selectInputFormat(const QAudioDevice &device) {
    QAudioFormat desired;
    desired.setSampleRate(kPreferredSampleRate);
    desired.setChannelCount(1);
    desired.setSampleFormat(QAudioFormat::Float);
    if (device.isFormatSupported(desired))
        return desired;

    desired.setSampleFormat(QAudioFormat::Int16);
    if (device.isFormatSupported(desired))
        return desired;

    QAudioFormat preferred = device.preferredFormat();
    if (preferred.sampleFormat() == QAudioFormat::Unknown)
        preferred.setSampleFormat(QAudioFormat::Int16);
    if (preferred.channelCount() < 1)
        preferred.setChannelCount(1);
    if (preferred.sampleRate() < 8000)
        preferred.setSampleRate(kPreferredSampleRate);
    return preferred;
}

QString audioErrorString(QAudio::Error error) {
    switch (error) {
    case QAudio::OpenError:
        return QStringLiteral("Failed to open microphone stream.");
    case QAudio::IOError:
        return QStringLiteral("Microphone read error.");
    case QAudio::FatalError:
        return QStringLiteral("Microphone device error.");
    case QAudio::NoError:
        return {};
    default:
        return QStringLiteral("Microphone unavailable.");
    }
}

double decodeSample(const char *data, QAudioFormat::SampleFormat fmt) {
    switch (fmt) {
    case QAudioFormat::Float: {
        float val = 0.0f;
        std::memcpy(&val, data, sizeof(float));
        return static_cast<double>(val);
    }
    case QAudioFormat::Int16: {
        int16_t val = 0;
        std::memcpy(&val, data, sizeof(int16_t));
        return static_cast<double>(val) / 32768.0;
    }
    case QAudioFormat::Int32: {
        int32_t val = 0;
        std::memcpy(&val, data, sizeof(int32_t));
        return static_cast<double>(val) / 2147483648.0;
    }
    case QAudioFormat::UInt8: {
        const auto val = static_cast<uint8_t>(data[0]);
        return (static_cast<double>(val) - 128.0) / 128.0;
    }
    default:
        return 0.0;
    }
}

int bytesPerSample(QAudioFormat::SampleFormat fmt) {
    switch (fmt) {
    case QAudioFormat::Float:
    case QAudioFormat::Int32:
        return 4;
    case QAudioFormat::Int16:
        return 2;
    case QAudioFormat::UInt8:
        return 1;
    default:
        return 0;
    }
}

double rmsToLevel(double rms) {
    if (rms <= 0.0001)
        return 0.0;
    return std::clamp(std::sqrt(rms) * 2.8, 0.0, 1.0);
}

}

class TunerWorker : public QObject {
    Q_OBJECT

public:
    explicit TunerWorker(QObject *parent = nullptr);
    ~TunerWorker() override;

public slots:
    void setConfig(const QString &mode, const QVector<int> &targetMidiLowToHigh);
    void startCapture(const QByteArray &deviceId);
    void stopCapture();

signals:
    void readingReady(double frequency,
                      const QString &note,
                      double cents,
                      bool inTune,
                      double level,
                      int closestStringIndex);
    void statusChanged(const QString &status);

private slots:
    void onReadyRead();
    void onAudioStateChanged(QAudio::State state);

private:
    void ensureFftResources();
    void destroyFftResources();
    void resetAnalysisState();
    void processAnalysisFrame();
    double detectPitchYin(const double *frame);
    void evaluateAndEmit(double rawFreq, double level);
    void emitCleared(double level);

    QAudioSource *m_audioSource = nullptr;
    QIODevice *m_ioDevice = nullptr;
    QAudioFormat m_format;
    QByteArray m_remainder;
    QByteArray m_currentDeviceId;

    QString m_mode = QStringLiteral("song");
    QVector<int> m_targetMidi;

    std::array<double, kRingSize> m_ring{};
    int m_ringWrite = 0;
    int m_ringFilled = 0;
    int m_samplesSinceAnalysis = 0;
    int m_hopSize = 1024;

    double *m_inWin = nullptr;
    double *m_inFull = nullptr;
    fftw_complex *m_specWin = nullptr;
    fftw_complex *m_specFull = nullptr;
    fftw_complex *m_specProd = nullptr;
    double *m_corrOut = nullptr;
    fftw_plan m_planWin = nullptr;
    fftw_plan m_planFull = nullptr;
    fftw_plan m_planInv = nullptr;

    std::array<double, kFftSize + 1> m_prefixSq{};
    std::array<double, kWindowSize> m_diff{};
    std::array<double, kWindowSize> m_cmndf{};
    std::array<double, kFftSize> m_frame{};

    std::array<double, kMedianSize> m_freqHistory{};
    int m_freqHistoryCount = 0;
    int m_freqHistoryPos = 0;
    double m_smoothedCents = 0.0;
    double m_smoothedLevel = 0.0;
    bool m_hasSmoothedCents = false;
    int m_lastClosestIndex = -1;
    QString m_lastNote;
    double m_lastFreq = 0.0;

    QElapsedTimer m_holdTimer;
    QElapsedTimer m_emitTimer;
    bool m_hasActiveDetection = false;
};

TunerWorker::TunerWorker(QObject *parent)
    : QObject(parent) {}

TunerWorker::~TunerWorker() {
    stopCapture();
    destroyFftResources();
}

void TunerWorker::ensureFftResources() {
    if (m_planWin)
        return;
    m_inWin = fftw_alloc_real(kFftSize);
    m_inFull = fftw_alloc_real(kFftSize);
    m_corrOut = fftw_alloc_real(kFftSize);
    m_specWin = fftw_alloc_complex(kFftSize / 2 + 1);
    m_specFull = fftw_alloc_complex(kFftSize / 2 + 1);
    m_specProd = fftw_alloc_complex(kFftSize / 2 + 1);
    std::memset(m_inWin, 0, sizeof(double) * kFftSize);
    std::memset(m_inFull, 0, sizeof(double) * kFftSize);
    std::memset(m_corrOut, 0, sizeof(double) * kFftSize);

    QMutexLocker lock(&fftwPlanMutex());
    m_planWin = fftw_plan_dft_r2c_1d(kFftSize, m_inWin, m_specWin, FFTW_ESTIMATE);
    m_planFull = fftw_plan_dft_r2c_1d(kFftSize, m_inFull, m_specFull, FFTW_ESTIMATE);
    m_planInv = fftw_plan_dft_c2r_1d(kFftSize, m_specProd, m_corrOut, FFTW_ESTIMATE);
}

void TunerWorker::destroyFftResources() {
    if (!m_planWin && !m_inWin)
        return;
    {
        QMutexLocker lock(&fftwPlanMutex());
        if (m_planWin) {
            fftw_destroy_plan(m_planWin);
            m_planWin = nullptr;
        }
        if (m_planFull) {
            fftw_destroy_plan(m_planFull);
            m_planFull = nullptr;
        }
        if (m_planInv) {
            fftw_destroy_plan(m_planInv);
            m_planInv = nullptr;
        }
    }
    if (m_inWin) {
        fftw_free(m_inWin);
        m_inWin = nullptr;
    }
    if (m_inFull) {
        fftw_free(m_inFull);
        m_inFull = nullptr;
    }
    if (m_corrOut) {
        fftw_free(m_corrOut);
        m_corrOut = nullptr;
    }
    if (m_specWin) {
        fftw_free(m_specWin);
        m_specWin = nullptr;
    }
    if (m_specFull) {
        fftw_free(m_specFull);
        m_specFull = nullptr;
    }
    if (m_specProd) {
        fftw_free(m_specProd);
        m_specProd = nullptr;
    }
}

void TunerWorker::resetAnalysisState() {
    m_ring.fill(0.0);
    m_ringWrite = 0;
    m_ringFilled = 0;
    m_samplesSinceAnalysis = 0;
    m_remainder.clear();
    m_freqHistory.fill(0.0);
    m_freqHistoryCount = 0;
    m_freqHistoryPos = 0;
    m_smoothedCents = 0.0;
    m_smoothedLevel = 0.0;
    m_hasSmoothedCents = false;
    m_hasActiveDetection = false;
    m_lastClosestIndex = -1;
    m_lastNote.clear();
    m_lastFreq = 0.0;
    m_holdTimer.invalidate();
    m_emitTimer.invalidate();
}

void TunerWorker::setConfig(const QString &mode, const QVector<int> &targetMidiLowToHigh) {
    m_mode = mode;
    m_targetMidi = targetMidiLowToHigh;
    m_hasSmoothedCents = false;
    if (m_hasActiveDetection && m_lastFreq > 0.0)
        evaluateAndEmit(m_lastFreq, m_smoothedLevel);
}

void TunerWorker::startCapture(const QByteArray &deviceId) {
    stopCapture();
    m_currentDeviceId = deviceId;

    const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
    if (inputs.isEmpty()) {
        emit statusChanged(QStringLiteral("No microphone detected."));
        return;
    }

    const QAudioDevice device = findAudioInput(deviceId);
    if (device.isNull()) {
        emit statusChanged(QStringLiteral("No microphone detected."));
        return;
    }

    m_format = selectInputFormat(device);
    if (bytesPerSample(m_format.sampleFormat()) == 0 || m_format.channelCount() <= 0 || m_format.sampleRate() <= 0) {
        emit statusChanged(QStringLiteral("Unsupported microphone audio format."));
        return;
    }

    ensureFftResources();
    resetAnalysisState();
    m_hopSize = std::max(256, m_format.sampleRate() / 42);

    m_audioSource = new QAudioSource(device, m_format, this);
    m_audioSource->setBufferSize(std::max(4096, m_hopSize * m_format.bytesPerFrame() * 4));
    connect(m_audioSource, &QAudioSource::stateChanged, this, &TunerWorker::onAudioStateChanged);

    m_ioDevice = m_audioSource->start();
    if (!m_ioDevice || m_audioSource->error() != QAudio::NoError) {
        const QString err = audioErrorString(m_audioSource->error());
        stopCapture();
        emit statusChanged(err.isEmpty() ? QStringLiteral("Could not open microphone.") : err);
        return;
    }

    connect(m_ioDevice, &QIODevice::readyRead, this, &TunerWorker::onReadyRead);
    emit statusChanged(QString());
}

void TunerWorker::stopCapture() {
    if (m_ioDevice) {
        disconnect(m_ioDevice, nullptr, this, nullptr);
        m_ioDevice = nullptr;
    }
    if (m_audioSource) {
        disconnect(m_audioSource, nullptr, this, nullptr);
        m_audioSource->stop();
        delete m_audioSource;
        m_audioSource = nullptr;
    }
    resetAnalysisState();
    emit readingReady(0.0, QString(), 0.0, false, 0.0, -1);
}

void TunerWorker::onAudioStateChanged(QAudio::State state) {
    if (!m_audioSource)
        return;
    const QAudio::Error err = m_audioSource->error();
    if (err != QAudio::NoError && state == QAudio::StoppedState) {
        emit statusChanged(audioErrorString(err));
        emitCleared(0.0);
    }
}

void TunerWorker::onReadyRead() {
    if (!m_ioDevice)
        return;
    const QByteArray chunk = m_ioDevice->readAll();
    if (chunk.isEmpty())
        return;

    const int channels = m_format.channelCount();
    const QAudioFormat::SampleFormat fmt = m_format.sampleFormat();
    const int bps = bytesPerSample(fmt);
    const int frameBytes = channels * bps;
    if (frameBytes <= 0)
        return;

    QByteArray data;
    if (m_remainder.isEmpty()) {
        data = chunk;
    } else {
        data = m_remainder;
        data.append(chunk);
        m_remainder.clear();
    }

    const int frameCount = static_cast<int>(data.size()) / frameBytes;
    const int consumedBytes = frameCount * frameBytes;
    if (consumedBytes < data.size())
        m_remainder = data.mid(consumedBytes);

    const char *ptr = data.constData();
    const double invChannels = 1.0 / static_cast<double>(channels);
    for (int i = 0; i < frameCount; ++i) {
        double mono = 0.0;
        const char *framePtr = ptr + static_cast<qsizetype>(i) * frameBytes;
        for (int ch = 0; ch < channels; ++ch)
            mono += decodeSample(framePtr + ch * bps, fmt);
        mono *= invChannels;

        m_ring[static_cast<size_t>(m_ringWrite)] = mono;
        m_ringWrite = (m_ringWrite + 1) % kRingSize;
        if (m_ringFilled < kRingSize)
            ++m_ringFilled;
        ++m_samplesSinceAnalysis;

        if (m_ringFilled >= kFftSize && m_samplesSinceAnalysis >= m_hopSize) {
            m_samplesSinceAnalysis = 0;
            processAnalysisFrame();
        }
    }
}

void TunerWorker::processAnalysisFrame() {
    const int start = (m_ringWrite - kFftSize + kRingSize) % kRingSize;
    double sumSq = 0.0;
    for (int i = 0; i < kFftSize; ++i) {
        const double s = m_ring[static_cast<size_t>((start + i) % kRingSize)];
        m_frame[static_cast<size_t>(i)] = s;
        sumSq += s * s;
    }

    const double rms = std::sqrt(sumSq / static_cast<double>(kFftSize));
    const double rawLevel = rmsToLevel(rms);
    m_smoothedLevel = m_smoothedLevel * 0.65 + rawLevel * 0.35;

    if (rms < kNoiseGateRms) {
        if (m_hasActiveDetection && m_holdTimer.isValid() && m_holdTimer.elapsed() < kHoldDurationMs) {
            if (!m_emitTimer.isValid() || m_emitTimer.elapsed() >= kMinEmitIntervalMs) {
                m_emitTimer.restart();
                const bool isInTune = std::abs(m_smoothedCents) <= kInTuneCents;
                emit readingReady(m_lastFreq, m_lastNote, m_smoothedCents, isInTune, m_smoothedLevel, m_lastClosestIndex);
            }
            return;
        }
        emitCleared(m_smoothedLevel);
        return;
    }

    const double rawFreq = detectPitchYin(m_frame.data());
    if (rawFreq <= 0.0) {
        if (m_hasActiveDetection && m_holdTimer.isValid() && m_holdTimer.elapsed() < kHoldDurationMs) {
            if (!m_emitTimer.isValid() || m_emitTimer.elapsed() >= kMinEmitIntervalMs) {
                m_emitTimer.restart();
                const bool isInTune = std::abs(m_smoothedCents) <= kInTuneCents;
                emit readingReady(m_lastFreq, m_lastNote, m_smoothedCents, isInTune, m_smoothedLevel, m_lastClosestIndex);
            }
            return;
        }
        emitCleared(m_smoothedLevel);
        return;
    }

    m_freqHistory[static_cast<size_t>(m_freqHistoryPos)] = rawFreq;
    m_freqHistoryPos = (m_freqHistoryPos + 1) % kMedianSize;
    if (m_freqHistoryCount < kMedianSize)
        ++m_freqHistoryCount;

    const int count = std::min(m_freqHistoryCount, kMedianSize);
    std::array<double, kMedianSize> sorted{};
    for (int i = 0; i < count; ++i)
        sorted[static_cast<size_t>(i)] = m_freqHistory[static_cast<size_t>(i)];
    for (int i = 1; i < count; ++i) {
        const double key = sorted[static_cast<size_t>(i)];
        int j = i - 1;
        while (j >= 0 && sorted[static_cast<size_t>(j)] > key) {
            sorted[static_cast<size_t>(j + 1)] = sorted[static_cast<size_t>(j)];
            --j;
        }
        sorted[static_cast<size_t>(j + 1)] = key;
    }
    const double medianFreq = sorted[static_cast<size_t>(count / 2)];

    m_holdTimer.restart();
    evaluateAndEmit(medianFreq, m_smoothedLevel);
}

double TunerWorker::detectPitchYin(const double *frame) {
    const double sampleRate = static_cast<double>(m_format.sampleRate());
    const int minLag = std::max(2, static_cast<int>(sampleRate / kMaxFrequency));
    const int maxLag = std::min(kWindowSize - 2, static_cast<int>(sampleRate / kMinFrequency));
    if (minLag >= maxLag)
        return 0.0;

    for (int i = 0; i < kWindowSize; ++i)
        m_inWin[i] = frame[i];
    for (int i = kWindowSize; i < kFftSize; ++i)
        m_inWin[i] = 0.0;
    for (int i = 0; i < kFftSize; ++i)
        m_inFull[i] = frame[i];

    fftw_execute(m_planWin);
    fftw_execute(m_planFull);

    constexpr int kBins = kFftSize / 2 + 1;
    for (int k = 0; k < kBins; ++k) {
        const double ar = m_specWin[k][0];
        const double ai = -m_specWin[k][1];
        const double br = m_specFull[k][0];
        const double bi = m_specFull[k][1];
        m_specProd[k][0] = ar * br - ai * bi;
        m_specProd[k][1] = ar * bi + ai * br;
    }

    fftw_execute(m_planInv);

    m_prefixSq[0] = 0.0;
    for (int i = 0; i < kFftSize; ++i) {
        const double v = frame[i];
        m_prefixSq[static_cast<size_t>(i + 1)] = m_prefixSq[static_cast<size_t>(i)] + v * v;
    }

    const double energyWin = m_prefixSq[static_cast<size_t>(kWindowSize)];
    const double invFft = 1.0 / static_cast<double>(kFftSize);

    m_diff[0] = 0.0;
    m_cmndf[0] = 1.0;
    double runningSum = 0.0;
    for (int tau = 1; tau <= maxLag + 1 && tau < kWindowSize; ++tau) {
        const double energyShifted = m_prefixSq[static_cast<size_t>(tau + kWindowSize)] - m_prefixSq[static_cast<size_t>(tau)];
        const double corr = m_corrOut[tau] * invFft;
        const double d = std::max(0.0, energyWin + energyShifted - 2.0 * corr);
        m_diff[static_cast<size_t>(tau)] = d;
        runningSum += d;
        m_cmndf[static_cast<size_t>(tau)] = runningSum > 0.0 ? (d * static_cast<double>(tau) / runningSum) : 1.0;
    }

    int bestTau = -1;
    for (int tau = minLag; tau <= maxLag; ++tau) {
        if (m_cmndf[static_cast<size_t>(tau)] < kYinThreshold) {
            while (tau + 1 <= maxLag && m_cmndf[static_cast<size_t>(tau + 1)] < m_cmndf[static_cast<size_t>(tau)])
                ++tau;
            bestTau = tau;
            break;
        }
    }

    if (bestTau < 0) {
        double minVal = 1.0;
        for (int tau = minLag; tau <= maxLag; ++tau) {
            const double val = m_cmndf[static_cast<size_t>(tau)];
            if (val < minVal) {
                minVal = val;
                bestTau = tau;
            }
        }
        if (minVal > kYinFallbackMax)
            return 0.0;
    }

    if (bestTau <= 1 || bestTau >= kWindowSize - 1)
        return 0.0;

    const double s0 = m_cmndf[static_cast<size_t>(bestTau - 1)];
    const double s1 = m_cmndf[static_cast<size_t>(bestTau)];
    const double s2 = m_cmndf[static_cast<size_t>(bestTau + 1)];
    const double denom = 2.0 * (s0 - 2.0 * s1 + s2);
    double betterTau = static_cast<double>(bestTau);
    if (std::abs(denom) > 1e-12)
        betterTau += std::clamp((s0 - s2) / denom, -0.5, 0.5);

    if (betterTau <= 0.0)
        return 0.0;
    const double freq = sampleRate / betterTau;
    if (freq < kMinFrequency || freq > kMaxFrequency)
        return 0.0;
    return freq;
}

void TunerWorker::evaluateAndEmit(double rawFreq, double level) {
    const double exactMidi = 69.0 + 12.0 * std::log2(rawFreq / 440.0);
    const int nearestMidi = std::clamp(static_cast<int>(std::llround(exactMidi)), 0, 127);
    const QString noteName = midiNoteName(nearestMidi);

    int closestIdx = -1;
    double rawCents = 0.0;

    if (m_mode == QLatin1String("song") && !m_targetMidi.isEmpty()) {
        double bestAbsCents = 1e9;
        double bestSignedCents = 0.0;
        for (int i = 0; i < m_targetMidi.size(); ++i) {
            const double targetFreq = midiToFrequency(static_cast<double>(m_targetMidi[i]));
            const double signedCents = 1200.0 * std::log2(rawFreq / targetFreq);
            const double absCents = std::abs(signedCents);
            if (absCents < bestAbsCents) {
                bestAbsCents = absCents;
                bestSignedCents = signedCents;
                closestIdx = i;
            }
        }
        rawCents = std::clamp(bestSignedCents, -50.0, 50.0);
    } else {
        const double refFreq = midiToFrequency(static_cast<double>(nearestMidi));
        rawCents = std::clamp(1200.0 * std::log2(rawFreq / refFreq), -50.0, 50.0);
    }

    if (!m_hasSmoothedCents || closestIdx != m_lastClosestIndex || noteName != m_lastNote) {
        m_smoothedCents = rawCents;
        m_hasSmoothedCents = true;
    } else {
        m_smoothedCents = m_smoothedCents * 0.62 + rawCents * 0.38;
    }

    m_lastFreq = rawFreq;
    m_lastNote = noteName;
    m_lastClosestIndex = closestIdx;
    m_hasActiveDetection = true;

    if (!m_emitTimer.isValid() || m_emitTimer.elapsed() >= kMinEmitIntervalMs) {
        m_emitTimer.restart();
        const bool isInTune = std::abs(m_smoothedCents) <= kInTuneCents;
        emit readingReady(m_lastFreq, m_lastNote, m_smoothedCents, isInTune, level, m_lastClosestIndex);
    }
}

void TunerWorker::emitCleared(double level) {
    const bool hadDetection = m_hasActiveDetection;
    m_hasActiveDetection = false;
    m_hasSmoothedCents = false;
    m_freqHistoryCount = 0;
    m_freqHistoryPos = 0;
    m_lastClosestIndex = -1;
    m_lastNote.clear();
    m_lastFreq = 0.0;
    m_smoothedCents = 0.0;

    if (hadDetection || !m_emitTimer.isValid() || m_emitTimer.elapsed() >= kMinEmitIntervalMs) {
        m_emitTimer.restart();
        emit readingReady(0.0, QString(), 0.0, false, level, -1);
    }
}

TunerEngine::TunerEngine(QObject *parent)
    : QObject(parent)
    , m_worker(new TunerWorker()) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &TunerWorker::readingReady, this, &TunerEngine::onWorkerReading);
    connect(m_worker, &TunerWorker::statusChanged, this, &TunerEngine::onWorkerStatus);
    m_thread.start();
}

TunerEngine::~TunerEngine() {
    if (m_thread.isRunning()) {
        QMetaObject::invokeMethod(m_worker, &TunerWorker::stopCapture, Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
    }
}

QString TunerEngine::effectiveMode() const {
    if (m_trackIsDrums && m_mode == QLatin1String("song"))
        return QStringLiteral("chromatic");
    return m_mode;
}

void TunerEngine::setActive(bool active) {
    if (m_active == active)
        return;
    m_active = active;
    emit activeChanged();

    if (m_active) {
        if (!m_devicesLoaded)
            refreshInputDevices();
        rebuildTargetStrings();
        pushWorkerConfig();
        if (m_deviceIds.isEmpty()) {
            onWorkerStatus(QStringLiteral("No microphone detected."));
            resetReading();
            return;
        }
        const QByteArray devId = m_selectedDeviceId;
        QMetaObject::invokeMethod(m_worker, [w = m_worker, devId]() {
            w->startCapture(devId);
        }, Qt::QueuedConnection);
    } else {
        QMetaObject::invokeMethod(m_worker, &TunerWorker::stopCapture, Qt::QueuedConnection);
        resetReading();
        onWorkerStatus(QString());
    }
}

void TunerEngine::setMode(const QString &mode) {
    const QString normalized = mode == QLatin1String("chromatic")
        ? QStringLiteral("chromatic")
        : QStringLiteral("song");
    if (m_mode == normalized)
        return;
    m_mode = normalized;
    emit modeChanged();
    pushWorkerConfig();
    if (effectiveMode() == QLatin1String("chromatic") && m_closestStringIndex != -1) {
        m_closestStringIndex = -1;
        emit readingChanged();
    }
}

void TunerEngine::setSelectedDeviceIndex(int index) {
    if (m_deviceIds.isEmpty()) {
        if (m_selectedDeviceIndex != -1) {
            m_selectedDeviceIndex = -1;
            m_selectedDeviceId.clear();
            emit devicesChanged();
        }
        return;
    }
    const int clamped = qBound(0, index, static_cast<int>(m_deviceIds.size()) - 1);
    const QByteArray nextId = m_deviceIds[clamped];
    if (m_selectedDeviceIndex == clamped && m_selectedDeviceId == nextId)
        return;
    m_selectedDeviceIndex = clamped;
    m_selectedDeviceId = nextId;
    emit devicesChanged();

    if (m_active) {
        QMetaObject::invokeMethod(m_worker, [w = m_worker, nextId]() {
            w->startCapture(nextId);
        }, Qt::QueuedConnection);
    }
}

void TunerEngine::setTuning(const QVector<int> &tuning, int transposeSemitones, bool isDrums) {
    const bool drumChanged = (m_trackIsDrums != isDrums);
    if (m_baseTuning == tuning && m_transposeSemitones == transposeSemitones && !drumChanged)
        return;
    m_baseTuning = tuning;
    m_transposeSemitones = transposeSemitones;
    m_trackIsDrums = isDrums;
    rebuildTargetStrings();
    if (drumChanged)
        emit modeChanged();
    pushWorkerConfig();
}

void TunerEngine::refreshInputDevices() {
    m_devicesLoaded = true;
    const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
    const QAudioDevice defaultInput = QMediaDevices::defaultAudioInput();

    m_inputDevices.clear();
    m_deviceIds.clear();
    m_inputDevices.reserve(inputs.size());
    m_deviceIds.reserve(inputs.size());

    int nextIndex = -1;
    int defaultIndex = -1;
    for (int i = 0; i < inputs.size(); ++i) {
        const QAudioDevice &dev = inputs[i];
        const bool isDefault = !defaultInput.isNull() && dev.id() == defaultInput.id();
        if (isDefault)
            defaultIndex = i;
        if (!m_selectedDeviceId.isEmpty() && dev.id() == m_selectedDeviceId)
            nextIndex = i;
        m_deviceIds.append(dev.id());
        m_inputDevices.append(QVariantMap{
            {QStringLiteral("name"), dev.description()},
            {QStringLiteral("isDefault"), isDefault}
        });
    }

    if (nextIndex < 0 && !inputs.isEmpty())
        nextIndex = defaultIndex >= 0 ? defaultIndex : 0;

    m_selectedDeviceIndex = nextIndex;
    m_selectedDeviceId = (nextIndex >= 0 && nextIndex < m_deviceIds.size())
        ? m_deviceIds[nextIndex]
        : QByteArray();
    emit devicesChanged();

    if (m_active) {
        if (m_deviceIds.isEmpty()) {
            QMetaObject::invokeMethod(m_worker, &TunerWorker::stopCapture, Qt::QueuedConnection);
            onWorkerStatus(QStringLiteral("No microphone detected."));
        } else {
            const QByteArray devId = m_selectedDeviceId;
            QMetaObject::invokeMethod(m_worker, [w = m_worker, devId]() {
                w->startCapture(devId);
            }, Qt::QueuedConnection);
        }
    }
}

void TunerEngine::rebuildTargetStrings() {
    m_targetStrings.clear();
    m_targetMidiLowToHigh.clear();

    if (m_trackIsDrums || m_baseTuning.isEmpty()) {
        emit targetStringsChanged();
        return;
    }

    const QVector<int> shifted = transposedTuning(m_baseTuning, m_transposeSemitones);
    const int count = static_cast<int>(shifted.size());
    m_targetStrings.reserve(count);
    m_targetMidiLowToHigh.reserve(count);

    for (int i = count - 1; i >= 0; --i) {
        const int midi = shifted[i];
        const int stringNumber = i + 1;
        m_targetMidiLowToHigh.append(midi);
        m_targetStrings.append(QVariantMap{
            {QStringLiteral("stringNumber"), stringNumber},
            {QStringLiteral("noteName"), midiNoteName(midi)},
            {QStringLiteral("midiNote"), midi},
            {QStringLiteral("frequency"), midiToFrequency(static_cast<double>(midi))}
        });
    }
    emit targetStringsChanged();
}

void TunerEngine::pushWorkerConfig() {
    const QString mode = effectiveMode();
    const QVector<int> targets = m_targetMidiLowToHigh;
    QMetaObject::invokeMethod(m_worker, [w = m_worker, mode, targets]() {
        w->setConfig(mode, targets);
    }, Qt::QueuedConnection);
}

void TunerEngine::resetReading() {
    if (m_detectedFrequency == 0.0
        && m_detectedNote.isEmpty()
        && m_centsOffset == 0.0
        && !m_inTune
        && m_signalLevel == 0.0
        && m_closestStringIndex == -1) {
        return;
    }
    m_detectedFrequency = 0.0;
    m_detectedNote.clear();
    m_centsOffset = 0.0;
    m_inTune = false;
    m_signalLevel = 0.0;
    m_closestStringIndex = -1;
    emit readingChanged();
}

void TunerEngine::onWorkerReading(double frequency,
                                  const QString &note,
                                  double cents,
                                  bool inTune,
                                  double level,
                                  int closestStringIndex) {
    if (!m_active)
        return;
    const double clampedCents = std::clamp(cents, -50.0, 50.0);
    const double clampedLevel = std::clamp(level, 0.0, 1.0);
    if (qFuzzyCompare(m_detectedFrequency + 1.0, frequency + 1.0)
        && m_detectedNote == note
        && qFuzzyCompare(m_centsOffset + 100.0, clampedCents + 100.0)
        && m_inTune == inTune
        && qFuzzyCompare(m_signalLevel + 1.0, clampedLevel + 1.0)
        && m_closestStringIndex == closestStringIndex) {
        return;
    }
    m_detectedFrequency = frequency;
    m_detectedNote = note;
    m_centsOffset = clampedCents;
    m_inTune = inTune;
    m_signalLevel = clampedLevel;
    m_closestStringIndex = closestStringIndex;
    emit readingChanged();
}

void TunerEngine::onWorkerStatus(const QString &status) {
    if (m_statusMessage == status)
        return;
    m_statusMessage = status;
    emit statusChanged();
}

#include "tunerengine.moc"
