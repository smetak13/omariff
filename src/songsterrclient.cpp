#include "songsterrclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <zlib.h>

namespace {

constexpr int kNetworkTimeoutMs = 30000;
constexpr qsizetype kMaxDecompressedBytes = 64 * 1024 * 1024;

QNetworkRequest makeRequest(const QUrl &url) {
    QNetworkRequest req(url);
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("Accept-Encoding", "gzip, deflate");
    req.setTransferTimeout(kNetworkTimeoutMs);
    return req;
}

QByteArray maybeGunzip(const QByteArray &input) {
    if (input.size() < 2
        || static_cast<unsigned char>(input[0]) != 0x1f
        || static_cast<unsigned char>(input[1]) != 0x8b) {
        return input;
    }

    z_stream zs{};
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    zs.avail_in = static_cast<uInt>(input.size());

    if (inflateInit2(&zs, 16 + MAX_WBITS) != Z_OK)
        return input;

    QByteArray output;
    char buffer[16384];
    int ret = Z_OK;
    while (ret == Z_OK) {
        zs.next_out = reinterpret_cast<Bytef *>(buffer);
        zs.avail_out = sizeof(buffer);
        ret = inflate(&zs, 0);
        const qsizetype have = static_cast<qsizetype>(sizeof(buffer) - zs.avail_out);
        if (have > 0) {
            if (output.size() + have > kMaxDecompressedBytes) {
                inflateEnd(&zs);
                return {};
            }
            output.append(buffer, have);
        }
    }
    inflateEnd(&zs);
    return ret == Z_STREAM_END ? output : input;
}

QString extractErrorMessage(QNetworkReply *reply, const QByteArray &rawBody) {
    const QByteArray body = maybeGunzip(rawBody);
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseErr);
    if (parseErr.error == QJsonParseError::NoError && doc.isObject()) {
        const QJsonObject obj = doc.object();
        const QString msg = obj.value(QStringLiteral("message")).toString().trimmed();
        if (!msg.isEmpty())
            return msg;
        const QString err = obj.value(QStringLiteral("error")).toString().trimmed();
        if (!err.isEmpty())
            return err;
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status > 0)
        return QStringLiteral("Songsterr request failed (HTTP %1).").arg(status);
    return reply->errorString();
}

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

bool isDrumInstrument(int instrumentId, bool explicitDrums, const QString &name) {
    if (explicitDrums || instrumentId == 1024 || instrumentId == 128)
        return true;
    const QString lower = name.toLower();
    return lower.contains(QStringLiteral("drum")) || lower.contains(QStringLiteral("percussion"));
}

QString normalizeInstrumentBadge(int instrumentId, bool isDrums, const QString &name) {
    if (isDrumInstrument(instrumentId, isDrums, name))
        return QStringLiteral("Drums");
    if (instrumentId >= 32 && instrumentId <= 39)
        return QStringLiteral("Bass");
    if (instrumentId >= 24 && instrumentId <= 31)
        return QStringLiteral("Guitar");
    if (instrumentId >= 0 && instrumentId <= 7)
        return QStringLiteral("Keys");
    const QString lower = name.toLower();
    if (lower.contains(QStringLiteral("bass")))
        return QStringLiteral("Bass");
    if (lower.contains(QStringLiteral("guitar")))
        return QStringLiteral("Guitar");
    if (lower.contains(QStringLiteral("piano")) || lower.contains(QStringLiteral("key")) || lower.contains(QStringLiteral("synth")))
        return QStringLiteral("Keys");
    if (lower.contains(QStringLiteral("vocal")) || lower.contains(QStringLiteral("voice")))
        return QStringLiteral("Vocals");
    return {};
}

int clampDurationDenominator(int den) {
    switch (den) {
    case 1:
    case 2:
    case 4:
    case 8:
    case 16:
    case 32:
        return den;
    default:
        return 4;
    }
}

