#include "midiengine.h"

#include <fluidsynth.h>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QFile>
#include <QIODevice>
#include <QMediaDevices>
#include <QMetaObject>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr int kSampleRate = 44100;
constexpr int kChannels = 2;
constexpr int kRenderBlockFrames = 256;
constexpr int kMidiChannels = 64;
constexpr int kDrumChannel = 9;
constexpr int kPitchBendCenter = 8192;
constexpr int kPitchBendMax = 16383;
constexpr int kPitchBendRangeSemitones = 12;
constexpr double kTwoPi = 6.28318530717958647692;
const QString kSoundFontPath = QStringLiteral("/usr/share/soundfonts/FluidR3_GM.sf2");

double bendSemitonesForNote(const Note &note) {
    if (!note.bend)
        return 0.0;
    const int effectiveValue = note.bendValue > 0 ? note.bendValue : 100;
    return static_cast<double>(effectiveValue) / 50.0;
}

int pitchBendValueForSemitones(double semitones) {
    const double normalized = semitones / static_cast<double>(kPitchBendRangeSemitones);
    const int offset = static_cast<int>(std::lround(normalized * static_cast<double>(kPitchBendCenter)));
    return qBound(0, kPitchBendCenter + offset, kPitchBendMax);
}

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

int defaultDrumMidiNote(int lane) {
    switch (lane) {
    case 0: return 49;
    case 1: return 51;
    case 2: return 42;
    case 3: return 38;
    case 4: return 45;
    case 5: return 36;
    default: return 38;
    }
}

struct ScheduledNote {
    double startQn = 0.0;
    double endQn = 0.0;
    int trackIndex = 0;
    int baseMidi = 60;
    int velocity = 96;
    bool isDrums = false;
    double bendSemitones = 0.0;
};

struct ActiveVoice {
    int channel = 0;
    int midiNote = 60;
    double startQn = 0.0;
    double endQn = 0.0;
    bool isDrums = false;
    double bendSemitones = 0.0;
    double bendRampQn = 0.0;
};

struct MeasureTimeline {
    int sourceMeasureIndex = 0;
    double startQn = 0.0;
    double endQn = 4.0;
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

struct TrackRuntime {
    int channel = 0;
    int bendChannel = -1;
    int instrument = 0;
    bool isDrums = false;
    double volume = 1.0;
    bool muted = false;
    bool solo = false;
};

struct ClickState {
    bool active = false;
    bool accent = false;
    int sampleIndex = 0;
    int totalSamples = 0;
};

}

QString gmInstrumentName(int program, bool isDrums) {
    if (isDrums)
        return QStringLiteral("Drums");

    static const char *const kNames[128] = {
        "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano",
        "Electric Piano 1", "Electric Piano 2", "Harpsichord", "Clavinet",
        "Celesta", "Glockenspiel", "Music Box", "Vibraphone",
        "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
        "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
        "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
        "Acoustic Guitar (Nylon)", "Acoustic Guitar (Steel)", "Electric Guitar (Jazz)", "Electric Guitar (Clean)",
        "Electric Guitar (Muted)", "Overdriven Guitar", "Distortion Guitar", "Guitar Harmonics",
        "Acoustic Bass", "Electric Bass (Finger)", "Electric Bass (Pick)", "Fretless Bass",
        "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
        "Violin", "Viola", "Cello", "Contrabass",
        "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani",
        "String Ensemble 1", "String Ensemble 2", "Synth Strings 1", "Synth Strings 2",
        "Choir Aahs", "Voice Oohs", "Synth Choir", "Orchestra Hit",
        "Trumpet", "Trombone", "Tuba", "Muted Trumpet",
        "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
        "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
        "Oboe", "English Horn", "Bassoon", "Clarinet",
        "Piccolo", "Flute", "Recorder", "Pan Flute",
        "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
        "Lead 1 (Square)", "Lead 2 (Sawtooth)", "Lead 3 (Calliope)", "Lead 4 (Chiff)",
        "Lead 5 (Charang)", "Lead 6 (Voice)", "Lead 7 (Fifths)", "Lead 8 (Bass + Lead)",
        "Pad 1 (New Age)", "Pad 2 (Warm)", "Pad 3 (Polysynth)", "Pad 4 (Choir)",
        "Pad 5 (Bowed)", "Pad 6 (Metallic)", "Pad 7 (Halo)", "Pad 8 (Sweep)",
        "FX 1 (Rain)", "FX 2 (Soundtrack)", "FX 3 (Crystal)", "FX 4 (Atmosphere)",
        "FX 5 (Brightness)", "FX 6 (Goblins)", "FX 7 (Echoes)", "FX 8 (Sci-Fi)",
        "Sitar", "Banjo", "Shamisen", "Koto",
        "Kalimba", "Bagpipe", "Fiddle", "Shanai",
        "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock",
        "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
        "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet",
        "Telephone Ring", "Helicopter", "Applause", "Gunshot"
    };

    const int clamped = qBound(0, program, 127);
    return QString::fromLatin1(kNames[clamped]);
}

