#include "tabmodel.h"

#include <QJsonArray>
#include <QStringList>
#include <QUuid>
#include <algorithm>
#include <array>

namespace {

constexpr std::array<const char *, 12> kNoteNames = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

QString defaultTrackName(int instrument, bool isDrums) {
    if (isDrums)
        return QStringLiteral("Drums");
    if (instrument >= 32 && instrument <= 39)
        return QStringLiteral("Bass");
    if (instrument >= 0 && instrument <= 7)
        return QStringLiteral("Keys");
    return QStringLiteral("Guitar");
}

}

QJsonObject Note::toJson() const {
    QJsonObject obj{
        {QStringLiteral("string"), string},
        {QStringLiteral("fret"), fret},
        {QStringLiteral("tie"), tie},
        {QStringLiteral("ghost"), ghost},
        {QStringLiteral("hammerOn"), hammerOn},
        {QStringLiteral("slide"), slide},
        {QStringLiteral("bend"), bend},
        {QStringLiteral("vibrato"), vibrato}
    };
    if (dead)
        obj.insert(QStringLiteral("dead"), true);
    if (slideType != 0)
        obj.insert(QStringLiteral("slideType"), slideType);
    if (bendValue != 0)
        obj.insert(QStringLiteral("bendValue"), bendValue);
    if (staccato)
        obj.insert(QStringLiteral("staccato"), true);
    if (trill)
        obj.insert(QStringLiteral("trill"), true);
    if (grace)
        obj.insert(QStringLiteral("grace"), true);
    if (accent != 0)
        obj.insert(QStringLiteral("accent"), accent);
    if (!harmonic.isEmpty())
        obj.insert(QStringLiteral("harmonic"), harmonic);
    return obj;
}

Note Note::fromJson(const QJsonObject &obj) {
    Note n;
    n.string = obj.value(QStringLiteral("string")).toInt(0);
    n.fret = obj.value(QStringLiteral("fret")).toInt(0);
    n.tie = obj.value(QStringLiteral("tie")).toBool(false);
    n.dead = obj.value(QStringLiteral("dead")).toBool(false);
    n.ghost = obj.value(QStringLiteral("ghost")).toBool(false);
    n.hammerOn = obj.value(QStringLiteral("hammerOn")).toBool(false);
    n.slide = obj.value(QStringLiteral("slide")).toBool(false);
    n.slideType = obj.value(QStringLiteral("slideType")).toInt(n.slide ? 1 : 0);
    n.bend = obj.value(QStringLiteral("bend")).toBool(false);
    n.bendValue = obj.value(QStringLiteral("bendValue")).toInt(n.bend ? 100 : 0);
    n.vibrato = obj.value(QStringLiteral("vibrato")).toBool(false);
    n.staccato = obj.value(QStringLiteral("staccato")).toBool(false);
    n.trill = obj.value(QStringLiteral("trill")).toBool(false);
    n.grace = obj.value(QStringLiteral("grace")).toBool(false);
    n.accent = obj.value(QStringLiteral("accent")).toInt(0);
    n.harmonic = obj.value(QStringLiteral("harmonic")).toString();
    return n;
}

QJsonObject Beat::toJson() const {
    QJsonArray notesArr;
    for (const Note &n : notes)
        notesArr.append(n.toJson());
    QJsonObject obj{
        {QStringLiteral("duration"), duration},
        {QStringLiteral("dotted"), dotted},
        {QStringLiteral("tuplet"), tuplet},
        {QStringLiteral("rest"), rest},
        {QStringLiteral("palmMute"), palmMute},
        {QStringLiteral("notes"), notesArr}
    };
    if (letRing)
        obj.insert(QStringLiteral("letRing"), true);
    if (tremoloPicking)
        obj.insert(QStringLiteral("tremoloPicking"), true);
    if (tap)
        obj.insert(QStringLiteral("tap"), true);
    if (slap)
        obj.insert(QStringLiteral("slap"), true);
    if (pop)
        obj.insert(QStringLiteral("pop"), true);
    if (pickStroke != 0)
        obj.insert(QStringLiteral("pickStroke"), pickStroke);
    if (brush != 0)
        obj.insert(QStringLiteral("brush"), brush);
    if (!text.isEmpty())
        obj.insert(QStringLiteral("text"), text);
    return obj;
}