void parseBeatDuration(const QJsonObject &beatObj, int &durationOut, bool &dottedOut) {
    dottedOut = beatObj.value(QStringLiteral("dots")).toInt(0) > 0
        || beatObj.value(QStringLiteral("dotted")).toBool(false);

    const QJsonValue durVal = beatObj.value(QStringLiteral("duration"));
    if (durVal.isArray()) {
        const QJsonArray arr = durVal.toArray();
        if (arr.size() >= 2) {
            const int num = arr[0].toInt(1);
            const int den = arr[1].toInt(4);
            if (num == 3 && den >= 2) {
                durationOut = clampDurationDenominator(den / 2);
                dottedOut = true;
                return;
            }
            if (num == 1) {
                durationOut = clampDurationDenominator(den);
                return;
            }
            if (num > 0 && den > 0) {
                const int approx = qRound(static_cast<double>(den) / static_cast<double>(num));
                durationOut = clampDurationDenominator(approx);
                return;
            }
        }
    } else if (durVal.isDouble()) {
        durationOut = clampDurationDenominator(durVal.toInt(4));
        return;
    }

    const int typeVal = beatObj.value(QStringLiteral("type")).toInt(0);
    if (typeVal > 0) {
        durationOut = clampDurationDenominator(typeVal);
        return;
    }
    durationOut = 4;
}

QVector<int> parseTuningArray(const QJsonValue &val) {
    QVector<int> tuning;
    if (!val.isArray())
        return tuning;
    const QJsonArray arr = val.toArray();
    tuning.reserve(arr.size());
    for (const QJsonValue &item : arr)
        tuning.append(std::clamp(item.toInt(40), 0, 127));
    return tuning;
}

QMap<int, int> parseTempoAutomations(const QJsonObject &trackObj) {
    QMap<int, int> temposByMeasure;
    const QJsonObject automations = trackObj.value(QStringLiteral("automations")).toObject();
    const QJsonArray tempoArr = automations.value(QStringLiteral("tempo")).toArray();
    for (const QJsonValue &v : tempoArr) {
        const QJsonObject obj = v.toObject();
        const int measureIdx = obj.value(QStringLiteral("measure")).toInt(0);
        const int bpm = std::clamp(qRound(obj.value(QStringLiteral("bpm")).toDouble(120.0)), 20, 320);
        if (!temposByMeasure.contains(measureIdx))
            temposByMeasure.insert(measureIdx, bpm);
    }
    return temposByMeasure;
}