class MidiWorker : public QObject {
    Q_OBJECT

public:
    explicit MidiWorker(QObject *parent = nullptr);
    ~MidiWorker() override;

    qint64 renderFrames(float *interleavedOut, qint64 maxFrames);

public slots:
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
    void shutdown();

signals:
    void playingChanged(bool playing);
    void playheadUpdated(int measureIndex, int beatIndex);
    void countInUpdated(bool active, int currentBeat, int totalBeats);
    void speedPercentUpdated(int percent);
    void playbackFinished();
    void errorOccurred(const QString &message);

private:
    class AudioStreamDevice : public QIODevice {
    public:
        explicit AudioStreamDevice(MidiWorker *worker, QObject *parent = nullptr)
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
        MidiWorker *m_worker = nullptr;
    };

    bool ensureSynthInitialized();
    bool ensureAudioSinkStarted();
    void stopAudioSink();
    void rebuildTimeline();
    void configureSynthChannels();
    void applyTrackMixToSynth();
    void allNotesOff(bool pitchedOnly = false);
    void resetPlaybackCursorsForPosition(double qn);
    int measureIndexAtQn(double qn) const;
    int firstSlotForMeasure(int measureIndex) const;
    int loopEndSlotForMeasure(int startSlot, int endMeasureIndex) const;
    void emitPlayheadForQn(double qn, bool force = false);
    void triggerClick(bool accent);
    void mixClick(float *interleaved, int frameCount);
    void finishPlaybackOnEnd();

    fluid_settings_t *m_settings = nullptr;
    fluid_synth_t *m_synth = nullptr;
    int m_soundfontId = -1;
    QAudioSink *m_audioSink = nullptr;
    AudioStreamDevice *m_streamDevice = nullptr;

    TabDocument m_doc;
    int m_activeTrackIndex = 0;
    QVector<MeasureTimeline> m_measures;
    QVector<QVector<TrackBeatSpan>> m_trackBeats;
    QVector<ScheduledNote> m_notes;
    QVector<TrackRuntime> m_tracks;
    double m_totalQn = 0.0;

    bool m_playing = false;
    double m_positionQn = 0.0;
    int m_nextNoteCursor = 0;
    QVector<ActiveVoice> m_activeVoices;

    int m_speedPercent = 100;
    int m_transposeSemitones = 0;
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
    int m_nextMetronomeBeatInMeasure = 0;
    int m_nextMetronomeMeasure = 0;
    ClickState m_click;

    int m_lastEmittedMeasure = -1;
    int m_lastEmittedBeat = -1;
    int m_samplesSincePlayheadEmit = 0;

    QVector<float> m_leftBuf;
    QVector<float> m_rightBuf;
};

MidiWorker::MidiWorker(QObject *parent)
    : QObject(parent)
    , m_leftBuf(kRenderBlockFrames, 0.0f)
    , m_rightBuf(kRenderBlockFrames, 0.0f) {}

MidiWorker::~MidiWorker() {
    shutdown();
}

void MidiWorker::shutdown() {
    m_playing = false;
    stopAudioSink();
    if (m_synth) {
        delete_fluid_synth(m_synth);
        m_synth = nullptr;
    }
    if (m_settings) {
        delete_fluid_settings(m_settings);
        m_settings = nullptr;
    }
    m_soundfontId = -1;
}