Beat Beat::fromJson(const QJsonObject &obj) {
    Beat b;
    b.duration = obj.value(QStringLiteral("duration")).toInt(4);
    b.dotted = obj.value(QStringLiteral("dotted")).toBool(false);
    b.tuplet = obj.value(QStringLiteral("tuplet")).toInt(0);
    b.rest = obj.value(QStringLiteral("rest")).toBool(false);
    b.palmMute = obj.value(QStringLiteral("palmMute")).toBool(false);
    b.letRing = obj.value(QStringLiteral("letRing")).toBool(false);
    b.tremoloPicking = obj.value(QStringLiteral("tremoloPicking")).toBool(false);
    b.tap = obj.value(QStringLiteral("tap")).toBool(false);
    b.slap = obj.value(QStringLiteral("slap")).toBool(false);
    b.pop = obj.value(QStringLiteral("pop")).toBool(false);
    b.pickStroke = obj.value(QStringLiteral("pickStroke")).toInt(0);
    b.brush = obj.value(QStringLiteral("brush")).toInt(0);
    b.text = obj.value(QStringLiteral("text")).toString();
    const QJsonArray notesArr = obj.value(QStringLiteral("notes")).toArray();
    b.notes.reserve(notesArr.size());
    for (const QJsonValue &v : notesArr)
        b.notes.append(Note::fromJson(v.toObject()));
    return b;
}

QJsonObject Measure::toJson() const {
    QJsonArray beatsArr;
    for (const Beat &b : beats)
        beatsArr.append(b.toJson());
    QJsonObject obj{
        {QStringLiteral("tempo"), tempo},
        {QStringLiteral("timeSigNum"), timeSigNum},
        {QStringLiteral("timeSigDen"), timeSigDen},
        {QStringLiteral("marker"), marker},
        {QStringLiteral("beats"), beatsArr}
    };
    if (repeatOpen)
        obj.insert(QStringLiteral("repeatOpen"), true);
    if (repeatClose > 0)
        obj.insert(QStringLiteral("repeatClose"), repeatClose);
    return obj;
}

Measure Measure::fromJson(const QJsonObject &obj) {
    Measure m;
    m.tempo = obj.value(QStringLiteral("tempo")).toInt(120);
    m.timeSigNum = obj.value(QStringLiteral("timeSigNum")).toInt(4);
    m.timeSigDen = obj.value(QStringLiteral("timeSigDen")).toInt(4);
    m.marker = obj.value(QStringLiteral("marker")).toString();
    m.repeatOpen = obj.value(QStringLiteral("repeatOpen")).toBool(false);
    m.repeatClose = obj.value(QStringLiteral("repeatClose")).toInt(0);
    const QJsonArray beatsArr = obj.value(QStringLiteral("beats")).toArray();
    m.beats.reserve(beatsArr.size());
    for (const QJsonValue &v : beatsArr)
        m.beats.append(Beat::fromJson(v.toObject()));
    return m;
}

QJsonObject Track::toJson() const {
    QJsonArray tuningArr;
    for (int midi : tuning)
        tuningArr.append(midi);
    QJsonArray measuresArr;
    for (const Measure &m : measures)
        measuresArr.append(m.toJson());
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("instrument"), instrument},
        {QStringLiteral("isDrums"), isDrums},
        {QStringLiteral("tuning"), tuningArr},
        {QStringLiteral("capo"), capo},
        {QStringLiteral("volume"), volume},
        {QStringLiteral("muted"), muted},
        {QStringLiteral("solo"), solo},
        {QStringLiteral("measures"), measuresArr}
    };
}

Track Track::fromJson(const QJsonObject &obj) {
    Track t;
    t.name = obj.value(QStringLiteral("name")).toString();
    t.instrument = obj.value(QStringLiteral("instrument")).toInt(30);
    t.isDrums = obj.value(QStringLiteral("isDrums")).toBool(false);
    const QJsonArray tuningArr = obj.value(QStringLiteral("tuning")).toArray();
    t.tuning.reserve(tuningArr.size());
    for (const QJsonValue &v : tuningArr)
        t.tuning.append(v.toInt());
    t.capo = obj.value(QStringLiteral("capo")).toInt(0);
    t.volume = obj.value(QStringLiteral("volume")).toDouble(1.0);
    t.muted = obj.value(QStringLiteral("muted")).toBool(false);
    t.solo = obj.value(QStringLiteral("solo")).toBool(false);
    const QJsonArray measuresArr = obj.value(QStringLiteral("measures")).toArray();
    t.measures.reserve(measuresArr.size());
    for (const QJsonValue &v : measuresArr)
        t.measures.append(Measure::fromJson(v.toObject()));
    return t;
}