Track parseTrackJson(const QJsonObject &trackObj,
                     const QString &metaName,
                     int metaInstrument,
                     bool metaIsDrums,
                     const QVector<int> &metaTuning,
                     int metaCapo,
                     double metaVolume) {
    Track track;
    track.name = trackObj.value(QStringLiteral("name")).toString();
    if (track.name.isEmpty())
        track.name = metaName;

    const int rawInstrument = trackObj.contains(QStringLiteral("instrumentId"))
        ? trackObj.value(QStringLiteral("instrumentId")).toInt(metaInstrument)
        : trackObj.value(QStringLiteral("instrument")).toInt(metaInstrument);

    const bool explicitDrums = trackObj.value(QStringLiteral("isDrums")).toBool(metaIsDrums);
    track.isDrums = isDrumInstrument(rawInstrument, explicitDrums, track.name);
    track.instrument = track.isDrums ? 0 : std::clamp(rawInstrument, 0, 127);

    track.tuning = parseTuningArray(trackObj.value(QStringLiteral("tuning")));
    if (track.tuning.isEmpty())
        track.tuning = metaTuning;
    if (!track.isDrums && track.tuning.isEmpty()) {
        if (track.instrument >= 32 && track.instrument <= 39)
            track.tuning = {43, 38, 33, 28};
        else
            track.tuning = {64, 59, 55, 50, 45, 40};
    }

    track.capo = trackObj.value(QStringLiteral("capo")).toInt(metaCapo);
    track.volume = std::clamp(trackObj.value(QStringLiteral("volume")).toDouble(metaVolume), 0.0, 1.0);

    const QMap<int, int> tempoMap = parseTempoAutomations(trackObj);
    int currentTempo = tempoMap.contains(0) ? tempoMap.value(0) : 120;
    int currentNum = 4;
    int currentDen = 4;

    const QJsonArray measuresArr = trackObj.value(QStringLiteral("measures")).toArray();
    track.measures.reserve(measuresArr.size());

    for (qsizetype mIdx = 0; mIdx < measuresArr.size(); ++mIdx) {
        const QJsonObject mObj = measuresArr[mIdx].toObject();
        Measure measure;

        if (tempoMap.contains(static_cast<int>(mIdx))) {
            currentTempo = tempoMap.value(static_cast<int>(mIdx));
        } else if (mObj.contains(QStringLiteral("tempo"))) {
            const QJsonValue tVal = mObj.value(QStringLiteral("tempo"));
            if (tVal.isObject())
                currentTempo = std::clamp(qRound(tVal.toObject().value(QStringLiteral("bpm")).toDouble(currentTempo)), 20, 320);
            else if (tVal.isDouble())
                currentTempo = std::clamp(qRound(tVal.toDouble(currentTempo)), 20, 320);
        }

        const QJsonValue sigVal = mObj.value(QStringLiteral("signature"));
        if (sigVal.isArray()) {
            const QJsonArray sigArr = sigVal.toArray();
            if (sigArr.size() >= 2) {
                currentNum = std::clamp(sigArr[0].toInt(currentNum), 1, 16);
                currentDen = clampDurationDenominator(sigArr[1].toInt(currentDen));
            }
        } else if (mObj.contains(QStringLiteral("timeSigNum"))) {
            currentNum = std::clamp(mObj.value(QStringLiteral("timeSigNum")).toInt(currentNum), 1, 16);
            currentDen = clampDurationDenominator(mObj.value(QStringLiteral("timeSigDen")).toInt(currentDen));
        }

        measure.tempo = currentTempo;
        measure.timeSigNum = currentNum;
        measure.timeSigDen = currentDen;

        const QJsonValue markerVal = mObj.value(QStringLiteral("marker"));
        if (markerVal.isObject())
            measure.marker = markerVal.toObject().value(QStringLiteral("text")).toString();
        else if (markerVal.isString())
            measure.marker = markerVal.toString();

        QJsonArray beatsArr;
        const QJsonArray voicesArr = mObj.value(QStringLiteral("voices")).toArray();
        if (!voicesArr.isEmpty())
            beatsArr = voicesArr[0].toObject().value(QStringLiteral("beats")).toArray();
        else
            beatsArr = mObj.value(QStringLiteral("beats")).toArray();

        measure.beats.reserve(beatsArr.size());
        for (const QJsonValue &bVal : beatsArr) {
            const QJsonObject bObj = bVal.toObject();
            Beat beat;
            parseBeatDuration(bObj, beat.duration, beat.dotted);
            beat.tuplet = bObj.value(QStringLiteral("tuplet")).toInt(0);
            beat.rest = bObj.value(QStringLiteral("rest")).toBool(false);
            beat.palmMute = bObj.value(QStringLiteral("palmMute")).toBool(false);

            const QJsonArray notesArr = bObj.value(QStringLiteral("notes")).toArray();
            beat.notes.reserve(notesArr.size());
            for (const QJsonValue &nVal : notesArr) {
                const QJsonObject nObj = nVal.toObject();
                if (nObj.value(QStringLiteral("rest")).toBool(false))
                    continue;

                Note note;
                note.fret = nObj.value(QStringLiteral("fret")).toInt(0);
                if (track.isDrums) {
                    note.string = mapDrumMidiToLane(note.fret);
                } else {
                    const int maxString = std::max(0, static_cast<int>(track.tuning.size()) - 1);
                    note.string = std::clamp(nObj.value(QStringLiteral("string")).toInt(0), 0, maxString);
                }

                note.tie = nObj.value(QStringLiteral("tie")).toBool(false);
                note.ghost = nObj.value(QStringLiteral("ghost")).toBool(false);
                note.hammerOn = nObj.value(QStringLiteral("hp")).toBool(false)
                    || nObj.value(QStringLiteral("hammerOn")).toBool(false);

                const QJsonValue slideVal = nObj.value(QStringLiteral("slide"));
                note.slide = slideVal.isBool()
                    ? slideVal.toBool(false)
                    : (slideVal.isString() && !slideVal.toString().isEmpty());

                const QJsonValue bendVal = nObj.value(QStringLiteral("bend"));
                note.bend = bendVal.isObject() || bendVal.toBool(false);

                note.vibrato = nObj.value(QStringLiteral("vibrato")).toBool(false)
                    || nObj.value(QStringLiteral("wideVibrato")).toBool(false);

                if (nObj.value(QStringLiteral("palmMute")).toBool(false))
                    beat.palmMute = true;

                beat.notes.append(note);
            }

            if (beat.notes.isEmpty())
                beat.rest = true;

            measure.beats.append(beat);
        }

        if (measure.beats.isEmpty()) {
            Beat restBeat;
            restBeat.duration = 1;
            restBeat.rest = true;
            measure.beats.append(restBeat);
        }

        track.measures.append(measure);
    }

    return track;
}