bool MidiWorker::ensureSynthInitialized() {
    if (m_synth)
        return true;

    if (!QFile::exists(kSoundFontPath)) {
        emit errorOccurred(
            QStringLiteral("SoundFont not found at %1. Install soundfont-fluid to enable MIDI playback.")
                .arg(kSoundFontPath));
        return false;
    }

    m_settings = new_fluid_settings();
    if (!m_settings) {
        emit errorOccurred(QStringLiteral("Failed to initialize FluidSynth settings."));
        return false;
    }

    fluid_settings_setnum(m_settings, "synth.sample-rate", static_cast<double>(kSampleRate));
    fluid_settings_setnum(m_settings, "synth.gain", 0.55);
    fluid_settings_setint(m_settings, "synth.polyphony", 256);
    fluid_settings_setint(m_settings, "synth.midi-channels", kMidiChannels);
    fluid_settings_setint(m_settings, "synth.reverb.active", 1);
    fluid_settings_setint(m_settings, "synth.chorus.active", 0);

    m_synth = new_fluid_synth(m_settings);
    if (!m_synth) {
        delete_fluid_settings(m_settings);
        m_settings = nullptr;
        emit errorOccurred(QStringLiteral("Failed to create FluidSynth synthesizer."));
        return false;
    }

    m_soundfontId = fluid_synth_sfload(m_synth, kSoundFontPath.toUtf8().constData(), 1);
    if (m_soundfontId == FLUID_FAILED) {
        delete_fluid_synth(m_synth);
        delete_fluid_settings(m_settings);
        m_synth = nullptr;
        m_settings = nullptr;
        emit errorOccurred(QStringLiteral("Failed to load SoundFont at %1.").arg(kSoundFontPath));
        return false;
    }

    configureSynthChannels();
    return true;
}

