#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

struct Note {
    int string = 0;
    int fret = 0;
    bool tie = false;
    bool dead = false;
    bool ghost = false;
    bool hammerOn = false;
    bool slide = false;
    int slideType = 0;
    bool bend = false;
    int bendValue = 0;
    bool vibrato = false;
    bool staccato = false;
    bool trill = false;
    bool grace = false;
    int accent = 0;
    QString harmonic;

    bool operator==(const Note &) const = default;
    QJsonObject toJson() const;
    static Note fromJson(const QJsonObject &obj);
};

struct Beat {
    int duration = 4;
    bool dotted = false;
    int tuplet = 0;
    bool rest = false;
    bool palmMute = false;
    bool letRing = false;
    bool tremoloPicking = false;
    bool tap = false;
    bool slap = false;
    bool pop = false;
    int pickStroke = 0;
    int brush = 0;
    QString text;
    QVector<Note> notes;

    bool operator==(const Beat &) const = default;
    QJsonObject toJson() const;
    static Beat fromJson(const QJsonObject &obj);
};

struct Measure {
    int tempo = 120;
    int timeSigNum = 4;
    int timeSigDen = 4;
    QString marker;
    bool repeatOpen = false;
    int repeatClose = 0;
    QVector<Beat> beats;

    bool operator==(const Measure &) const = default;
    QJsonObject toJson() const;
    static Measure fromJson(const QJsonObject &obj);
};

struct Track {
    QString name;
    int instrument = 30;
    bool isDrums = false;
    QVector<int> tuning;
    int capo = 0;
    double volume = 1.0;
    bool muted = false;
    bool solo = false;
    QVector<Measure> measures;

    bool operator==(const Track &) const = default;
    QJsonObject toJson() const;
    static Track fromJson(const QJsonObject &obj);
};

struct SyncPoint {
    int measureIndex = 0;
    double timeSec = 0.0;

    bool operator==(const SyncPoint &) const = default;
    QJsonObject toJson() const;
    static SyncPoint fromJson(const QJsonObject &obj);
};

struct PlaybackSettings {
    int activeTrackIndex = -1;
    int speedPercent = 100;
    int transposeSemitones = 0;
    QString audioSource = QStringLiteral("midi");
    bool metronomeEnabled = false;
    int countInBars = 0;
    bool loopEnabled = false;
    int loopStartMeasure = -1;
    int loopEndMeasure = -1;
    bool gradualSpeedupEnabled = false;
    int gradualStartPercent = 50;
    int gradualStepPercent = 5;
    int gradualTargetPercent = 100;

    bool operator==(const PlaybackSettings &) const = default;
    QJsonObject toJson() const;
    static PlaybackSettings fromJson(const QJsonObject &obj);
};

constexpr int kCurrentTabFormatVersion = 2;

struct TabDocument {
    QString id;
    QString title;
    QString artist;
    QString source = QStringLiteral("local");
    int formatVersion = kCurrentTabFormatVersion;
    bool isFavorite = false;
    bool isCustom = false;
    int songsterrSongId = 0;
    int songsterrRevisionId = 0;
    QString youtubeVideoId;
    QString audioCacheKey;
    bool hasAudioOffset = false;
    int audioOffsetMs = 0;
    PlaybackSettings playbackSettings;
    QVector<SyncPoint> syncPoints;
    QVector<Track> tracks;

    bool isValid() const { return !id.isEmpty(); }
    bool operator==(const TabDocument &) const = default;
    QJsonObject toJson() const;
    static TabDocument fromJson(const QJsonObject &obj);
};

struct TuningPreset {
    QString name;
    QString category;
    QVector<int> tuning;
};

QString midiNoteName(int midiNote);
QVector<TuningPreset> tuningPresets();
QVector<int> transposedTuning(const QVector<int> &tuning, int transposeSemitones);
QString tuningName(const QVector<int> &tuning);
QString tuningLabel(const QVector<int> &tuning, int transposeSemitones = 0);

TabDocument createBlankDocument(const QString &title,
                                const QString &artist,
                                int tempo,
                                int timeSigNum,
                                int timeSigDen,
                                int instrument,
                                const QVector<int> &tuning,
                                bool isDrums);

QVector<int> buildPlaybackMeasureOrder(const TabDocument &doc);
