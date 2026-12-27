#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVector>

class TunerWorker;

class TunerEngine : public QObject {
    Q_OBJECT

public:
    explicit TunerEngine(QObject *parent = nullptr);
    ~TunerEngine() override;

    bool active() const { return m_active; }
    QString mode() const { return m_mode; }
    bool usingDrumFallback() const { return m_trackIsDrums && m_mode == QLatin1String("song"); }
    QVariantList inputDevices() const { return m_inputDevices; }
    int selectedDeviceIndex() const { return m_selectedDeviceIndex; }
    QVariantList targetStrings() const { return m_targetStrings; }
    double detectedFrequency() const { return m_detectedFrequency; }
    QString detectedNote() const { return m_detectedNote; }
    double centsOffset() const { return m_centsOffset; }
    bool inTune() const { return m_inTune; }
    double signalLevel() const { return m_signalLevel; }
    int closestStringIndex() const { return m_closestStringIndex; }
    QString statusMessage() const { return m_statusMessage; }
    bool hasSignal() const { return m_detectedFrequency > 0.0; }

    void setActive(bool active);
    void setMode(const QString &mode);
    void setSelectedDeviceIndex(int index);
    void setTuning(const QVector<int> &tuning, int transposeSemitones, bool isDrums);
    void refreshInputDevices();

signals:
    void activeChanged();
    void modeChanged();
    void devicesChanged();
    void targetStringsChanged();
    void readingChanged();
    void statusChanged();

private:
    void rebuildTargetStrings();
    void pushWorkerConfig();
    void resetReading();
    void onWorkerReading(double frequency,
                         const QString &note,
                         double cents,
                         bool inTune,
                         double level,
                         int closestStringIndex);
    void onWorkerStatus(const QString &status);
    QString effectiveMode() const;

    QThread m_thread;
    TunerWorker *m_worker = nullptr;

    bool m_active = false;
    QString m_mode = QStringLiteral("song");
    QVector<int> m_baseTuning;
    int m_transposeSemitones = 0;
    bool m_trackIsDrums = false;
    QVector<int> m_targetMidiLowToHigh;
    QVariantList m_targetStrings;

    QVariantList m_inputDevices;
    QVector<QByteArray> m_deviceIds;
    QByteArray m_selectedDeviceId;
    int m_selectedDeviceIndex = -1;
    bool m_devicesLoaded = false;

    double m_detectedFrequency = 0.0;
    QString m_detectedNote;
    double m_centsOffset = 0.0;
    bool m_inTune = false;
    double m_signalLevel = 0.0;
    int m_closestStringIndex = -1;
    QString m_statusMessage;
};
