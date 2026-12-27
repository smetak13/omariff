#include "gpimporter.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMap>
#include <QMetaObject>
#include <QRegularExpression>
#include <QUuid>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <zip.h>

namespace {

constexpr qsizetype kMaxGpFileBytes = 64 * 1024 * 1024;
constexpr int kMaxMeasures = 10000;
constexpr int kMaxTracks = 128;
constexpr int kMaxBeatsPerVoice = 1024;

int mapDrumMidiToLane(int midiNote) {
    switch (midiNote) {
    case 49:
    case 52:
    case 55:
    case 57:
        return 0;
    case 51:
    case 53:
    case 59:
        return 1;
    case 42:
    case 44:
    case 46:
        return 2;
    case 37:
    case 38:
    case 39:
    case 40:
        return 3;
    case 41:
    case 43:
    case 45:
    case 47:
    case 48:
    case 50:
        return 4;
    case 35:
    case 36:
        return 5;
    default:
        break;
    }
    if (midiNote <= 36)
        return 5;
    if (midiNote <= 40)
        return 3;
    if (midiNote <= 50)
        return 4;
    return 1;
}

int mapGpifDrumElementToMidi(int element, int variation) {
    switch (element) {
    case 0:
        return 36;
    case 1:
        return variation == 1 ? 37 : 38;
    case 5:
        return 41;
    case 6:
        return 43;
    case 7:
        return 45;
    case 8:
        return 47;
    case 9:
        return 48;
    case 10:
        if (variation == 2)
            return 46;
        if (variation == 1)
            return 44;
        return 42;
    case 11:
        return 49;
    case 12:
        return 57;
    case 13:
        return 55;
    case 14:
        return 52;
    case 15:
        return variation == 1 ? 53 : 51;
    case 16:
        return 59;
    default:
        return 38;
    }
}

int gpDurationByteToDenominator(qint8 d) {
    switch (d) {
    case -2:
        return 1;
    case -1:
        return 2;
    case 0:
        return 4;
    case 1:
        return 8;
    case 2:
        return 16;
    case 3:
    case 4:
        return 32;
    default:
        return 4;
    }
}

int gpifNoteValueToDenominator(const QString &value) {
    if (value == QLatin1String("Whole"))
        return 1;
    if (value == QLatin1String("Half"))
        return 2;
    if (value == QLatin1String("Quarter"))
        return 4;
    if (value == QLatin1String("Eighth"))
        return 8;
    if (value == QLatin1String("16th"))
        return 16;
    if (value == QLatin1String("32nd") || value == QLatin1String("64th"))
        return 32;
    return 4;
}

int sanitizeTimeSigDen(int den) {
    if (den == 1 || den == 2 || den == 4 || den == 8 || den == 16 || den == 32)
        return den;
    return 4;
}

void finalizeDocument(TabDocument &doc, const QString &filePath) {
    doc.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    doc.source = QStringLiteral("imported");
    doc.isCustom = true;
    doc.isFavorite = false;
    doc.title = doc.title.trimmed();
    doc.artist = doc.artist.trimmed();
    if (doc.title.isEmpty())
        doc.title = QFileInfo(filePath).completeBaseName();
    if (doc.title.isEmpty())
        doc.title = QStringLiteral("Imported Tab");

    for (int i = 0; i < doc.tracks.size(); ++i) {
        Track &track = doc.tracks[i];
        track.name = track.name.trimmed();
        if (track.name.isEmpty())
            track.name = track.isDrums ? QStringLiteral("Drums") : QStringLiteral("Track %1").arg(i + 1);
        track.instrument = track.isDrums ? 0 : std::clamp(track.instrument, 0, 127);
        track.volume = std::clamp(track.volume, 0.0, 1.0);
        if (track.isDrums) {
            track.tuning.clear();
        } else if (track.tuning.isEmpty()) {
            track.tuning = {64, 59, 55, 50, 45, 40};
        }
        for (Measure &m : track.measures) {
            m.tempo = std::clamp(m.tempo, 20, 320);
            m.timeSigNum = std::clamp(m.timeSigNum, 1, 32);
            m.timeSigDen = sanitizeTimeSigDen(m.timeSigDen);
            if (m.beats.isEmpty()) {
                Beat rest;
                rest.duration = m.timeSigDen;
                rest.rest = true;
                m.beats.append(rest);
            }
        }
    }
}

QString decodeGpString(const char *data, qsizetype len) {
    if (len <= 0)
        return {};
    const QByteArray raw(data, len);
    const QString utf8 = QString::fromUtf8(raw);
    if (!utf8.contains(QChar::ReplacementCharacter))
        return utf8;
    return QString::fromLatin1(raw);
}

class GpBinaryReader {
public:
    explicit GpBinaryReader(const QByteArray &data)
        : m_data(data) {}

    bool ok() const { return m_ok; }
    qsizetype remaining() const { return m_ok ? (m_data.size() - m_pos) : 0; }
    void fail() { m_ok = false; }

    bool skip(qsizetype count) {
        if (!m_ok || count < 0 || m_pos + count > m_data.size()) {
            m_ok = false;
            return false;
        }
        m_pos += count;
        return true;
    }

    quint8 readUInt8() {
        if (!m_ok || m_pos + 1 > m_data.size()) {
            m_ok = false;
            return 0;
        }
        return static_cast<quint8>(m_data[m_pos++]);
    }

    qint8 readInt8() {
        return static_cast<qint8>(readUInt8());
    }

    bool readBool() {
        return readUInt8() != 0;
    }

    qint16 readInt16() {
        if (!m_ok || m_pos + 2 > m_data.size()) {
            m_ok = false;
            return 0;
        }
        const quint16 v = static_cast<quint16>(static_cast<quint8>(m_data[m_pos]))
            | (static_cast<quint16>(static_cast<quint8>(m_data[m_pos + 1])) << 8);
        m_pos += 2;
        return static_cast<qint16>(v);
    }

    qint32 readInt32() {
        if (!m_ok || m_pos + 4 > m_data.size()) {
            m_ok = false;
            return 0;
        }
        const quint32 v = static_cast<quint32>(static_cast<quint8>(m_data[m_pos]))
            | (static_cast<quint32>(static_cast<quint8>(m_data[m_pos + 1])) << 8)
            | (static_cast<quint32>(static_cast<quint8>(m_data[m_pos + 2])) << 16)
            | (static_cast<quint32>(static_cast<quint8>(m_data[m_pos + 3])) << 24);
        m_pos += 4;
        return static_cast<qint32>(v);
    }