QStringList defaultCdnHosts() {
    return {
        QStringLiteral("https://dqsljvtekg760.cloudfront.net"),
        QStringLiteral("https://d34shlm8p2ums2.cloudfront.net"),
        QStringLiteral("https://d3rrfvx08uyjp1.cloudfront.net")
    };
}

QString stripTrailingSlash(QString s) {
    while (s.endsWith(QLatin1Char('/')))
        s.chop(1);
    return s;
}

QUrl buildTrackUrl(const QString &cdnHost,
                   int songId,
                   int revisionId,
                   const QString &image,
                   int trackIndex,
                   const QString &trackHash) {
    const QString fileName = !trackHash.isEmpty()
        ? (trackHash.endsWith(QStringLiteral(".json")) ? trackHash : trackHash + QStringLiteral(".json"))
        : QStringLiteral("%1.json").arg(trackIndex);

    if (image.startsWith(QStringLiteral("http://")) || image.startsWith(QStringLiteral("https://")))
        return QUrl(QStringLiteral("%1/%2").arg(stripTrailingSlash(image), fileName));

    const QString host = stripTrailingSlash(cdnHost);
    if (!image.isEmpty())
        return QUrl(QStringLiteral("%1/%2/%3/%4/%5").arg(host).arg(songId).arg(revisionId).arg(image, fileName));

    return QUrl(QStringLiteral("%1/%2/%3/%4").arg(host).arg(songId).arg(revisionId).arg(fileName));
}

}

SongsterrClient::SongsterrClient(QObject *parent)
    : QObject(parent) {}