QJsonObject SyncPoint::toJson() const {
    return {
        {QStringLiteral("measureIndex"), measureIndex},
        {QStringLiteral("timeSec"), timeSec}
    };
}

SyncPoint SyncPoint::fromJson(const QJsonObject &obj) {
    SyncPoint sp;
    sp.measureIndex = obj.value(QStringLiteral("measureIndex")).toInt(0);
    sp.timeSec = obj.value(QStringLiteral("timeSec")).toDouble(0.0);
    return sp;
}

QJsonObject PlaybackSettings::toJson() const {
    return {
        {QStringLiteral("activeTrackIndex"), activeTrackIndex},
        {QStringLiteral("speedPercent"), speedPercent},
        {QStringLiteral("transposeSemitones"), transposeSemitones},
        {QStringLiteral("audioSource"), audioSource},
        {QStringLiteral("metronomeEnabled"), metronomeEnabled},
        {QStringLiteral("countInBars"), countInBars},
        {QStringLiteral("loopEnabled"), loopEnabled},
        {QStringLiteral("loopStartMeasure"), loopStartMeasure},
        {QStringLiteral("loopEndMeasure"), loopEndMeasure},
        {QStringLiteral("gradualSpeedupEnabled"), gradualSpeedupEnabled},
        {QStringLiteral("gradualStartPercent"), gradualStartPercent},
        {QStringLiteral("gradualStepPercent"), gradualStepPercent},
        {QStringLiteral("gradualTargetPercent"), gradualTargetPercent}
    };
}

PlaybackSettings PlaybackSettings::fromJson(const QJsonObject &obj) {
    PlaybackSettings ps;
    ps.activeTrackIndex = obj.value(QStringLiteral("activeTrackIndex")).toInt(-1);
    ps.speedPercent = std::clamp(obj.value(QStringLiteral("speedPercent")).toInt(100), 25, 200);
    ps.transposeSemitones = std::clamp(obj.value(QStringLiteral("transposeSemitones")).toInt(0), -12, 12);
    const QString src = obj.value(QStringLiteral("audioSource")).toString(QStringLiteral("midi"));
    ps.audioSource = (src == QLatin1String("original")) ? QStringLiteral("original") : QStringLiteral("midi");
    ps.metronomeEnabled = obj.value(QStringLiteral("metronomeEnabled")).toBool(false);
    const int cib = obj.value(QStringLiteral("countInBars")).toInt(0);
    ps.countInBars = (cib == 1 || cib == 2) ? cib : 0;
    ps.loopEnabled = obj.value(QStringLiteral("loopEnabled")).toBool(false);
    ps.loopStartMeasure = obj.value(QStringLiteral("loopStartMeasure")).toInt(-1);
    ps.loopEndMeasure = obj.value(QStringLiteral("loopEndMeasure")).toInt(-1);
    ps.gradualSpeedupEnabled = obj.value(QStringLiteral("gradualSpeedupEnabled")).toBool(false);
    ps.gradualStartPercent = std::clamp(obj.value(QStringLiteral("gradualStartPercent")).toInt(50), 25, 200);
    ps.gradualStepPercent = std::clamp(obj.value(QStringLiteral("gradualStepPercent")).toInt(5), 1, 50);
    ps.gradualTargetPercent = std::clamp(obj.value(QStringLiteral("gradualTargetPercent")).toInt(100), ps.gradualStartPercent, 200);
    return ps;
}

QJsonObject TabDocument::toJson() const {
    QJsonArray syncArr;
    for (const SyncPoint &sp : syncPoints)
        syncArr.append(sp.toJson());
    QJsonArray tracksArr;
    for (const Track &t : tracks)
        tracksArr.append(t.toJson());
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("title"), title},
        {QStringLiteral("artist"), artist},
        {QStringLiteral("source"), source},
        {QStringLiteral("formatVersion"), formatVersion},
        {QStringLiteral("isFavorite"), isFavorite},
        {QStringLiteral("isCustom"), isCustom},
        {QStringLiteral("songsterrSongId"), songsterrSongId},
        {QStringLiteral("songsterrRevisionId"), songsterrRevisionId},
        {QStringLiteral("youtubeVideoId"), youtubeVideoId},
        {QStringLiteral("audioCacheKey"), audioCacheKey},
        {QStringLiteral("hasAudioOffset"), hasAudioOffset},
        {QStringLiteral("audioOffsetMs"), audioOffsetMs},
        {QStringLiteral("playbackSettings"), playbackSettings.toJson()},
        {QStringLiteral("syncPoints"), syncArr},
        {QStringLiteral("tracks"), tracksArr}
    };
}