    QString readByteSizeString(int fixedSize) {
        const quint8 len = readUInt8();
        if (!m_ok || fixedSize < 0 || m_pos + fixedSize > m_data.size()) {
            m_ok = false;
            return {};
        }
        const qsizetype actualLen = std::min<qsizetype>(len, fixedSize);
        const QString s = decodeGpString(m_data.constData() + m_pos, actualLen);
        m_pos += fixedSize;
        return s;
    }

    QString readIntByteSizeString() {
        const qint32 totalLen = readInt32();
        if (!m_ok || totalLen < 0 || m_pos + totalLen > m_data.size()) {
            m_ok = false;
            return {};
        }
        if (totalLen == 0)
            return {};
        const quint8 strLen = readUInt8();
        const qsizetype bodyLen = totalLen - 1;
        const qsizetype actualLen = std::min<qsizetype>(strLen, bodyLen);
        const QString s = decodeGpString(m_data.constData() + m_pos, actualLen);
        m_pos += bodyLen;
        return s;
    }

    QString readIntSizeString() {
        const qint32 len = readInt32();
        if (!m_ok || len < 0 || m_pos + len > m_data.size()) {
            m_ok = false;
            return {};
        }
        const QString s = decodeGpString(m_data.constData() + m_pos, len);
        m_pos += len;
        return s;
    }

private:
    const QByteArray &m_data;
    qsizetype m_pos = 0;
    bool m_ok = true;
};

struct GpMidiChannel {
    int instrument = 25;
    double volume = 1.0;
};

struct GpMeasureHeader {
    int timeSigNum = 4;
    int timeSigDen = 4;
    QString marker;
    bool repeatOpen = false;
    int repeatClose = 0;
};

int parseGpVersion(const QString &header) {
    static const QRegularExpression rx(QStringLiteral(R"(v(\d+)\.(\d+))"));
    const QRegularExpressionMatch match = rx.match(header);
    if (!match.hasMatch())
        return 0;
    return match.captured(1).toInt() * 100 + match.captured(2).toInt();
}

int readGpBend(GpBinaryReader &r) {
    r.readInt8();
    const qint32 bendVal = r.readInt32();
    const qint32 points = r.readInt32();
    if (points < 0 || points > 1000) {
        r.fail();
        return 100;
    }
    r.skip(static_cast<qsizetype>(points) * 9);
    return bendVal > 0 ? std::clamp<int>(bendVal, 25, 300) : 100;
}

int mapGpSlideFlags(int raw, bool isBitmask) {
    if (isBitmask) {
        if (raw & 0x02)
            return 2;
        if (raw & 0x01)
            return 1;
        if (raw & 0x10)
            return 3;
        if (raw & 0x20)
            return 4;
        if (raw & 0x04)
            return 5;
        if (raw & 0x08)
            return 6;
        return 0;
    }
    switch (raw) {
    case 1: return 1;
    case 2: return 2;
    case -1: return 3;
    case -2: return 4;
    case 3: return 5;
    case 4: return 6;
    default: return 0;
    }
}

QString mapGpHarmonicType(int harmonicType) {
    switch (harmonicType) {
    case 1: return QStringLiteral("N.H.");
    case 2: return QStringLiteral("A.H.");
    case 3: return QStringLiteral("T.H.");
    case 4: return QStringLiteral("P.H.");
    case 5: return QStringLiteral("S.H.");
    default: return {};
    }
}

void skipGpChord(GpBinaryReader &r, int version) {
    const bool newFormat = r.readBool();
    if (!newFormat) {
        r.readIntByteSizeString();
        const qint32 firstFret = r.readInt32();
        if (firstFret != 0)
            r.skip(6 * 4);
        return;
    }

    if (version < 400) {
        r.skip(1 + 3 + 4 * 5 + 1);
        r.readByteSizeString(20);
        r.skip(2 + 4 * 4 + 6 * 4 + 4 + 2 * 4 * 3 + 7 + 1);
    } else {
        r.skip(1 + 3 + 3 + 4 * 2 + 1);
        r.readByteSizeString(22);
        r.skip(2 + 3 + 4 + 7 * 4 + 1 + 5 * 3 + 7 + 1 + 7 + 1);
    }
}

void readGpBeatEffects(GpBinaryReader &r, int version, Beat &beat, bool &beatVibrato) {
    const quint8 flags1 = r.readUInt8();
    const quint8 flags2 = (version >= 400) ? r.readUInt8() : 0;

    if (flags1 & 0x02)
        beatVibrato = true;

    if (flags1 & 0x20) {
        const quint8 tsp = r.readUInt8();
        if (tsp == 1)
            beat.tap = true;
        else if (tsp == 2)
            beat.slap = true;
        else if (tsp == 3)
            beat.pop = true;
        if (version < 400)
            r.readInt32();
    }

    if (flags2 & 0x04)
        readGpBend(r);

    if (flags1 & 0x40) {
        const quint8 down = r.readUInt8();
        const quint8 up = r.readUInt8();
        if (down > 0)
            beat.brush = 1;
        else if (up > 0)
            beat.brush = 2;
    }

    if (flags2 & 0x02) {
        const qint8 pick = r.readInt8();
        if (pick == 2)
            beat.pickStroke = 1;
        else if (pick == 1)
            beat.pickStroke = 2;
    }
}

void readGpMixTableChange(GpBinaryReader &r, int version, int &currentTempo) {
    r.readInt8();
    if (version >= 500) {
        r.skip(12);
        if (version == 500)
            r.skip(3);
        else
            r.skip(4);
    }

    const qint8 volume = r.readInt8();
    const qint8 balance = r.readInt8();
    const qint8 chorus = r.readInt8();
    const qint8 reverb = r.readInt8();
    const qint8 phaser = r.readInt8();
    const qint8 tremolo = r.readInt8();

    if (version >= 500)
        r.readIntByteSizeString();

    const qint32 tempo = r.readInt32();

    if (volume >= 0)
        r.readInt8();
    if (balance >= 0)
        r.readInt8();
    if (chorus >= 0)
        r.readInt8();
    if (reverb >= 0)
        r.readInt8();
    if (phaser >= 0)
        r.readInt8();
    if (tremolo >= 0)
        r.readInt8();

    if (tempo >= 0) {
        r.readInt8();
        if (version >= 510)
            r.readBool();
        currentTempo = std::clamp<int>(tempo, 20, 320);
    }

    if (version >= 400)
        r.readUInt8();
    if (version >= 500)
        r.readUInt8();
    if (version >= 510) {
        r.readIntByteSizeString();
        r.readIntByteSizeString();
    }
}

void readGpNoteEffects(GpBinaryReader &r, int version, Note &note, Beat &beat) {
    const quint8 flags1 = r.readUInt8();
    const quint8 flags2 = (version >= 400) ? r.readUInt8() : 0;

    if (flags1 & 0x01) {
        note.bend = true;
        note.bendValue = readGpBend(r);
    }

    if (flags1 & 0x10) {
        r.skip(version >= 500 ? 5 : 4);
        note.grace = true;
    }

    if (flags2 & 0x04) {
        r.readInt8();
        beat.tremoloPicking = true;
    }

    if (flags2 & 0x08) {
        const qint8 slideVal = r.readInt8();
        const int st = mapGpSlideFlags(slideVal, version >= 500);
        note.slideType = st != 0 ? st : 1;
        note.slide = true;
    }

    if (flags2 & 0x10) {
        const qint8 harmonicType = r.readInt8();
        note.harmonic = mapGpHarmonicType(harmonicType);
        if (version >= 500) {
            if (harmonicType == 2)
                r.skip(3);
            else if (harmonicType == 3)
                r.skip(1);
        }
    }

    if (flags2 & 0x20) {
        r.skip(2);
        note.trill = true;
    }

    if (flags1 & 0x02)
        note.hammerOn = true;
    if (flags1 & 0x08)
        beat.letRing = true;
    if (version < 400 && (flags1 & 0x04)) {
        note.slide = true;
        note.slideType = 1;
    }
    if (flags2 & 0x01)
        note.staccato = true;
    if (flags2 & 0x02)
        beat.palmMute = true;
    if (flags2 & 0x40)
        note.vibrato = true;
}

Note readGpNote(GpBinaryReader &r, int version, int stringIndex, bool isDrums, Beat &beat) {
    Note note;
    note.string = stringIndex;

    const quint8 flags = r.readUInt8();
    note.ghost = (flags & 0x04) != 0;
    if (flags & 0x40)
        note.accent = 1;
    if (version >= 500 && (flags & 0x02))
        note.accent = 2;

    quint8 noteType = 1;
    if (flags & 0x20)
        noteType = r.readUInt8();

    if (version < 500 && (flags & 0x01))
        r.skip(2);

    if (flags & 0x10)
        r.readInt8();

    qint8 fret = 0;
    if (flags & 0x20)
        fret = r.readInt8();

    if (flags & 0x80)
        r.skip(2);

    if (version >= 500 && (flags & 0x01))
        r.skip(8);

    if (version >= 500)
        r.readUInt8();

    if (flags & 0x08)
        readGpNoteEffects(r, version, note, beat);

    if (noteType == 2)
        note.tie = true;
    else if (noteType == 3)
        note.dead = true;

    if (isDrums) {
        const int midi = std::clamp<int>(fret, 0, 127);
        note.fret = midi;
        note.string = mapDrumMidiToLane(midi);
    } else {
        note.fret = std::clamp<int>(fret, 0, 30);
    }
    return note;
}

QVector<Beat> readGpVoice(GpBinaryReader &r, int version, int stringCount, bool isDrums, int &currentTempo) {
    QVector<Beat> beats;
    const qint32 beatCount = r.readInt32();
    if (!r.ok() || beatCount < 0 || beatCount > kMaxBeatsPerVoice) {
        r.fail();
        return beats;
    }

    beats.reserve(beatCount);
    for (int b = 0; b < beatCount && r.ok(); ++b) {
        Beat beat;
        const quint8 flags = r.readUInt8();
        beat.dotted = (flags & 0x01) != 0;

        quint8 status = 1;
        if (flags & 0x40)
            status = r.readUInt8();

        const qint8 durationByte = r.readInt8();
        beat.duration = gpDurationByteToDenominator(durationByte);

        if (flags & 0x20) {
            const qint32 tuplet = r.readInt32();
            if (tuplet == 3)
                beat.tuplet = 3;
        }

        if (flags & 0x02)
            skipGpChord(r, version);

        if (flags & 0x04) {
            const QString txt = r.readIntByteSizeString().trimmed();
            if (!txt.isEmpty()) {
                beat.text = txt;
                static const QRegularExpression pmRx(QStringLiteral(R"(\b(?:p\.?\s*m\.?|palm\s*mut\w*)\b)"), QRegularExpression::CaseInsensitiveOption);
                static const QRegularExpression lrRx(QStringLiteral(R"(\blet\s+ring\b)"), QRegularExpression::CaseInsensitiveOption);
                if (pmRx.match(txt).hasMatch())
                    beat.palmMute = true;
                if (lrRx.match(txt).hasMatch())
                    beat.letRing = true;
            }
        }

        bool beatVibrato = false;
        if (flags & 0x08)
            readGpBeatEffects(r, version, beat, beatVibrato);

        if (flags & 0x10)
            readGpMixTableChange(r, version, currentTempo);

        const quint8 stringFlags = r.readUInt8();
        for (int s = 6; s >= 0 && r.ok(); --s) {
            if ((stringFlags & (1u << s)) != 0) {
                const int stringIndex = 6 - s;
                if (stringIndex < stringCount) {
                    Note note = readGpNote(r, version, stringIndex, isDrums, beat);
                    if (beatVibrato)
                        note.vibrato = true;
                    beat.notes.append(note);
                } else {
                    Beat unusedBeat;
                    readGpNote(r, version, 0, isDrums, unusedBeat);
                }
            }
        }

        if (version >= 500) {
            const qint16 flags2 = r.readInt16();
            if (flags2 & 0x0800)
                r.readUInt8();
        }

        if (status == 0 || status == 2 || beat.notes.isEmpty()) {
            beat.rest = true;
            beat.notes.clear();
        }
        beats.append(beat);
    }

    return beats;
}

std::optional<TabDocument> parseGpBinary(const QByteArray &data, const QString &filePath, QString *errorOut) {
    GpBinaryReader r(data);
    const QString versionHeader = r.readByteSizeString(30);
    const int version = parseGpVersion(versionHeader);
    if (!r.ok() || version < 300 || version >= 600) {
        if (errorOut)
            *errorOut = QStringLiteral("Unsupported or corrupted Guitar Pro file header.");
        return std::nullopt;
    }

    TabDocument doc;
    doc.title = r.readIntByteSizeString();
    r.readIntByteSizeString();
    doc.artist = r.readIntByteSizeString();
    r.readIntByteSizeString();
    if (version >= 500) {
        r.readIntByteSizeString();
        r.readIntByteSizeString();
    } else {
        r.readIntByteSizeString();
    }
    r.readIntByteSizeString();
    r.readIntByteSizeString();
    r.readIntByteSizeString();

    const qint32 noticeCount = r.readInt32();
    if (!r.ok() || noticeCount < 0 || noticeCount > 10000) {
        if (errorOut)
            *errorOut = QStringLiteral("Corrupted Guitar Pro notice block.");
        return std::nullopt;
    }
    for (int i = 0; i < noticeCount && r.ok(); ++i)
        r.readIntByteSizeString();

    if (version < 500)
        r.readBool();

    if (version >= 400) {
        r.readInt32();
        for (int i = 0; i < 5 && r.ok(); ++i) {
            r.readInt32();
            r.readIntSizeString();
        }
    }

    if (version >= 510)
        r.skip(19);

    if (version >= 500) {
        r.skip(4 * 7 + 2);
        for (int i = 0; i < 10 && r.ok(); ++i)
            r.readIntByteSizeString();
    }

    if (version >= 500)
        r.readIntByteSizeString();

    int baseTempo = std::clamp<int>(r.readInt32(), 20, 320);

    if (version >= 510)
        r.readBool();

    if (version < 400) {
        r.readInt32();
    } else if (version < 500) {
        r.readInt32();
        r.readInt8();
    } else {
        r.readInt8();
        r.readInt32();
    }

    QVector<GpMidiChannel> channels(64);
    for (int i = 0; i < 64 && r.ok(); ++i) {
        const qint32 instrument = r.readInt32();
        const quint8 volume = r.readUInt8();
        r.skip(7);
        channels[i].instrument = std::clamp<int>(instrument, 0, 127);
        channels[i].volume = (volume <= 16)
            ? std::clamp(volume / 16.0, 0.0, 1.0)
            : std::clamp(volume / 127.0, 0.0, 1.0);
    }

    if (version >= 500)
        r.skip(19 * 2 + 4);

    const qint32 measureCount = r.readInt32();
    const qint32 trackCount = r.readInt32();
    if (!r.ok() || measureCount < 0 || measureCount > kMaxMeasures || trackCount <= 0 || trackCount > kMaxTracks) {
        if (errorOut)
            *errorOut = QStringLiteral("Invalid measure or track count in Guitar Pro file.");
        return std::nullopt;
    }

    QVector<GpMeasureHeader> headers;
    headers.reserve(measureCount);
    int lastNum = 4;
    int lastDen = 4;
    for (int m = 0; m < measureCount && r.ok(); ++m) {
        if (version >= 500 && m > 0)
            r.skip(1);

        GpMeasureHeader h;
        h.timeSigNum = lastNum;
        h.timeSigDen = lastDen;

        const quint8 flags = r.readUInt8();
        if (flags & 0x01) {
            h.timeSigNum = std::clamp<int>(r.readInt8(), 1, 32);
            lastNum = h.timeSigNum;
        }
        if (flags & 0x02) {
            h.timeSigDen = sanitizeTimeSigDen(r.readInt8());
            lastDen = h.timeSigDen;
        }
        if (flags & 0x04)
            h.repeatOpen = true;
        if (flags & 0x08)
            h.repeatClose = std::clamp<int>(r.readInt8(), 1, 99);

        if (version >= 500) {
            if (flags & 0x20) {
                h.marker = r.readIntByteSizeString();
                r.skip(4);
            }
            if (flags & 0x10)
                r.readUInt8();
        } else {
            if (flags & 0x10)
                r.readUInt8();
            if (flags & 0x20) {
                h.marker = r.readIntByteSizeString();
                r.skip(4);
            }
        }

        if (flags & 0x40)
            r.skip(2);

        if (version >= 500) {
            if (flags & 0x03)
                r.skip(4);
            if ((flags & 0x10) == 0)
                r.skip(1);
            r.readUInt8();
        }

        headers.append(h);
    }

    QVector<int> trackStringCounts;
    trackStringCounts.reserve(trackCount);
    doc.tracks.reserve(trackCount);

    for (int t = 0; t < trackCount && r.ok(); ++t) {
        if (version >= 500 && (t == 0 || version == 500))
            r.skip(1);

        Track track;
        const quint8 flags1 = r.readUInt8();
        track.name = r.readByteSizeString(40);
        const qint32 stringCount = std::clamp<int>(r.readInt32(), 1, 7);
        trackStringCounts.append(stringCount);

        QVector<int> tuning;
        tuning.reserve(stringCount);
        for (int s = 0; s < 7 && r.ok(); ++s) {
            const qint32 pitch = r.readInt32();
            if (s < stringCount)
                tuning.append(std::clamp<int>(pitch, 0, 127));
        }

        const qint32 port = r.readInt32();
        const qint32 channel = r.readInt32();
        r.readInt32();
        r.readInt32();
        track.capo = std::clamp<int>(r.readInt32(), 0, 24);
        r.skip(4);

        if (version >= 500) {
            r.skip(2 + 1 + 1 + 1 + 12 + 12);
            r.skip(12);
            if (version == 500) {
                r.skip(3);
            } else {
                r.skip(4);
                r.skip(4);
                r.readIntByteSizeString();
                r.readIntByteSizeString();
            }
        }

        track.isDrums = (flags1 & 0x01) != 0 || channel == 10;
        const int chIndex = (port - 1) * 16 + (channel - 1);
        if (chIndex >= 0 && chIndex < channels.size()) {
            track.instrument = channels[chIndex].instrument;
            track.volume = channels[chIndex].volume;
        }
        if (!track.isDrums)
            track.tuning = tuning;

        track.measures.reserve(measureCount);
        doc.tracks.append(track);
    }

    if (version >= 500)
        r.skip(version == 500 ? 2 : 1);

    if (!r.ok()) {
        if (errorOut)
            *errorOut = QStringLiteral("Failed to parse Guitar Pro track headers.");
        return std::nullopt;
    }

    int currentTempo = baseTempo;
    for (int m = 0; m < measureCount && r.ok(); ++m) {
        const GpMeasureHeader &header = headers[m];
        for (int t = 0; t < trackCount && r.ok(); ++t) {
            Measure measure;
            measure.tempo = currentTempo;
            measure.timeSigNum = header.timeSigNum;
            measure.timeSigDen = header.timeSigDen;
            measure.marker = header.marker;
            measure.repeatOpen = header.repeatOpen;
            measure.repeatClose = header.repeatClose;

            const bool isDrums = doc.tracks[t].isDrums;
            const int stringCount = trackStringCounts[t];
            QVector<Beat> voice0 = readGpVoice(r, version, stringCount, isDrums, currentTempo);
            if (version >= 500) {
                QVector<Beat> voice1 = readGpVoice(r, version, stringCount, isDrums, currentTempo);
                r.readUInt8();
                const bool v0Empty = std::all_of(voice0.begin(), voice0.end(), [](const Beat &b) {
                    return b.rest || b.notes.isEmpty();
                });
                if (v0Empty && !voice1.isEmpty())
                    voice0 = std::move(voice1);
            }

            measure.tempo = currentTempo;
            measure.beats = std::move(voice0);
            doc.tracks[t].measures.append(std::move(measure));
        }
    }

    if (!r.ok()) {
        if (errorOut)
            *errorOut = QStringLiteral("Unexpected end of file while reading Guitar Pro measures.");
        return std::nullopt;
    }

    finalizeDocument(doc, filePath);
    return doc;
}

QByteArray extractScoreGpifFromZip(const QString &filePath, QString *errorOut) {
    int zipErr = 0;
    const QByteArray pathUtf8 = QFile::encodeName(filePath);
    zip_t *archive = zip_open(pathUtf8.constData(), ZIP_RDONLY, &zipErr);
    if (!archive) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not open Guitar Pro archive (.gp).");
        return {};
    }