void SongsterrClient::search(const QString &query) {
    const QString trimmed = query.trimmed();
    if (m_searchReply) {
        m_searchReply->abort();
        m_searchReply->deleteLater();
        m_searchReply = nullptr;
    }

    if (trimmed.isEmpty()) {
        setSearching(false);
        setSearchResults({});
        return;
    }

    QUrl url(QStringLiteral("https://www.songsterr.com/api/songs"));
    QUrlQuery urlQuery;
    urlQuery.addQueryItem(QStringLiteral("pattern"), trimmed);
    url.setQuery(urlQuery);

    clearError();
    setSearching(true);

    QNetworkReply *reply = m_nam.get(makeRequest(url));
    m_searchReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (m_searchReply == reply)
            m_searchReply = nullptr;
        reply->deleteLater();

        if (reply->error() == QNetworkReply::OperationCanceledError)
            return;

        const QByteArray raw = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            setSearching(false);
            setErrorMessage(extractErrorMessage(reply, raw));
            return;
        }

        const QByteArray data = maybeGunzip(raw);
        QJsonParseError parseErr;
        const QJsonDocument jsonDoc = QJsonDocument::fromJson(data, &parseErr);
        if (parseErr.error != QJsonParseError::NoError) {
            setSearching(false);
            setErrorMessage(QStringLiteral("Could not parse Songsterr search response."));
            return;
        }

        QJsonArray arr;
        if (jsonDoc.isArray()) {
            arr = jsonDoc.array();
        } else if (jsonDoc.isObject()) {
            const QJsonObject obj = jsonDoc.object();
            if (obj.contains(QStringLiteral("records")))
                arr = obj.value(QStringLiteral("records")).toArray();
            else if (obj.contains(QStringLiteral("songs")))
                arr = obj.value(QStringLiteral("songs")).toArray();
            else if (obj.contains(QStringLiteral("message")) || obj.contains(QStringLiteral("error"))) {
                setSearching(false);
                setErrorMessage(extractErrorMessage(reply, raw));
                return;
            }
        }

        QVariantList results;
        results.reserve(arr.size());
        for (const QJsonValue &item : arr) {
            const QJsonObject song = item.toObject();
            const int songId = song.contains(QStringLiteral("songId"))
                ? song.value(QStringLiteral("songId")).toInt(0)
                : song.value(QStringLiteral("id")).toInt(0);
            if (songId <= 0)
                continue;

            const QString title = song.value(QStringLiteral("title")).toString();
            QString artist;
            const QJsonValue artistVal = song.value(QStringLiteral("artist"));
            if (artistVal.isObject())
                artist = artistVal.toObject().value(QStringLiteral("name")).toString();
            else
                artist = artistVal.toString();

            QStringList instruments;
            const QJsonArray tracksArr = song.value(QStringLiteral("tracks")).toArray();
            for (const QJsonValue &tVal : tracksArr) {
                QString badge;
                if (tVal.isObject()) {
                    const QJsonObject tObj = tVal.toObject();
                    const int instId = tObj.value(QStringLiteral("instrumentId")).toInt(-1);
                    const bool isDrums = tObj.value(QStringLiteral("isDrums")).toBool(false);
                    const QString tName = tObj.value(QStringLiteral("instrument")).toString(
                        tObj.value(QStringLiteral("name")).toString());
                    badge = normalizeInstrumentBadge(instId, isDrums, tName);
                } else if (tVal.isString()) {
                    badge = normalizeInstrumentBadge(-1, false, tVal.toString());
                }
                if (!badge.isEmpty() && !instruments.contains(badge))
                    instruments.append(badge);
            }

            results.append(QVariantMap{
                {QStringLiteral("id"), QStringLiteral("songsterr-%1").arg(songId)},
                {QStringLiteral("songId"), songId},
                {QStringLiteral("title"), title},
                {QStringLiteral("artist"), artist},
                {QStringLiteral("source"), QStringLiteral("songsterr")},
                {QStringLiteral("instruments"), instruments},
                {QStringLiteral("trackCount"), static_cast<int>(tracksArr.size())},
                {QStringLiteral("defaultTrack"), song.value(QStringLiteral("defaultTrack")).toInt(0)},
                {QStringLiteral("hasPlayer"), song.value(QStringLiteral("hasPlayer")).toBool(true)}
            });
        }

        setSearchResults(results);
        setSearching(false);
    });
}

void SongsterrClient::clearSearch() {
    if (m_searchReply) {
        m_searchReply->abort();
        m_searchReply->deleteLater();
        m_searchReply = nullptr;
    }
    setSearching(false);
    setSearchResults({});
}

void SongsterrClient::loadTab(int songId, const QString &fallbackTitle, const QString &fallbackArtist) {
    if (songId <= 0)
        return;

    cancelLoad();
    clearError();

    const int generation = ++m_loadGeneration;
    LoadContext ctx;
    ctx.generation = generation;
    ctx.songId = songId;
    ctx.title = fallbackTitle;
    ctx.artist = fallbackArtist;
    m_loadCtx = ctx;

    setLoadingTab(true);

    const QUrl metaUrl(QStringLiteral("https://www.songsterr.com/api/meta/%1").arg(songId));
    QNetworkReply *reply = m_nam.get(makeRequest(metaUrl));
    m_loadReplies.append(reply);

    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        handleMetaReply(reply, generation);
    });
}