bool MidiWorker::ensureAudioSinkStarted() {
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

void MidiWorker::stopAudioSink() {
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

void MidiWorker::setDocument(const TabDocument &doc, int activeTrackIndex) {
    const bool wasPlaying = m_playing;
    m_playing = false;
    m_inCountIn = false;
    allNotesOff();
    stopAudioSink();

    m_doc = doc;
    m_activeTrackIndex = activeTrackIndex;
    m_positionQn = 0.0;
    m_lastEmittedMeasure = -1;
    m_lastEmittedBeat = -1;
    m_click = ClickState{};

    rebuildTimeline();
    configureSynthChannels();
    resetPlaybackCursorsForPosition(0.0);

    if (wasPlaying)
        emit playingChanged(false);
    emit countInUpdated(false, 0, 0);
}

void MidiWorker::setActiveTrackIndex(int index) {
    m_activeTrackIndex = index;
    emitPlayheadForQn(m_positionQn, true);
}

void MidiWorker::setTrackMix(int trackIndex, double volume, bool muted, bool solo) {
    if (trackIndex < 0 || trackIndex >= m_tracks.size())
        return;
    m_tracks[trackIndex].volume = qBound(0.0, volume, 1.0);
    m_tracks[trackIndex].muted = muted;
    m_tracks[trackIndex].solo = solo;
    applyTrackMixToSynth();
}

void MidiWorker::setSpeedPercent(int percent) {
    m_speedPercent = qBound(25, percent, 200);
}

void MidiWorker::setTransposeSemitones(int semitones) {
    const int clamped = qBound(-12, semitones, 12);
    if (m_transposeSemitones == clamped)
        return;
    m_transposeSemitones = clamped;
    if (m_playing)
        allNotesOff(true);
}

void MidiWorker::setMetronomeEnabled(bool enabled) {
    m_metronomeEnabled = enabled;
}

void MidiWorker::setCountInBars(int bars) {
    m_countInBars = (bars == 1 || bars == 2) ? bars : 0;
}

void MidiWorker::setLoopState(bool enabled, int startMeasure, int endMeasure) {
    m_loopEnabled = enabled;
    m_loopStartMeasure = startMeasure;
    m_loopEndMeasure = endMeasure;
}

void MidiWorker::setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent) {
    m_gradualSpeedupEnabled = enabled;
    m_gradualStartPercent = qBound(25, startPercent, 200);
    m_gradualStepPercent = qBound(1, stepPercent, 50);
    m_gradualTargetPercent = qBound(m_gradualStartPercent, targetPercent, 200);
}

void MidiWorker::play() {
    if (m_playing || m_measures.isEmpty())
        return;

    if (!ensureSynthInitialized()) {
        emit playingChanged(false);
        return;
    }

    const int loopStartSlot = m_loopEnabled ? firstSlotForMeasure(m_loopStartMeasure) : -1;
    const int loopEndSlot = (m_loopEnabled && loopStartSlot >= 0) ? loopEndSlotForMeasure(loopStartSlot, m_loopEndMeasure) : -1;
    if (loopStartSlot >= 0 && loopEndSlot >= loopStartSlot) {
        const double loopStartQn = m_measures[loopStartSlot].startQn;
        const double loopEndQn = m_measures[loopEndSlot].endQn;
        if (m_positionQn < loopStartQn || m_positionQn >= loopEndQn) {
            m_positionQn = loopStartQn;
            resetPlaybackCursorsForPosition(m_positionQn);
        }
    } else if (m_positionQn >= m_totalQn) {
        m_positionQn = 0.0;
        resetPlaybackCursorsForPosition(0.0);
    }

    if (m_countInBars > 0) {
        const int startMeasure = measureIndexAtQn(m_positionQn);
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
    emitPlayheadForQn(m_positionQn, true);
}

void MidiWorker::pause() {
    if (!m_playing)
        return;
    m_playing = false;
    m_inCountIn = false;
    allNotesOff();
    stopAudioSink();
    emit countInUpdated(false, 0, 0);
    emit playingChanged(false);
}

void MidiWorker::stop() {
    const bool wasPlaying = m_playing;
    m_playing = false;
    m_inCountIn = false;
    allNotesOff();
    stopAudioSink();

    const int loopStartSlot = m_loopEnabled ? firstSlotForMeasure(m_loopStartMeasure) : -1;
    const int targetSlot = loopStartSlot >= 0 ? loopStartSlot : 0;
    m_positionQn = m_measures.isEmpty() ? 0.0 : m_measures[targetSlot].startQn;
    resetPlaybackCursorsForPosition(m_positionQn);

    emit countInUpdated(false, 0, 0);
    if (wasPlaying)
        emit playingChanged(false);
    emitPlayheadForQn(m_positionQn, true);
}

void MidiWorker::seekTo(int measureIndex, int beatIndex) {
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

    allNotesOff();
    m_positionQn = targetQn;
    m_inCountIn = false;
    resetPlaybackCursorsForPosition(m_positionQn);
    emit countInUpdated(false, 0, 0);
    emitPlayheadForQn(m_positionQn, true);
}

void MidiWorker::rebuildTimeline() {
    m_measures.clear();
    m_trackBeats.clear();
    m_notes.clear();
    m_tracks.clear();
    m_totalQn = 0.0;

    const QVector<int> order = buildPlaybackMeasureOrder(m_doc);
    if (order.isEmpty())
        return;

    m_measures.resize(order.size());
    int lastTempo = 120;
    int lastNum = 4;
    int lastDen = 4;
    double cursorQn = 0.0;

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
        m_measures[slotIdx] = MeasureTimeline{srcMeasure, cursorQn, cursorQn + measureLenQn, tempo, num, den};
        cursorQn += measureLenQn;
    }
    m_totalQn = cursorQn;

    m_tracks.resize(m_doc.tracks.size());
    m_trackBeats.resize(m_doc.tracks.size());

    int nextChannel = 0;
    bool usedDefaultDrumCh = false;

    for (int ti = 0; ti < m_doc.tracks.size(); ++ti) {
        const Track &track = m_doc.tracks[ti];
        int ch = 0;
        if (track.isDrums && !usedDefaultDrumCh) {
            ch = kDrumChannel;
            usedDefaultDrumCh = true;
        } else {
            if (nextChannel == kDrumChannel)
                ++nextChannel;
            ch = nextChannel % kMidiChannels;
            ++nextChannel;
            if (nextChannel == kDrumChannel)
                ++nextChannel;
        }

        m_tracks[ti] = TrackRuntime{
            ch,
            -1,
            qBound(0, track.instrument, 127),
            track.isDrums,
            qBound(0.0, track.volume, 1.0),
            track.muted,
            track.solo
        };

        QHash<int, int> lastNoteIndexByString;

        for (int slotIdx = 0; slotIdx < m_measures.size(); ++slotIdx) {
            const MeasureTimeline &mt = m_measures[slotIdx];
            const int mi = mt.sourceMeasureIndex;
            if (mi < 0 || mi >= track.measures.size())
                continue;
            const Measure &meas = track.measures[mi];
            double beatOffset = 0.0;
            const double measureLen = mt.endQn - mt.startQn;

            for (int bi = 0; bi < meas.beats.size(); ++bi) {
                const Beat &beat = meas.beats[bi];
                const double durQn = beatDurationQn(beat);
                const double beatStart = mt.startQn + beatOffset;
                const double beatEnd = qMin(mt.endQn, beatStart + durQn);
                beatOffset += durQn;

                m_trackBeats[ti].append(TrackBeatSpan{slotIdx, mi, bi, beatStart, beatEnd});

                if (beatStart >= mt.endQn - 1e-6)
                    continue;

                if (beat.rest || beat.notes.isEmpty()) {
                    lastNoteIndexByString.clear();
                    continue;
                }

                QHash<int, int> currentNoteIndexByString;

                for (const Note &note : beat.notes) {
                    const double effectiveDur = qMax(0.05, beatEnd - beatStart);
                    double gate = 0.95;
                    if (note.dead)
                        gate = 0.25;
                    else if (note.staccato)
                        gate = 0.45;
                    else if (beat.palmMute)
                        gate = 0.55;
                    else if (beat.letRing)
                        gate = 1.6;

                    if (note.tie && lastNoteIndexByString.contains(note.string)) {
                        const int prevIdx = lastNoteIndexByString.value(note.string);
                        if (prevIdx >= 0 && prevIdx < m_notes.size()) {
                            m_notes[prevIdx].endQn = beatStart + effectiveDur * gate;
                            currentNoteIndexByString.insert(note.string, prevIdx);
                            continue;
                        }
                    }

                    int baseMidi = 60;
                    if (track.isDrums) {
                        baseMidi = note.fret > 0 ? note.fret : defaultDrumMidiNote(note.string);
                    } else {
                        const int openMidi = (note.string >= 0 && note.string < track.tuning.size())
                            ? track.tuning[note.string]
                            : 60;
                        baseMidi = openMidi + track.capo + note.fret;
                    }

                    int velocity = 96;
                    if (note.dead)
                        velocity = 60;
                    else if (note.ghost)
                        velocity = 52;
                    else if (beat.palmMute)
                        velocity = 78;
                    else if (note.hammerOn || note.slide)
                        velocity = 84;
                    if (note.accent == 2)
                        velocity = qMin(127, velocity + 24);
                    else if (note.accent == 1)
                        velocity = qMin(127, velocity + 14);

                    const int noteIdx = static_cast<int>(m_notes.size());
                    m_notes.append(ScheduledNote{
                        beatStart,
                        beatStart + effectiveDur * gate,
                        ti,
                        qBound(0, baseMidi, 127),
                        velocity,
                        track.isDrums,
                        track.isDrums ? 0.0 : bendSemitonesForNote(note)
                    });
                    currentNoteIndexByString.insert(note.string, noteIdx);
                }

                lastNoteIndexByString = currentNoteIndexByString;
            }

            if (beatOffset < measureLen - 1e-6 && meas.beats.isEmpty())
                lastNoteIndexByString.clear();
        }
    }

    for (TrackRuntime &tr : m_tracks) {
        if (tr.isDrums)
            continue;
        if (nextChannel == kDrumChannel)
            ++nextChannel;
        if (nextChannel < kMidiChannels) {
            tr.bendChannel = nextChannel;
            ++nextChannel;
        }
    }

    std::stable_sort(m_notes.begin(), m_notes.end(), [](const ScheduledNote &a, const ScheduledNote &b) {
        return a.startQn < b.startQn;
    });
}

void MidiWorker::configureSynthChannels() {
    if (!m_synth)
        return;

    auto configureMelodicChannel = [this](int channel, int instrument) {
        fluid_synth_set_channel_type(m_synth, channel, CHANNEL_TYPE_MELODIC);
        fluid_synth_bank_select(m_synth, channel, 0);
        fluid_synth_program_change(m_synth, channel, instrument);
        fluid_synth_cc(m_synth, channel, 10, 64);
        fluid_synth_pitch_wheel_sens(m_synth, channel, kPitchBendRangeSemitones);
        fluid_synth_pitch_bend(m_synth, channel, kPitchBendCenter);
    };

    fluid_synth_system_reset(m_synth);
    for (const TrackRuntime &tr : m_tracks) {
        if (tr.isDrums) {
            fluid_synth_set_channel_type(m_synth, tr.channel, CHANNEL_TYPE_DRUM);
            fluid_synth_bank_select(m_synth, tr.channel, 128);
            fluid_synth_program_change(m_synth, tr.channel, 0);
            fluid_synth_cc(m_synth, tr.channel, 10, 64);
        } else {
            configureMelodicChannel(tr.channel, tr.instrument);
            if (tr.bendChannel >= 0)
                configureMelodicChannel(tr.bendChannel, tr.instrument);
        }
    }
    applyTrackMixToSynth();
}

void MidiWorker::applyTrackMixToSynth() {
    if (!m_synth)
        return;

    bool anySolo = false;
    for (const TrackRuntime &tr : m_tracks) {
        if (tr.solo) {
            anySolo = true;
            break;
        }
    }

    for (const TrackRuntime &tr : m_tracks) {
        const bool audible = anySolo ? tr.solo : !tr.muted;
        const int ccVol = audible ? qBound(0, static_cast<int>(std::lround(tr.volume * 127.0)), 127) : 0;
        fluid_synth_cc(m_synth, tr.channel, 7, ccVol);
        if (tr.bendChannel >= 0)
            fluid_synth_cc(m_synth, tr.bendChannel, 7, ccVol);
    }
}

void MidiWorker::allNotesOff(bool pitchedOnly) {
    if (!m_synth)
        return;

    if (pitchedOnly) {
        for (int i = m_activeVoices.size() - 1; i >= 0; --i) {
            const ActiveVoice &v = m_activeVoices[i];
            if (!v.isDrums) {
                fluid_synth_noteoff(m_synth, v.channel, v.midiNote);
                m_activeVoices.removeAt(i);
            }
        }
        for (const TrackRuntime &tr : m_tracks) {
            if (!tr.isDrums) {
                fluid_synth_all_notes_off(m_synth, tr.channel);
                fluid_synth_pitch_bend(m_synth, tr.channel, kPitchBendCenter);
                if (tr.bendChannel >= 0) {
                    fluid_synth_all_notes_off(m_synth, tr.bendChannel);
                    fluid_synth_pitch_bend(m_synth, tr.bendChannel, kPitchBendCenter);
                }
            }
        }
        return;
    }

    for (const ActiveVoice &v : m_activeVoices)
        fluid_synth_noteoff(m_synth, v.channel, v.midiNote);
    m_activeVoices.clear();
    fluid_synth_all_notes_off(m_synth, -1);
    for (const TrackRuntime &tr : m_tracks) {
        if (!tr.isDrums) {
            fluid_synth_pitch_bend(m_synth, tr.channel, kPitchBendCenter);
            if (tr.bendChannel >= 0)
                fluid_synth_pitch_bend(m_synth, tr.bendChannel, kPitchBendCenter);
        }
    }
}

void MidiWorker::resetPlaybackCursorsForPosition(double qn) {
    auto it = std::lower_bound(
        m_notes.begin(),
        m_notes.end(),
        qn - 1e-6,
        [](const ScheduledNote &note, double target) { return note.startQn < target; });
    m_nextNoteCursor = static_cast<int>(std::distance(m_notes.begin(), it));

    if (m_measures.isEmpty())
        return;

    const int mi = measureIndexAtQn(qn);
    const MeasureTimeline &mt = m_measures[mi];
    const double beatStep = 4.0 / static_cast<double>(qMax(1, mt.timeSigDen));
    const double rel = qMax(0.0, qn - mt.startQn);
    int beatIdx = static_cast<int>(std::ceil((rel - 1e-6) / beatStep));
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
}

int MidiWorker::measureIndexAtQn(double qn) const {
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

int MidiWorker::firstSlotForMeasure(int measureIndex) const {
    if (m_measures.isEmpty())
        return -1;
    const int clamped = qMax(0, measureIndex);
    for (int i = 0; i < m_measures.size(); ++i) {
        if (m_measures[i].sourceMeasureIndex == clamped)
            return i;
    }
    return static_cast<int>(m_measures.size()) - 1;
}

int MidiWorker::loopEndSlotForMeasure(int startSlot, int endMeasureIndex) const {
    if (m_measures.isEmpty() || startSlot < 0 || startSlot >= m_measures.size())
        return -1;
    for (int i = startSlot; i < m_measures.size(); ++i) {
        if (m_measures[i].sourceMeasureIndex == endMeasureIndex)
            return i;
    }
    return firstSlotForMeasure(endMeasureIndex);
}

void MidiWorker::emitPlayheadForQn(double qn, bool force) {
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

void MidiWorker::triggerClick(bool accent) {
    m_click.active = true;
    m_click.accent = accent;
    m_click.sampleIndex = 0;
    m_click.totalSamples = accent ? (kSampleRate * 28 / 1000) : (kSampleRate * 20 / 1000);
}

void MidiWorker::mixClick(float *interleaved, int frameCount) {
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

void MidiWorker::finishPlaybackOnEnd() {
    m_playing = false;
    allNotesOff();
    m_positionQn = 0.0;
    resetPlaybackCursorsForPosition(0.0);
    QMetaObject::invokeMethod(this, [this]() {
        stopAudioSink();
        emit playingChanged(false);
        emit playbackFinished();
    }, Qt::QueuedConnection);
}

qint64 MidiWorker::renderFrames(float *interleavedOut, qint64 maxFrames) {
    if (!m_synth || !m_playing || m_measures.isEmpty()) {
        std::memset(interleavedOut, 0, static_cast<size_t>(maxFrames * kChannels) * sizeof(float));
        return maxFrames;
    }

    qint64 framesDone = 0;

    while (framesDone < maxFrames) {
        const int blockFrames = static_cast<int>(qMin<qint64>(kRenderBlockFrames, maxFrames - framesDone));
        float *outPtr = interleavedOut + framesDone * kChannels;

        if (!m_playing) {
            std::memset(outPtr, 0, static_cast<size_t>(blockFrames * kChannels) * sizeof(float));
            framesDone += blockFrames;
            continue;
        }

        if (m_inCountIn) {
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

        const int curMeasure = measureIndexAtQn(m_positionQn);
        const MeasureTimeline &mt = m_measures[curMeasure];
        const double effectiveBpm = static_cast<double>(qMax(20, mt.tempo)) * (static_cast<double>(m_speedPercent) / 100.0);
        const double blockQn = (effectiveBpm / 60.0) * (static_cast<double>(blockFrames) / static_cast<double>(kSampleRate));
        double targetQn = m_positionQn + blockQn;

        const int loopStartSlot = (m_loopEnabled && m_loopStartMeasure >= 0 && m_loopEndMeasure >= m_loopStartMeasure)
            ? firstSlotForMeasure(m_loopStartMeasure)
            : -1;
        const int loopEndSlot = loopStartSlot >= 0
            ? loopEndSlotForMeasure(loopStartSlot, m_loopEndMeasure)
            : -1;
        const bool loopActive = loopStartSlot >= 0 && loopEndSlot >= loopStartSlot;
        const double boundaryQn = loopActive ? m_measures[loopEndSlot].endQn : m_totalQn;

        for (int i = m_activeVoices.size() - 1; i >= 0; --i) {
            if (m_activeVoices[i].endQn <= targetQn) {
                fluid_synth_noteoff(m_synth, m_activeVoices[i].channel, m_activeVoices[i].midiNote);
                m_activeVoices.removeAt(i);
            }
        }

        while (m_nextNoteCursor < m_notes.size() && m_notes[m_nextNoteCursor].startQn < targetQn && m_notes[m_nextNoteCursor].startQn < boundaryQn) {
            const ScheduledNote &sn = m_notes[m_nextNoteCursor];
            ++m_nextNoteCursor;

            if (sn.trackIndex < 0 || sn.trackIndex >= m_tracks.size())
                continue;
            const TrackRuntime &tr = m_tracks[sn.trackIndex];
            const int midiNote = sn.isDrums
                ? sn.baseMidi
                : qBound(0, sn.baseMidi + m_transposeSemitones, 127);

            const bool isBend = !sn.isDrums && sn.bendSemitones > 0.0;
            const int ch = (isBend && tr.bendChannel >= 0) ? tr.bendChannel : tr.channel;
            if (isBend) {
                fluid_synth_pitch_bend(m_synth, ch, kPitchBendCenter);
            } else if (!sn.isDrums && tr.bendChannel < 0) {
                const bool otherBendActive = std::any_of(
                    m_activeVoices.begin(),
                    m_activeVoices.end(),
                    [ch](const ActiveVoice &v) { return v.channel == ch && v.bendSemitones > 0.0; });
                if (!otherBendActive)
                    fluid_synth_pitch_bend(m_synth, ch, kPitchBendCenter);
            }

            fluid_synth_noteon(m_synth, ch, midiNote, sn.velocity);
            const double rampQn = isBend ? qBound(0.02, (sn.endQn - sn.startQn) * 0.35, 0.35) : 0.0;
            m_activeVoices.append(ActiveVoice{ch, midiNote, sn.startQn, sn.endQn, sn.isDrums, sn.bendSemitones, rampQn});
        }

        const double evalQn = m_positionQn + blockQn * 0.5;
        for (const ActiveVoice &v : m_activeVoices) {
            if (v.bendSemitones <= 0.0)
                continue;
            const double elapsed = qMax(0.0, evalQn - v.startQn);
            const double progress = v.bendRampQn > 0.0 ? qBound(0.0, elapsed / v.bendRampQn, 1.0) : 1.0;
            fluid_synth_pitch_bend(m_synth, v.channel, pitchBendValueForSemitones(v.bendSemitones * progress));
        }

        while (m_nextMetronomeQn < targetQn && m_nextMetronomeQn < boundaryQn) {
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
            } else {
                break;
            }
        }

        fluid_synth_write_float(m_synth, blockFrames, m_leftBuf.data(), 0, 1, m_rightBuf.data(), 0, 1);
        for (int i = 0; i < blockFrames; ++i) {
            outPtr[i * 2] = m_leftBuf[i];
            outPtr[i * 2 + 1] = m_rightBuf[i];
        }
        mixClick(outPtr, blockFrames);

        if (targetQn >= boundaryQn) {
            if (loopActive) {
                allNotesOff();
                const double overshoot = targetQn - boundaryQn;
                const double loopStartQn = m_measures[loopStartSlot].startQn;
                m_positionQn = loopStartQn + overshoot;
                resetPlaybackCursorsForPosition(loopStartQn);

                if (m_gradualSpeedupEnabled && m_speedPercent < m_gradualTargetPercent) {
                    m_speedPercent = qMin(m_gradualTargetPercent, m_speedPercent + m_gradualStepPercent);
                    emit speedPercentUpdated(m_speedPercent);
                }
                emitPlayheadForQn(m_positionQn, true);
            } else {
                finishPlaybackOnEnd();
            }
        } else {
            m_positionQn = targetQn;
            m_samplesSincePlayheadEmit += blockFrames;
            if (m_samplesSincePlayheadEmit >= 1024) {
                m_samplesSincePlayheadEmit = 0;
                emitPlayheadForQn(m_positionQn);
            }
        }

        framesDone += blockFrames;
    }

    return framesDone;
}

MidiEngine::MidiEngine(QObject *parent)
    : QObject(parent)
    , m_worker(new MidiWorker()) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);

    connect(m_worker, &MidiWorker::playingChanged, this, &MidiEngine::playingChanged);
    connect(m_worker, &MidiWorker::playheadUpdated, this, &MidiEngine::playheadUpdated);
    connect(m_worker, &MidiWorker::countInUpdated, this, &MidiEngine::countInUpdated);
    connect(m_worker, &MidiWorker::speedPercentUpdated, this, &MidiEngine::speedPercentUpdated);
    connect(m_worker, &MidiWorker::playbackFinished, this, &MidiEngine::playbackFinished);
    connect(m_worker, &MidiWorker::errorOccurred, this, &MidiEngine::errorOccurred);

    m_thread.start();
}

MidiEngine::~MidiEngine() {
    if (m_thread.isRunning()) {
        QMetaObject::invokeMethod(m_worker, &MidiWorker::shutdown, Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
    }
}

void MidiEngine::setDocument(const TabDocument &doc, int activeTrackIndex) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, doc, activeTrackIndex]() { worker->setDocument(doc, activeTrackIndex); },
        Qt::QueuedConnection);
}