    zip_int64_t targetIndex = zip_name_locate(archive, "Content/score.gpif", ZIP_FL_NOCASE);
    if (targetIndex < 0) {
        const zip_int64_t entries = zip_get_num_entries(archive, 0);
        for (zip_int64_t i = 0; i < entries; ++i) {
            const char *name = zip_get_name(archive, i, 0);
            if (!name)
                continue;
            const QString entryName = QString::fromUtf8(name);
            if (entryName.endsWith(QStringLiteral("score.gpif"), Qt::CaseInsensitive)) {
                targetIndex = i;
                break;
            }
        }
    }

    if (targetIndex < 0) {
        zip_close(archive);
        if (errorOut)
            *errorOut = QStringLiteral("Guitar Pro archive is missing Content/score.gpif.");
        return {};
    }

    zip_file_t *zf = zip_fopen_index(archive, static_cast<zip_uint64_t>(targetIndex), 0);
    if (!zf) {
        zip_close(archive);
        if (errorOut)
            *errorOut = QStringLiteral("Could not read Content/score.gpif from archive.");
        return {};
    }

    QByteArray out;
    char buffer[16384];
    zip_int64_t n = 0;
    while ((n = zip_fread(zf, buffer, sizeof(buffer))) > 0) {
        if (out.size() + n > kMaxGpFileBytes) {
            zip_fclose(zf);
            zip_close(archive);
            if (errorOut)
                *errorOut = QStringLiteral("Guitar Pro score XML exceeds maximum supported size.");
            return {};
        }
        out.append(buffer, static_cast<qsizetype>(n));
    }