void SongsterrClient::cancelLoad() {
    ++m_loadGeneration;
    abortLoadReplies();
    m_loadCtx.reset();
    setLoadingTab(false);
}

void SongsterrClient::clearError() {
    setErrorMessage(QString());
}

void SongsterrClient::setSearching(bool value) {
    if (m_searching == value)
        return;
    m_searching = value;
    emit searchingChanged();
}

void SongsterrClient::setLoadingTab(bool value) {
    if (m_loadingTab == value)
        return;
    m_loadingTab = value;
    emit loadingTabChanged();
}

void SongsterrClient::setSearchResults(const QVariantList &results) {
    m_searchResults = results;
    emit searchResultsChanged();
}

void SongsterrClient::setErrorMessage(const QString &message) {
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}

void SongsterrClient::abortLoadReplies() {
    for (QPointer<QNetworkReply> &r : m_loadReplies) {
        if (r) {
            r->abort();
            r->deleteLater();
        }
    }
    m_loadReplies.clear();
}

void SongsterrClient::handleMetaReply(QNetworkReply *reply, int generation) {
    reply->deleteLater();
    m_loadReplies.removeAll(reply);

    if (!m_loadCtx.has_value() || m_loadCtx->generation != generation)
        return;

    if (reply->error() == QNetworkReply::OperationCanceledError)
        return;

    const QByteArray raw = reply->readAll();
    if (reply->error() != QNetworkReply::NoError) {
        const QString err = extractErrorMessage(reply, raw);
        m_loadCtx.reset();
        setLoadingTab(false);
        setErrorMessage(err);
        emit loadFailed(err);
        return;
    }

    const QByteArray data = maybeGunzip(raw);
    QJsonParseError parseErr;
    const QJsonDocument jsonDoc = QJsonDocument::fromJson(data, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !jsonDoc.isObject()) {
        const QString err = QStringLiteral("Could not parse Songsterr metadata.");
        m_loadCtx.reset();
        setLoadingTab(false);
        setErrorMessage(err);
        emit loadFailed(err);
        return;
    }

    const QJsonObject meta = jsonDoc.object();
    if (meta.contains(QStringLiteral("error")) && !meta.contains(QStringLiteral("tracks"))) {
        const QString err = extractErrorMessage(reply, raw);
        m_loadCtx.reset();
        setLoadingTab(false);
        setErrorMessage(err);
        emit loadFailed(err);
        return;
    }

    LoadContext &ctx = *m_loadCtx;
    ctx.revisionId = meta.value(QStringLiteral("revisionId")).toInt(0);
    ctx.image = meta.value(QStringLiteral("image")).toString();

    const QString metaTitle = meta.value(QStringLiteral("title")).toString();
    if (!metaTitle.isEmpty())
        ctx.title = metaTitle;

    const QJsonValue artistVal = meta.value(QStringLiteral("artist"));
    const QString metaArtist = artistVal.isObject()
        ? artistVal.toObject().value(QStringLiteral("name")).toString()
        : artistVal.toString();
    if (!metaArtist.isEmpty())
        ctx.artist = metaArtist;

    QStringList hosts;
    for (const char *key : {"cdn", "cdnUrl", "partCdn", "imageCdn"}) {
        const QString host = meta.value(QLatin1String(key)).toString().trimmed();
        if (!host.isEmpty() && !hosts.contains(host))
            hosts.append(host);
    }
    for (const QString &fallback : defaultCdnHosts()) {
        if (!hosts.contains(fallback))
            hosts.append(fallback);
    }
    ctx.cdnHosts = hosts;

    const QJsonArray tracksArr = meta.value(QStringLiteral("tracks")).toArray();
    if (tracksArr.isEmpty()) {
        const QString err = QStringLiteral("No tracks found for this Songsterr tab.");
        m_loadCtx.reset();
        setLoadingTab(false);
        setErrorMessage(err);
        emit loadFailed(err);
        return;
    }

    ctx.trackMetas.reserve(tracksArr.size());
    for (qsizetype i = 0; i < tracksArr.size(); ++i) {
        const QJsonObject tObj = tracksArr[i].toObject();
        TrackMeta tm;
        tm.name = tObj.value(QStringLiteral("name")).toString();
        if (tm.name.isEmpty())
            tm.name = tObj.value(QStringLiteral("instrument")).toString();
        if (tm.name.isEmpty())
            tm.name = QStringLiteral("Track %1").arg(i + 1);
        tm.instrument = tObj.value(QStringLiteral("instrumentId")).toInt(30);
        tm.isDrums = isDrumInstrument(tm.instrument, tObj.value(QStringLiteral("isDrums")).toBool(false), tm.name);
        tm.tuning = parseTuningArray(tObj.value(QStringLiteral("tuning")));
        tm.capo = tObj.value(QStringLiteral("capo")).toInt(0);
        tm.volume = std::clamp(tObj.value(QStringLiteral("volume")).toDouble(1.0), 0.0, 1.0);
        tm.hash = tObj.value(QStringLiteral("hash")).toString();
        ctx.trackMetas.append(tm);
    }

    ctx.parsedTracks.resize(ctx.trackMetas.size());
    ctx.pendingTracks = static_cast<int>(ctx.trackMetas.size());
    ctx.videoPointsDone = false;

    fetchVideoPoints(generation);
    for (int i = 0; i < ctx.trackMetas.size(); ++i)
        fetchTrack(generation, i, 0);
}