TabDocument TabDocument::fromJson(const QJsonObject &obj) {
    TabDocument doc;
    doc.id = obj.value(QStringLiteral("id")).toString();
    doc.title = obj.value(QStringLiteral("title")).toString();
    doc.artist = obj.value(QStringLiteral("artist")).toString();
    doc.source = obj.value(QStringLiteral("source")).toString(QStringLiteral("local"));
    doc.formatVersion = obj.value(QStringLiteral("formatVersion")).toInt(1);
    doc.isFavorite = obj.value(QStringLiteral("isFavorite")).toBool(false);
    doc.isCustom = obj.value(QStringLiteral("isCustom")).toBool(false);
    doc.songsterrSongId = obj.value(QStringLiteral("songsterrSongId")).toInt(0);
    doc.songsterrRevisionId = obj.value(QStringLiteral("songsterrRevisionId")).toInt(0);
    doc.youtubeVideoId = obj.value(QStringLiteral("youtubeVideoId")).toString();
    doc.audioCacheKey = obj.value(QStringLiteral("audioCacheKey")).toString();
    doc.hasAudioOffset = obj.value(QStringLiteral("hasAudioOffset")).toBool(false);
    doc.audioOffsetMs = obj.value(QStringLiteral("audioOffsetMs")).toInt(0);
    if (obj.contains(QStringLiteral("playbackSettings")))
        doc.playbackSettings = PlaybackSettings::fromJson(obj.value(QStringLiteral("playbackSettings")).toObject());
    const QJsonArray syncArr = obj.value(QStringLiteral("syncPoints")).toArray();
    doc.syncPoints.reserve(syncArr.size());
    for (const QJsonValue &v : syncArr)
        doc.syncPoints.append(SyncPoint::fromJson(v.toObject()));
    const QJsonArray tracksArr = obj.value(QStringLiteral("tracks")).toArray();
    doc.tracks.reserve(tracksArr.size());
    for (const QJsonValue &v : tracksArr)
        doc.tracks.append(Track::fromJson(v.toObject()));
    return doc;
}

QString midiNoteName(int midiNote) {
    const int clamped = std::clamp(midiNote, 0, 127);
    const int octave = (clamped / 12) - 1;
    const int pitchClass = clamped % 12;
    return QString::fromLatin1(kNoteNames[static_cast<size_t>(pitchClass)]) + QString::number(octave);
}

QVector<TuningPreset> tuningPresets() {
    return {
        {QStringLiteral("Standard E"), QStringLiteral("Guitar"), {64, 59, 55, 50, 45, 40}},
        {QStringLiteral("Eb Standard"), QStringLiteral("Guitar"), {63, 58, 54, 49, 44, 39}},
        {QStringLiteral("D Standard"), QStringLiteral("Guitar"), {62, 57, 53, 48, 43, 38}},
        {QStringLiteral("Drop D"), QStringLiteral("Guitar"), {64, 59, 55, 50, 45, 38}},
        {QStringLiteral("Drop C"), QStringLiteral("Guitar"), {62, 57, 53, 48, 43, 36}},
        {QStringLiteral("7-String Standard"), QStringLiteral("Guitar"), {64, 59, 55, 50, 45, 40, 35}},
        {QStringLiteral("4-String Bass"), QStringLiteral("Bass"), {43, 38, 33, 28}},
        {QStringLiteral("5-String Bass"), QStringLiteral("Bass"), {43, 38, 33, 28, 23}}
    };
}

QVector<int> transposedTuning(const QVector<int> &tuning, int transposeSemitones) {
    QVector<int> result;
    result.reserve(tuning.size());
    for (int note : tuning)
        result.append(std::clamp(note + transposeSemitones, 0, 127));
    return result;
}