    zip_fclose(zf);
    zip_close(archive);

    if (n < 0 || out.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("Failed to extract Content/score.gpif from archive.");
        return {};
    }
    return out;
}

QVector<int> parseIntList(const QString &text) {
    QVector<int> out;
    const QStringList parts = text.split(QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
    out.reserve(parts.size());
    for (const QString &p : parts) {
        bool ok = false;
        const int v = p.toInt(&ok);
        if (ok)
            out.append(v);
    }
    return out;
}

struct GpifTrack {
    QString id;
    QString name;
    int program = 25;
    bool isDrums = false;
    QVector<int> tuning;
    int capo = 0;
};

struct GpifMasterBar {
    int timeSigNum = 4;
    int timeSigDen = 4;
    QString marker;
    bool repeatOpen = false;
    int repeatClose = 0;
    QStringList barIds;
};

struct GpifBeat {
    QString rhythmId;
    QStringList noteIds;
    bool palmMute = false;
    bool letRing = false;
    bool tremoloPicking = false;
    bool vibrato = false;
    bool grace = false;
    bool slap = false;
    bool pop = false;
    int pickStroke = 0;
    int brush = 0;
    QString text;
};

struct GpifNote {
    int stringIndex = -1;
    int fret = 0;
    int midi = -1;
    int drumElement = -1;
    int drumVariation = 0;
    bool tie = false;
    bool dead = false;
    bool ghost = false;
    bool hammerOn = false;
    bool slide = false;
    int slideType = 0;
    bool bend = false;
    int bendValue = 0;
    bool vibrato = false;
    bool palmMute = false;
    bool letRing = false;
    bool staccato = false;
    bool trill = false;
    bool tap = false;
    int accent = 0;
    QString harmonic;
};

struct GpifRhythm {
    int duration = 4;
    bool dotted = false;
    int tuplet = 0;
};

void readGpifTrackProperties(QXmlStreamReader &xml, GpifTrack &track) {
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("Property")) {
            const QString propName = xml.attributes().value(QStringLiteral("name")).toString();
            if (propName == QLatin1String("Tuning")) {
                while (xml.readNextStartElement()) {
                    if (xml.name() == QLatin1String("Pitches")) {
                        QVector<int> pitches = parseIntList(xml.readElementText());
                        std::reverse(pitches.begin(), pitches.end());
                        if (!pitches.isEmpty())
                            track.tuning = pitches;
                    } else {
                        xml.skipCurrentElement();
                    }
                }
            } else if (propName == QLatin1String("CapoFret")) {
                while (xml.readNextStartElement()) {
                    if (xml.name() == QLatin1String("Fret"))
                        track.capo = std::clamp(xml.readElementText().trimmed().toInt(), 0, 24);
                    else
                        xml.skipCurrentElement();
                }
            } else {
                xml.skipCurrentElement();
            }
        } else {
            xml.skipCurrentElement();
        }
    }
}