void MidiEngine::setActiveTrackIndex(int index) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, index]() { worker->setActiveTrackIndex(index); },
        Qt::QueuedConnection);
}

void MidiEngine::setTrackMix(int trackIndex, double volume, bool muted, bool solo) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, trackIndex, volume, muted, solo]() {
            worker->setTrackMix(trackIndex, volume, muted, solo);
        },
        Qt::QueuedConnection);
}

void MidiEngine::setSpeedPercent(int percent) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, percent]() { worker->setSpeedPercent(percent); },
        Qt::QueuedConnection);
}

void MidiEngine::setTransposeSemitones(int semitones) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, semitones]() { worker->setTransposeSemitones(semitones); },
        Qt::QueuedConnection);
}

void MidiEngine::setMetronomeEnabled(bool enabled) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled]() { worker->setMetronomeEnabled(enabled); },
        Qt::QueuedConnection);
}

void MidiEngine::setCountInBars(int bars) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, bars]() { worker->setCountInBars(bars); },
        Qt::QueuedConnection);
}

void MidiEngine::setLoopState(bool enabled, int startMeasure, int endMeasure) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled, startMeasure, endMeasure]() {
            worker->setLoopState(enabled, startMeasure, endMeasure);
        },
        Qt::QueuedConnection);
}

void MidiEngine::setGradualSpeedup(bool enabled, int startPercent, int stepPercent, int targetPercent) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, enabled, startPercent, stepPercent, targetPercent]() {
            worker->setGradualSpeedup(enabled, startPercent, stepPercent, targetPercent);
        },
        Qt::QueuedConnection);
}

void MidiEngine::play() {
    QMetaObject::invokeMethod(m_worker, &MidiWorker::play, Qt::QueuedConnection);
}

void MidiEngine::pause() {
    QMetaObject::invokeMethod(m_worker, &MidiWorker::pause, Qt::QueuedConnection);
}

void MidiEngine::stop() {
    QMetaObject::invokeMethod(m_worker, &MidiWorker::stop, Qt::QueuedConnection);
}

void MidiEngine::seekTo(int measureIndex, int beatIndex) {
    QMetaObject::invokeMethod(
        m_worker,
        [worker = m_worker, measureIndex, beatIndex]() { worker->seekTo(measureIndex, beatIndex); },
        Qt::QueuedConnection);
}

#include "midiengine.moc"