QString tuningName(const QVector<int> &tuning) {
    if (tuning.isEmpty())
        return {};
    for (const TuningPreset &preset : tuningPresets()) {
        if (preset.tuning == tuning)
            return preset.name;
    }
    QStringList names;
    names.reserve(tuning.size());
    for (qsizetype i = tuning.size() - 1; i >= 0; --i)
        names.append(midiNoteName(tuning[i]));
    return names.join(QLatin1Char(' '));
}

QString tuningLabel(const QVector<int> &tuning, int transposeSemitones) {
    if (tuning.isEmpty())
        return {};
    const QString baseName = tuningName(tuning);
    if (transposeSemitones == 0)
        return baseName;
    const QString shiftedName = tuningName(transposedTuning(tuning, transposeSemitones));
    const QString sign = transposeSemitones > 0 ? QStringLiteral("+") : QString();
    return QStringLiteral("%1 -> %2 (%3%4)")
        .arg(baseName, shiftedName, sign)
        .arg(transposeSemitones);
}

TabDocument createBlankDocument(const QString &title,
                                const QString &artist,
                                int tempo,
                                int timeSigNum,
                                int timeSigDen,
                                int instrument,
                                const QVector<int> &tuning,
                                bool isDrums) {
    TabDocument doc;
    doc.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    doc.title = title.trimmed().isEmpty() ? QStringLiteral("Untitled Tab") : title.trimmed();
    doc.artist = artist.trimmed();
    doc.source = QStringLiteral("local");
    doc.isFavorite = false;
    doc.isCustom = true;

    Track track;
    track.name = defaultTrackName(instrument, isDrums);
    track.instrument = isDrums ? 0 : std::clamp(instrument, 0, 127);
    track.isDrums = isDrums;
    track.tuning = isDrums ? QVector<int>{} : (tuning.isEmpty() ? QVector<int>{64, 59, 55, 50, 45, 40} : tuning);

    const int safeTempo = std::clamp(tempo, 20, 320);
    const int safeNum = std::clamp(timeSigNum, 1, 16);
    const int safeDen = (timeSigDen == 1 || timeSigDen == 2 || timeSigDen == 4 || timeSigDen == 8 || timeSigDen == 16)
        ? timeSigDen
        : 4;

    track.measures.reserve(4);
    for (int i = 0; i < 4; ++i) {
        Measure m;
        m.tempo = safeTempo;
        m.timeSigNum = safeNum;
        m.timeSigDen = safeDen;
        m.beats.reserve(safeNum);
        for (int b = 0; b < safeNum; ++b) {
            Beat beat;
            beat.duration = safeDen;
            beat.rest = true;
            m.beats.append(beat);
        }
        track.measures.append(m);
    }

    doc.tracks.append(track);
    return doc;
}

QVector<int> buildPlaybackMeasureOrder(const TabDocument &doc) {
    constexpr int kMaxExpandedMeasures = 4096;

    int measureCount = 0;
    for (const Track &t : doc.tracks)
        measureCount = std::max(measureCount, static_cast<int>(t.measures.size()));

    QVector<int> order;
    if (measureCount <= 0)
        return order;

    QVector<bool> repeatOpen(measureCount, false);
    QVector<int> repeatClose(measureCount, 0);
    for (int m = 0; m < measureCount; ++m) {
        for (const Track &t : doc.tracks) {
            if (m < t.measures.size()) {
                repeatOpen[m] = t.measures[m].repeatOpen;
                repeatClose[m] = t.measures[m].repeatClose;
                break;
            }
        }
    }

    QVector<int> remainingRepeats(measureCount, -1);
    int repeatStart = 0;
    int m = 0;
    while (m < measureCount && order.size() < kMaxExpandedMeasures) {
        if (repeatOpen[m])
            repeatStart = m;

        order.append(m);

        if (repeatClose[m] > 0) {
            const int totalPlays = std::max(2, repeatClose[m]);
            if (remainingRepeats[m] < 0)
                remainingRepeats[m] = totalPlays - 1;

            if (remainingRepeats[m] > 0) {
                --remainingRepeats[m];
                for (int i = repeatStart; i < m; ++i)
                    remainingRepeats[i] = -1;
                m = repeatStart;
                continue;
            }

            remainingRepeats[m] = -1;
            repeatStart = m + 1;
        }
        ++m;
    }

    return order;
}