std::optional<TabDocument> parseGpifXml(const QByteArray &xmlBytes, const QString &filePath, QString *errorOut) {
    QXmlStreamReader xml(xmlBytes);

    TabDocument doc;
    QStringList masterTrackOrder;
    QMap<int, int> tempoByBar;
    QHash<QString, GpifTrack> tracksById;
    QStringList fallbackTrackOrder;
    QVector<GpifMasterBar> masterBars;
    QHash<QString, QStringList> barVoices;
    QHash<QString, QStringList> voiceBeats;
    QHash<QString, GpifBeat> beatsById;
    QHash<QString, GpifNote> notesById;
    QHash<QString, GpifRhythm> rhythmsById;

    if (!xml.readNextStartElement() || xml.name() != QLatin1String("GPIF")) {
        if (errorOut)
            *errorOut = QStringLiteral("Invalid Guitar Pro XML (missing GPIF root).");
        return std::nullopt;
    }

    while (xml.readNextStartElement()) {
        const QStringView section = xml.name();
        if (section == QLatin1String("Score")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Title"))
                    doc.title = xml.readElementText().trimmed();
                else if (xml.name() == QLatin1String("Artist"))
                    doc.artist = xml.readElementText().trimmed();
                else
                    xml.skipCurrentElement();
            }
        } else if (section == QLatin1String("MasterTrack")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Tracks")) {
                    masterTrackOrder = xml.readElementText().split(
                        QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
                } else if (xml.name() == QLatin1String("Automations")) {
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Automation")) {
                            QString type;
                            int bar = 0;
                            QString value;
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Type"))
                                    type = xml.readElementText().trimmed();
                                else if (xml.name() == QLatin1String("Bar"))
                                    bar = xml.readElementText().trimmed().toInt();
                                else if (xml.name() == QLatin1String("Value"))
                                    value = xml.readElementText().trimmed();
                                else
                                    xml.skipCurrentElement();
                            }
                            if (type == QLatin1String("Tempo")) {
                                const QStringList parts = value.split(
                                    QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
                                if (!parts.isEmpty()) {
                                    double bpm = parts[0].toDouble();
                                    const int unit = parts.size() >= 2 ? parts[1].toInt() : 2;
                                    if (unit == 1)
                                        bpm *= 0.5;
                                    else if (unit == 3)
                                        bpm *= 1.5;
                                    else if (unit == 4)
                                        bpm *= 2.0;
                                    else if (unit == 5)
                                        bpm *= 3.0;
                                    if (bpm > 0.0)
                                        tempoByBar.insert(bar, std::clamp(static_cast<int>(std::lround(bpm)), 20, 320));
                                }
                            }
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("Tracks")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Track")) {
                    GpifTrack track;
                    track.id = xml.attributes().value(QStringLiteral("id")).toString();
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Name")) {
                            track.name = xml.readElementText().trimmed();
                        } else if (xml.name() == QLatin1String("GeneralMidi")) {
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Program"))
                                    track.program = xml.readElementText().trimmed().toInt();
                                else if (xml.name() == QLatin1String("PrimaryChannel")) {
                                    if (xml.readElementText().trimmed().toInt() == 9)
                                        track.isDrums = true;
                                } else {
                                    xml.skipCurrentElement();
                                }
                            }
                        } else if (xml.name() == QLatin1String("InstrumentSet")) {
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Type")) {
                                    const QString instType = xml.readElementText().trimmed();
                                    if (instType.contains(QStringLiteral("drum"), Qt::CaseInsensitive)
                                        || instType.contains(QStringLiteral("percussion"), Qt::CaseInsensitive)) {
                                        track.isDrums = true;
                                    }
                                } else {
                                    xml.skipCurrentElement();
                                }
                            }
                        } else if (xml.name() == QLatin1String("Properties")) {
                            readGpifTrackProperties(xml, track);
                        } else if (xml.name() == QLatin1String("Staves")) {
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Staff")) {
                                    while (xml.readNextStartElement()) {
                                        if (xml.name() == QLatin1String("Properties"))
                                            readGpifTrackProperties(xml, track);
                                        else
                                            xml.skipCurrentElement();
                                    }
                                } else {
                                    xml.skipCurrentElement();
                                }
                            }
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    tracksById.insert(track.id, track);
                    fallbackTrackOrder.append(track.id);
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("MasterBars")) {
            int lastNum = 4;
            int lastDen = 4;
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("MasterBar")) {
                    GpifMasterBar mb;
                    mb.timeSigNum = lastNum;
                    mb.timeSigDen = lastDen;
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Time")) {
                            const QStringList parts = xml.readElementText().trimmed().split(QLatin1Char('/'));
                            if (parts.size() == 2) {
                                const int num = parts[0].toInt();
                                const int den = parts[1].toInt();
                                if (num > 0 && den > 0) {
                                    mb.timeSigNum = std::clamp(num, 1, 32);
                                    mb.timeSigDen = sanitizeTimeSigDen(den);
                                    lastNum = mb.timeSigNum;
                                    lastDen = mb.timeSigDen;
                                }
                            }
                        } else if (xml.name() == QLatin1String("Section")) {
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Text"))
                                    mb.marker = xml.readElementText().trimmed();
                                else
                                    xml.skipCurrentElement();
                            }
                        } else if (xml.name() == QLatin1String("Repeat")) {
                            if (xml.attributes().value(QStringLiteral("start")) == QLatin1String("true"))
                                mb.repeatOpen = true;
                            if (xml.attributes().value(QStringLiteral("end")) == QLatin1String("true"))
                                mb.repeatClose = std::max(1, xml.attributes().value(QStringLiteral("count")).toInt());
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("Bars")) {
                            mb.barIds = xml.readElementText().split(
                                QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    masterBars.append(std::move(mb));
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("Bars")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Bar")) {
                    const QString id = xml.attributes().value(QStringLiteral("id")).toString();
                    QStringList voices;
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Voices")) {
                            voices = xml.readElementText().split(
                                QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    barVoices.insert(id, voices);
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("Voices")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Voice")) {
                    const QString id = xml.attributes().value(QStringLiteral("id")).toString();
                    QStringList beats;
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Beats")) {
                            beats = xml.readElementText().split(
                                QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    voiceBeats.insert(id, beats);
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("Beats")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Beat")) {
                    const QString id = xml.attributes().value(QStringLiteral("id")).toString();
                    GpifBeat beat;
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Rhythm")) {
                            beat.rhythmId = xml.attributes().value(QStringLiteral("ref")).toString();
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("Notes")) {
                            beat.noteIds = xml.readElementText().split(
                                QRegularExpression(QStringLiteral(R"(\s+)")), Qt::SkipEmptyParts);
                        } else if (xml.name() == QLatin1String("Vibrato")) {
                            beat.vibrato = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("Tremolo")) {
                            beat.tremoloPicking = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("GraceNotes")) {
                            beat.grace = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("FreeText")) {
                            beat.text = xml.readElementText().trimmed();
                        } else if (xml.name() == QLatin1String("Properties")) {
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Property")) {
                                    const QString propName = xml.attributes().value(QStringLiteral("name")).toString();
                                    if (propName == QLatin1String("PalmMuted")) {
                                        beat.palmMute = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("Slapped")) {
                                        beat.slap = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("Popped")) {
                                        beat.pop = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("Brush")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Direction")) {
                                                const QString dir = xml.readElementText().trimmed();
                                                if (dir == QLatin1String("Down"))
                                                    beat.brush = 1;
                                                else if (dir == QLatin1String("Up"))
                                                    beat.brush = 2;
                                            } else {
                                                xml.skipCurrentElement();
                                            }
                                        }
                                    } else if (propName == QLatin1String("PickStroke")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Direction")) {
                                                const QString dir = xml.readElementText().trimmed();
                                                if (dir == QLatin1String("Down"))
                                                    beat.pickStroke = 1;
                                                else if (dir == QLatin1String("Up"))
                                                    beat.pickStroke = 2;
                                            } else {
                                                xml.skipCurrentElement();
                                            }
                                        }
                                    } else {
                                        xml.skipCurrentElement();
                                    }
                                } else {
                                    xml.skipCurrentElement();
                                }
                            }
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    beatsById.insert(id, beat);
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("Notes")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Note")) {
                    const QString id = xml.attributes().value(QStringLiteral("id")).toString();
                    GpifNote note;
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("Tie")) {
                            if (xml.attributes().value(QStringLiteral("destination")) == QLatin1String("true"))
                                note.tie = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("AntiAccent") || xml.name() == QLatin1String("Ghost")) {
                            note.ghost = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("Vibrato")) {
                            note.vibrato = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("LetRing")) {
                            note.letRing = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("Trill")) {
                            note.trill = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("Accent")) {
                            const int acc = xml.readElementText().trimmed().toInt();
                            if (acc & 1)
                                note.staccato = true;
                            if (acc & 4)
                                note.accent = 2;
                            else if (acc & 8)
                                note.accent = 1;
                        } else if (xml.name() == QLatin1String("Properties")) {
                            while (xml.readNextStartElement()) {
                                if (xml.name() == QLatin1String("Property")) {
                                    const QString propName = xml.attributes().value(QStringLiteral("name")).toString();
                                    if (propName == QLatin1String("String")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("String"))
                                                note.stringIndex = xml.readElementText().trimmed().toInt();
                                            else
                                                xml.skipCurrentElement();
                                        }
                                    } else if (propName == QLatin1String("Fret")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Fret"))
                                                note.fret = xml.readElementText().trimmed().toInt();
                                            else
                                                xml.skipCurrentElement();
                                        }
                                    } else if (propName == QLatin1String("Midi")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Number"))
                                                note.midi = xml.readElementText().trimmed().toInt();
                                            else
                                                xml.skipCurrentElement();
                                        }
                                    } else if (propName == QLatin1String("Element")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Element"))
                                                note.drumElement = xml.readElementText().trimmed().toInt();
                                            else
                                                xml.skipCurrentElement();
                                        }
                                    } else if (propName == QLatin1String("Variation")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Variation"))
                                                note.drumVariation = xml.readElementText().trimmed().toInt();
                                            else
                                                xml.skipCurrentElement();
                                        }
                                    } else if (propName == QLatin1String("PalmMuted")) {
                                        note.palmMute = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("HopoOrigin")) {
                                        note.hammerOn = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("Slide")) {
                                        note.slide = true;
                                        note.slideType = 1;
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Flags")) {
                                                const int st = mapGpSlideFlags(xml.readElementText().trimmed().toInt(), true);
                                                if (st != 0)
                                                    note.slideType = st;
                                            } else {
                                                xml.skipCurrentElement();
                                            }
                                        }
                                    } else if (propName == QLatin1String("Bended")) {
                                        note.bend = true;
                                        if (note.bendValue == 0)
                                            note.bendValue = 100;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("BendDestinationValue")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("Float")) {
                                                const int bv = static_cast<int>(std::lround(xml.readElementText().trimmed().toDouble()));
                                                if (bv > 0)
                                                    note.bendValue = std::clamp(bv, 25, 300);
                                            } else {
                                                xml.skipCurrentElement();
                                            }
                                        }
                                    } else if (propName == QLatin1String("Muted")) {
                                        note.dead = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("Tapped")) {
                                        note.tap = true;
                                        xml.skipCurrentElement();
                                    } else if (propName == QLatin1String("HarmonicType")) {
                                        while (xml.readNextStartElement()) {
                                            if (xml.name() == QLatin1String("HType")) {
                                                const QString ht = xml.readElementText().trimmed();
                                                if (ht == QLatin1String("Natural"))
                                                    note.harmonic = QStringLiteral("N.H.");
                                                else if (ht == QLatin1String("Artificial"))
                                                    note.harmonic = QStringLiteral("A.H.");
                                                else if (ht == QLatin1String("Pinch"))
                                                    note.harmonic = QStringLiteral("P.H.");
                                                else if (ht == QLatin1String("Tap"))
                                                    note.harmonic = QStringLiteral("T.H.");
                                                else if (ht == QLatin1String("Semi"))
                                                    note.harmonic = QStringLiteral("S.H.");
                                            } else {
                                                xml.skipCurrentElement();
                                            }
                                        }
                                    } else {
                                        xml.skipCurrentElement();
                                    }
                                } else {
                                    xml.skipCurrentElement();
                                }
                            }
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    notesById.insert(id, note);
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else if (section == QLatin1String("Rhythms")) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("Rhythm")) {
                    const QString id = xml.attributes().value(QStringLiteral("id")).toString();
                    GpifRhythm rhythm;
                    while (xml.readNextStartElement()) {
                        if (xml.name() == QLatin1String("NoteValue")) {
                            rhythm.duration = gpifNoteValueToDenominator(xml.readElementText().trimmed());
                        } else if (xml.name() == QLatin1String("AugmentationDot")) {
                            const int count = xml.attributes().value(QStringLiteral("count")).toInt();
                            if (count > 0)
                                rhythm.dotted = true;
                            xml.skipCurrentElement();
                        } else if (xml.name() == QLatin1String("PrimaryTuplet")) {
                            const int num = xml.attributes().value(QStringLiteral("num")).toInt();
                            if (num == 3)
                                rhythm.tuplet = 3;
                            xml.skipCurrentElement();
                        } else {
                            xml.skipCurrentElement();
                        }
                    }
                    rhythmsById.insert(id, rhythm);
                } else {
                    xml.skipCurrentElement();
                }
            }
        } else {
            xml.skipCurrentElement();
        }
    }

    if (xml.hasError()) {
        if (errorOut)
            *errorOut = QStringLiteral("Failed to parse Guitar Pro XML: %1").arg(xml.errorString());
        return std::nullopt;
    }

    const QStringList &trackIds = masterTrackOrder.isEmpty() ? fallbackTrackOrder : masterTrackOrder;
    if (trackIds.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("Guitar Pro file contains no tracks.");
        return std::nullopt;
    }

    doc.tracks.reserve(trackIds.size());
    for (int tIdx = 0; tIdx < trackIds.size(); ++tIdx) {
        const GpifTrack srcTrack = tracksById.value(trackIds[tIdx]);
        Track track;
        track.name = srcTrack.name;
        track.instrument = srcTrack.program;
        track.isDrums = srcTrack.isDrums;
        track.tuning = srcTrack.isDrums ? QVector<int>{} : srcTrack.tuning;
        track.capo = srcTrack.capo;
        const int stringCount = track.tuning.isEmpty() ? 6 : static_cast<int>(track.tuning.size());

        int currentTempo = 120;
        track.measures.reserve(masterBars.size());
        for (int mIdx = 0; mIdx < masterBars.size(); ++mIdx) {
            if (tempoByBar.contains(mIdx))
                currentTempo = tempoByBar.value(mIdx);

            const GpifMasterBar &mb = masterBars[mIdx];
            Measure measure;
            measure.tempo = currentTempo;
            measure.timeSigNum = mb.timeSigNum;
            measure.timeSigDen = mb.timeSigDen;
            measure.marker = mb.marker;
            measure.repeatOpen = mb.repeatOpen;
            measure.repeatClose = mb.repeatClose;

            if (tIdx < mb.barIds.size()) {
                const QStringList voices = barVoices.value(mb.barIds[tIdx]);
                QString activeVoiceId;
                for (const QString &vid : voices) {
                    if (vid != QLatin1String("-1") && voiceBeats.contains(vid)) {
                        activeVoiceId = vid;
                        break;
                    }
                }
                const QStringList beatIds = voiceBeats.value(activeVoiceId);
                measure.beats.reserve(beatIds.size());
                for (const QString &bid : beatIds) {
                    const GpifBeat srcBeat = beatsById.value(bid);
                    const GpifRhythm rhythm = rhythmsById.value(srcBeat.rhythmId);
                    Beat beat;
                    beat.duration = rhythm.duration;
                    beat.dotted = rhythm.dotted;
                    beat.tuplet = rhythm.tuplet;
                    beat.palmMute = srcBeat.palmMute;
                    beat.letRing = srcBeat.letRing;
                    beat.tremoloPicking = srcBeat.tremoloPicking;
                    beat.slap = srcBeat.slap;
                    beat.pop = srcBeat.pop;
                    beat.pickStroke = srcBeat.pickStroke;
                    beat.brush = srcBeat.brush;
                    beat.text = srcBeat.text;

                    for (const QString &nid : srcBeat.noteIds) {
                        if (!notesById.contains(nid))
                            continue;
                        const GpifNote srcNote = notesById.value(nid);
                        Note note;
                        note.tie = srcNote.tie;
                        note.dead = srcNote.dead;
                        note.ghost = srcNote.ghost;
                        note.hammerOn = srcNote.hammerOn;
                        note.slide = srcNote.slide;
                        note.slideType = srcNote.slideType;
                        note.bend = srcNote.bend;
                        note.bendValue = srcNote.bendValue;
                        note.vibrato = srcNote.vibrato || srcBeat.vibrato;
                        note.staccato = srcNote.staccato;
                        note.trill = srcNote.trill;
                        note.grace = srcBeat.grace;
                        note.accent = srcNote.accent;
                        note.harmonic = srcNote.harmonic;
                        if (srcNote.palmMute)
                            beat.palmMute = true;
                        if (srcNote.letRing)
                            beat.letRing = true;
                        if (srcNote.tap)
                            beat.tap = true;

                        if (track.isDrums) {
                            int midi = srcNote.midi;
                            if (midi < 0 && srcNote.drumElement >= 0)
                                midi = mapGpifDrumElementToMidi(srcNote.drumElement, srcNote.drumVariation);
                            if (midi < 0)
                                midi = 38;
                            midi = std::clamp(midi, 0, 127);
                            note.fret = midi;
                            note.string = mapDrumMidiToLane(midi);
                        } else {
                            if (srcNote.stringIndex >= 0)
                                note.string = std::clamp((stringCount - 1) - srcNote.stringIndex, 0, stringCount - 1);
                            else
                                note.string = 0;
                            note.fret = std::clamp(srcNote.fret, 0, 30);
                        }
                        beat.notes.append(note);
                    }

                    beat.rest = beat.notes.isEmpty();
                    measure.beats.append(std::move(beat));
                }
            }

            track.measures.append(std::move(measure));
        }

        doc.tracks.append(std::move(track));
    }

    finalizeDocument(doc, filePath);
    return doc;
}

}