void SongsterrClient::fetchTrack(int generation, int trackIndex, int hostAttempt) {
    if (!m_loadCtx.has_value() || m_loadCtx->generation != generation)
        return;

    const LoadContext &ctx = *m_loadCtx;
    if (trackIndex < 0 || trackIndex >= ctx.trackMetas.size() || hostAttempt >= ctx.cdnHosts.size())
        return;

    const TrackMeta &tm = ctx.trackMetas[trackIndex];
    const QUrl url = buildTrackUrl(ctx.cdnHosts[hostAttempt], ctx.songId, ctx.revisionId, ctx.image, trackIndex, tm.hash);
    QNetworkReply *reply = m_nam.get(makeRequest(url));
    m_loadReplies.append(reply);

    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, trackIndex, hostAttempt]() {
        reply->deleteLater();
        m_loadReplies.removeAll(reply);

        if (!m_loadCtx.has_value() || m_loadCtx->generation != generation)
            return;

        if (reply->error() == QNetworkReply::OperationCanceledError)
            return;

        LoadContext &ctx = *m_loadCtx;
        const QByteArray raw = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            if (hostAttempt + 1 < ctx.cdnHosts.size()) {
                fetchTrack(generation, trackIndex, hostAttempt + 1);
                return;
            }
            ctx.lastTrackError = extractErrorMessage(reply, raw);
            --ctx.pendingTracks;
            tryFinishLoad(generation);
            return;
        }

        const QByteArray data = maybeGunzip(raw);
        QJsonParseError parseErr;
        const QJsonDocument jsonDoc = QJsonDocument::fromJson(data, &parseErr);
        if (parseErr.error != QJsonParseError::NoError || !jsonDoc.isObject()) {
            if (hostAttempt + 1 < ctx.cdnHosts.size()) {
                fetchTrack(generation, trackIndex, hostAttempt + 1);
                return;
            }
            ctx.lastTrackError = QStringLiteral("Could not parse Songsterr track data.");
            --ctx.pendingTracks;
            tryFinishLoad(generation);
            return;
        }

        const TrackMeta &meta = ctx.trackMetas[trackIndex];
        ctx.parsedTracks[trackIndex] = parseTrackJson(
            jsonDoc.object(),
            meta.name,
            meta.instrument,
            meta.isDrums,
            meta.tuning,
            meta.capo,
            meta.volume);

        --ctx.pendingTracks;
        tryFinishLoad(generation);
    });
}

void SongsterrClient::fetchVideoPoints(int generation) {
    if (!m_loadCtx.has_value() || m_loadCtx->generation != generation)
        return;

    const LoadContext &ctx = *m_loadCtx;
    if (ctx.revisionId <= 0) {
        m_loadCtx->videoPointsDone = true;
        tryFinishLoad(generation);
        return;
    }

    const QUrl url(QStringLiteral("https://www.songsterr.com/api/video-points/%1/%2/list")
                       .arg(ctx.songId)
                       .arg(ctx.revisionId));
    QNetworkReply *reply = m_nam.get(makeRequest(url));
    m_loadReplies.append(reply);

    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        m_loadReplies.removeAll(reply);

        if (!m_loadCtx.has_value() || m_loadCtx->generation != generation)
            return;

        if (reply->error() == QNetworkReply::OperationCanceledError)
            return;

        LoadContext &ctx = *m_loadCtx;
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray data = maybeGunzip(reply->readAll());
            QJsonParseError parseErr;
            const QJsonDocument jsonDoc = QJsonDocument::fromJson(data, &parseErr);
            if (parseErr.error == QJsonParseError::NoError && jsonDoc.isArray()) {
                const QJsonArray list = jsonDoc.array();
                QJsonObject chosen;
                for (const QJsonValue &v : list) {
                    const QJsonObject obj = v.toObject();
                    const QString vid = obj.value(QStringLiteral("videoId")).toString().trimmed();
                    if (vid.isEmpty())
                        continue;
                    if (chosen.isEmpty())
                        chosen = obj;
                    if (obj.value(QStringLiteral("feature")).toString() == QStringLiteral("original")) {
                        chosen = obj;
                        break;
                    }
                }

                if (!chosen.isEmpty()) {
                    ctx.youtubeVideoId = chosen.value(QStringLiteral("videoId")).toString().trimmed();
                    const QJsonValue ptsVal = chosen.value(QStringLiteral("points"));
                    if (ptsVal.isArray()) {
                        const QJsonArray pts = ptsVal.toArray();
                        ctx.syncPoints.reserve(pts.size());
                        for (qsizetype i = 0; i < pts.size(); ++i) {
                            SyncPoint sp;
                            sp.measureIndex = static_cast<int>(i);
                            sp.timeSec = pts[i].toDouble(0.0);
                            ctx.syncPoints.append(sp);
                        }
                    }
                }
            }
        }

        ctx.videoPointsDone = true;
        tryFinishLoad(generation);
    });
}

void SongsterrClient::tryFinishLoad(int generation) {
    if (!m_loadCtx.has_value() || m_loadCtx->generation != generation)
        return;

    LoadContext &ctx = *m_loadCtx;
    if (ctx.pendingTracks > 0 || !ctx.videoPointsDone)
        return;

    TabDocument doc;
    doc.id = QStringLiteral("songsterr-%1").arg(ctx.songId);
    doc.title = ctx.title.isEmpty() ? QStringLiteral("Songsterr #%1").arg(ctx.songId) : ctx.title;
    doc.artist = ctx.artist;
    doc.source = QStringLiteral("songsterr");
    doc.isFavorite = false;
    doc.isCustom = false;
    doc.songsterrSongId = ctx.songId;
    doc.songsterrRevisionId = ctx.revisionId;
    doc.youtubeVideoId = ctx.youtubeVideoId;
    doc.syncPoints = ctx.syncPoints;

    for (const std::optional<Track> &maybeTrack : ctx.parsedTracks) {
        if (maybeTrack.has_value())
            doc.tracks.append(*maybeTrack);
    }

    const QString fallbackError = ctx.lastTrackError.isEmpty()
        ? QStringLiteral("Could not load any tracks from Songsterr.")
        : ctx.lastTrackError;

    m_loadCtx.reset();
    setLoadingTab(false);

    if (doc.tracks.isEmpty()) {
        setErrorMessage(fallbackError);
        emit loadFailed(fallbackError);
        return;
    }

    emit tabLoaded(doc);
}