GpImporter::GpImporter(QObject *parent)
    : QObject(parent) {}

GpImporter::~GpImporter() {
    ++m_generation;
    if (m_worker) {
        m_worker->wait();
    }
}

void GpImporter::importFile(const QString &filePath) {
    if (filePath.trimmed().isEmpty()) {
        emit importFailed(QStringLiteral("No file selected."));
        return;
    }

    const quint64 gen = ++m_generation;
    setImporting(true);

    QThread *worker = QThread::create([this, filePath, gen]() {
        QString error;
        std::optional<TabDocument> result = GpImporter::parseFile(filePath, &error);
        QMetaObject::invokeMethod(this, [this, gen, result = std::move(result), error]() mutable {
            if (gen != m_generation)
                return;
            setImporting(false);
            if (result.has_value())
                emit importFinished(*result);
            else
                emit importFailed(error.isEmpty() ? QStringLiteral("Failed to import Guitar Pro file.") : error);
        }, Qt::QueuedConnection);
    });

    m_worker = worker;
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void GpImporter::cancel() {
    ++m_generation;
    setImporting(false);
}

std::optional<TabDocument> GpImporter::parseFile(const QString &filePath, QString *errorOut) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not open file: %1").arg(file.errorString());
        return std::nullopt;
    }

    if (file.size() > kMaxGpFileBytes) {
        if (errorOut)
            *errorOut = QStringLiteral("Guitar Pro file is too large to import.");
        return std::nullopt;
    }

    const QByteArray header = file.peek(4);
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    const bool isZip = header.size() >= 4
        && header[0] == 'P'
        && header[1] == 'K'
        && header[2] == 0x03
        && header[3] == 0x04;

    if (isZip || suffix == QLatin1String("gp")) {
        file.close();
        const QByteArray xmlBytes = extractScoreGpifFromZip(filePath, errorOut);
        if (xmlBytes.isEmpty())
            return std::nullopt;
        return parseGpifXml(xmlBytes, filePath, errorOut);
    }

    if (suffix == QLatin1String("gp3") || suffix == QLatin1String("gp4") || suffix == QLatin1String("gp5")) {
        const QByteArray data = file.readAll();
        return parseGpBinary(data, filePath, errorOut);
    }

    const QByteArray data = file.readAll();
    if (data.size() >= 31 && data.mid(1, 18) == QByteArrayLiteral("FICHIER GUITAR PRO"))
        return parseGpBinary(data, filePath, errorOut);

    if (errorOut)
        *errorOut = QStringLiteral("Unsupported file format. Please select a .gp3, .gp4, .gp5, or .gp file.");
    return std::nullopt;
}

void GpImporter::setImporting(bool value) {
    if (m_importing == value)
        return;
    m_importing = value;
    emit importingChanged();
}
