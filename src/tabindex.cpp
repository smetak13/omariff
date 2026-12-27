#include "tabindex.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QMetaObject>
#include <QSet>
#include <QVariantMap>
#include <algorithm>

namespace {

constexpr int kMaxBandResults = 40;
constexpr int kMaxSongResults = 80;

QString defaultTabsDir() {
    return QDir::home().filePath(QStringLiteral("Tabs"));
}

bool isSupportedGpSuffix(const QString &suffixLower) {
    return suffixLower == QLatin1String("gp3")
        || suffixLower == QLatin1String("gp4")
        || suffixLower == QLatin1String("gp5")
        || suffixLower == QLatin1String("gp");
}

QString stripArtistPrefix(const QString &baseName, const QString &artist) {
    if (artist.isEmpty())
        return baseName.trimmed();

    const int sepIdx = baseName.indexOf(QStringLiteral(" - "));
    if (sepIdx > 0) {
        const QString prefix = baseName.left(sepIdx).trimmed();
        if (prefix.compare(artist, Qt::CaseInsensitive) == 0
            || TabIndex::normalizeForSearch(prefix) == TabIndex::normalizeForSearch(artist)) {
            const QString rest = baseName.mid(sepIdx + 3).trimmed();
            if (!rest.isEmpty())
                return rest;
        }
    }
    return baseName.trimmed();
}

void parseArtistAndTitle(const QString &relPath,
                         const QString &baseName,
                         QString &artistOut,
                         QString &titleOut) {
    const QStringList parts = relPath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.size() >= 3) {
        artistOut = parts[1].trimmed();
        titleOut = stripArtistPrefix(baseName, artistOut);
        return;
    }
    if (parts.size() == 2) {
        artistOut = parts[0].trimmed();
        titleOut = stripArtistPrefix(baseName, artistOut);
        return;
    }

    const int sepIdx = baseName.indexOf(QStringLiteral(" - "));
    if (sepIdx > 0) {
        artistOut = baseName.left(sepIdx).trimmed();
        titleOut = baseName.mid(sepIdx + 3).trimmed();
    } else {
        artistOut.clear();
        titleOut = baseName.trimmed();
    }
}

bool isWordBoundaryMatch(const QString &haystack, const QString &needle) {
    int pos = 0;
    while ((pos = haystack.indexOf(needle, pos)) != -1) {
        if (pos == 0 || haystack.at(pos - 1) == QLatin1Char(' '))
            return true;
        ++pos;
    }
    return false;
}

int scoreTextMatch(const QString &normText,
                   const QString &normQuery,
                   const QStringList &tokens) {
    if (normText.isEmpty() || tokens.isEmpty())
        return -1;

    int score = 0;
    if (normText == normQuery)
        score += 1000;
    else if (normText.startsWith(normQuery))
        score += 550;
    else if (isWordBoundaryMatch(normText, normQuery))
        score += 380;
    else if (normText.contains(normQuery))
        score += 220;

    for (const QString &tok : tokens) {
        if (normText.startsWith(tok))
            score += 70;
        else if (isWordBoundaryMatch(normText, tok))
            score += 50;
        else if (normText.contains(tok))
            score += 25;
        else
            return -1;
    }

    score -= std::min(static_cast<int>(normText.size()), 80) / 4;
    return score;
}

struct ScanOutput {
    bool folderExists = false;
    QVector<IndexedSong> songs;
    QVector<IndexedBand> bands;
};

ScanOutput scanTabsFolder(const QString &tabsDir) {
    ScanOutput out;
    const QDir rootDir(tabsDir);
    if (!rootDir.exists())
        return out;

    out.folderExists = true;
    QHash<QString, int> bandIndexByNorm;

    QDirIterator it(tabsDir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString filePath = it.next();
        const QFileInfo fi(filePath);
        const QString suffix = fi.suffix().toLower();
        if (!isSupportedGpSuffix(suffix))
            continue;

        const QString relPath = rootDir.relativeFilePath(filePath);
        QString artist;
        QString title;
        parseArtistAndTitle(relPath, fi.completeBaseName(), artist, title);
        if (title.isEmpty())
            title = fi.completeBaseName();

        IndexedSong song;
        song.id = TabIndex::deterministicIdForPath(relPath);
        song.title = title;
        song.artist = artist;
        song.filePath = filePath;
        song.format = suffix.toUpper();
        song.titleNorm = TabIndex::normalizeForSearch(title);
        song.artistNorm = TabIndex::normalizeForSearch(artist);
        song.combinedNorm = song.artistNorm.isEmpty()
            ? song.titleNorm
            : (song.artistNorm + QLatin1Char(' ') + song.titleNorm);

        const int songIdx = static_cast<int>(out.songs.size());
        out.songs.append(song);

        if (!song.artistNorm.isEmpty()) {
            auto bandIt = bandIndexByNorm.find(song.artistNorm);
            if (bandIt == bandIndexByNorm.end()) {
                IndexedBand band;
                band.artist = artist;
                band.artistNorm = song.artistNorm;
                band.songIndices.append(songIdx);
                bandIndexByNorm.insert(song.artistNorm, static_cast<int>(out.bands.size()));
                out.bands.append(std::move(band));
            } else {
                out.bands[bandIt.value()].songIndices.append(songIdx);
            }
        }
    }

    return out;
}

}

TabIndex::TabIndex(const QString &tabsDir, QObject *parent)
    : QObject(parent)
    , m_tabsDir(tabsDir.isEmpty() ? defaultTabsDir() : tabsDir) {
    m_tabsFolderAvailable = QDir(m_tabsDir).exists();
}

TabIndex::~TabIndex() {
    ++m_generation;
    if (m_worker)
        m_worker->wait();
}

void TabIndex::rebuildIndex() {
    const quint64 gen = ++m_generation;
    const QString dir = m_tabsDir;
    setIndexing(true);

    QThread *worker = QThread::create([this, dir, gen]() {
        ScanOutput result = scanTabsFolder(dir);
        QMetaObject::invokeMethod(this, [this, gen, result = std::move(result)]() mutable {
            if (gen != m_generation)
                return;
            m_tabsFolderAvailable = result.folderExists;
            m_songs = std::move(result.songs);
            m_bands = std::move(result.bands);
            setIndexing(false);
            emit indexUpdated();
        }, Qt::QueuedConnection);
    });

    m_worker = worker;
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

TabIndex::SearchResults TabIndex::search(const QString &query,
                                         const QString &scope,
                                         const QVector<LibraryEntry> &localEntries) const {
    SearchResults out;
    const QString normQuery = normalizeForSearch(query);
    if (normQuery.isEmpty())
        return out;

    const QStringList tokens = normQuery.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (tokens.isEmpty())
        return out;

    const bool wantBands = (scope != QLatin1String("songs"));
    const bool wantSongs = (scope != QLatin1String("bands"));

    QSet<QString> localIds;
    localIds.reserve(localEntries.size());
    for (const LibraryEntry &e : localEntries)
        localIds.insert(e.id);

    if (wantBands) {
        struct BandCandidate {
            QString artist;
            QString artistNorm;
            int songCount = 0;
            int localCount = 0;
            int score = 0;
        };

        QHash<QString, BandCandidate> bandMap;
        for (const IndexedBand &b : m_bands) {
            const int s = scoreTextMatch(b.artistNorm, normQuery, tokens);
            if (s < 0)
                continue;
            BandCandidate c;
            c.artist = b.artist;
            c.artistNorm = b.artistNorm;
            c.songCount = static_cast<int>(b.songIndices.size());
            c.score = s;
            bandMap.insert(b.artistNorm, c);
        }

        for (const LibraryEntry &e : localEntries) {
            const QString artistNorm = normalizeForSearch(e.artist);
            if (artistNorm.isEmpty())
                continue;
            auto it = bandMap.find(artistNorm);
            if (it != bandMap.end()) {
                it->localCount += 1;
                if (!e.id.startsWith(QStringLiteral("gp-")))
                    it->songCount += 1;
            } else {
                const int s = scoreTextMatch(artistNorm, normQuery, tokens);
                if (s >= 0) {
                    BandCandidate c;
                    c.artist = e.artist;
                    c.artistNorm = artistNorm;
                    c.songCount = 1;
                    c.localCount = 1;
                    c.score = s;
                    bandMap.insert(artistNorm, c);
                }
            }
        }

        QVector<BandCandidate> ranked;
        ranked.reserve(bandMap.size());
        for (auto it = bandMap.cbegin(); it != bandMap.cend(); ++it)
            ranked.append(it.value());

        std::sort(ranked.begin(), ranked.end(), [](const BandCandidate &a, const BandCandidate &b) {
            if (a.score != b.score)
                return a.score > b.score;
            if (a.songCount != b.songCount)
                return a.songCount > b.songCount;
            return a.artist.compare(b.artist, Qt::CaseInsensitive) < 0;
        });

        const int limit = std::min(static_cast<int>(ranked.size()), kMaxBandResults);
        out.bands.reserve(limit);
        for (int i = 0; i < limit; ++i) {
            const BandCandidate &b = ranked[i];
            out.bands.append(QVariantMap{
                {QStringLiteral("artist"), b.artist},
                {QStringLiteral("artistKey"), b.artistNorm},
                {QStringLiteral("songCount"), b.songCount},
                {QStringLiteral("localCount"), b.localCount}
            });
        }
    }

    if (wantSongs) {
        struct SongCandidate {
            QVariantMap map;
            QString title;
            int score = 0;
            bool isLocal = false;
        };

        auto scoreSong = [&](const QString &titleNorm,
                             const QString &artistNorm,
                             const QString &combinedNorm) -> int {
            bool anyTitleToken = false;
            for (const QString &tok : tokens) {
                if (titleNorm.contains(tok)) {
                    anyTitleToken = true;
                    break;
                }
            }
            if (!anyTitleToken)
                return -1;

            const int titleScore = scoreTextMatch(titleNorm, normQuery, tokens);
            if (titleScore >= 0)
                return titleScore + 400;

            const int combinedScore = scoreTextMatch(combinedNorm, normQuery, tokens);
            if (combinedScore < 0)
                return -1;

            int bonus = 0;
            for (const QString &tok : tokens) {
                if (isWordBoundaryMatch(titleNorm, tok))
                    bonus += 45;
                else if (titleNorm.contains(tok))
                    bonus += 20;
                else if (isWordBoundaryMatch(artistNorm, tok))
                    bonus += 15;
            }
            return combinedScore + bonus;
        };

        QHash<QString, const IndexedSong *> indexedById;
        indexedById.reserve(m_songs.size());
        for (const IndexedSong &song : m_songs)
            indexedById.insert(song.id, &song);

        QVector<SongCandidate> ranked;

        for (const LibraryEntry &e : localEntries) {
            const IndexedSong *indexed = (!e.isCustom && e.source == QLatin1String("tabs-folder"))
                ? indexedById.value(e.id, nullptr)
                : nullptr;
            const QString displayTitle = indexed ? indexed->title : e.title;
            const QString displayArtist = indexed ? indexed->artist : e.artist;
            const QString titleNorm = indexed ? indexed->titleNorm : normalizeForSearch(displayTitle);
            const QString artistNorm = indexed ? indexed->artistNorm : normalizeForSearch(displayArtist);
            const QString combinedNorm = indexed
                ? indexed->combinedNorm
                : (artistNorm.isEmpty() ? titleNorm : (artistNorm + QLatin1Char(' ') + titleNorm));
            const int s = scoreSong(titleNorm, artistNorm, combinedNorm);
            if (s < 0)
                continue;

            QVariantMap m = e.toVariantMap();
            m.insert(QStringLiteral("title"), displayTitle);
            m.insert(QStringLiteral("artist"), displayArtist);
            m.insert(QStringLiteral("isLocal"), true);
            m.insert(QStringLiteral("filePath"), indexed ? indexed->filePath : QString());
            m.insert(QStringLiteral("format"), indexed ? indexed->format : QStringLiteral("LOCAL"));
            ranked.append(SongCandidate{std::move(m), displayTitle, s + 30, true});
        }

        for (const IndexedSong &song : m_songs) {
            if (localIds.contains(song.id))
                continue;
            const int s = scoreSong(song.titleNorm, song.artistNorm, song.combinedNorm);
            if (s < 0)
                continue;

            QVariantMap m{
                {QStringLiteral("id"), song.id},
                {QStringLiteral("title"), song.title},
                {QStringLiteral("artist"), song.artist},
                {QStringLiteral("source"), QStringLiteral("tabs-folder")},
                {QStringLiteral("format"), song.format},
                {QStringLiteral("filePath"), song.filePath},
                {QStringLiteral("isLocal"), false},
                {QStringLiteral("isFavorite"), false},
                {QStringLiteral("instruments"), QStringList{song.format}}
            };
            ranked.append(SongCandidate{std::move(m), song.title, s, false});
        }

        std::sort(ranked.begin(), ranked.end(), [](const SongCandidate &a, const SongCandidate &b) {
            if (a.score != b.score)
                return a.score > b.score;
            if (a.isLocal != b.isLocal)
                return a.isLocal;
            return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
        });

        const int limit = std::min(static_cast<int>(ranked.size()), kMaxSongResults);
        out.songs.reserve(limit);
        for (int i = 0; i < limit; ++i)
            out.songs.append(ranked[i].map);
    }

    return out;
}

QVariantList TabIndex::songsForBand(const QString &artistKey,
                                    const QVector<LibraryEntry> &localEntries) const {
    const QString normKey = normalizeForSearch(artistKey);
    if (normKey.isEmpty())
        return {};

    QHash<QString, const IndexedSong *> indexedById;
    indexedById.reserve(m_songs.size());
    for (const IndexedSong &song : m_songs)
        indexedById.insert(song.id, &song);

    QSet<QString> seenIds;
    struct BandSong {
        QString title;
        QVariantMap map;
    };
    QVector<BandSong> items;

    for (const LibraryEntry &e : localEntries) {
        const IndexedSong *indexed = (!e.isCustom && e.source == QLatin1String("tabs-folder"))
            ? indexedById.value(e.id, nullptr)
            : nullptr;
        const QString effectiveArtistNorm = indexed ? indexed->artistNorm : normalizeForSearch(e.artist);
        if (effectiveArtistNorm != normKey)
            continue;
        seenIds.insert(e.id);
        const QString displayTitle = indexed ? indexed->title : e.title;
        const QString displayArtist = indexed ? indexed->artist : e.artist;
        QVariantMap m = e.toVariantMap();
        m.insert(QStringLiteral("title"), displayTitle);
        m.insert(QStringLiteral("artist"), displayArtist);
        m.insert(QStringLiteral("isLocal"), true);
        m.insert(QStringLiteral("filePath"), indexed ? indexed->filePath : QString());
        m.insert(QStringLiteral("format"), indexed ? indexed->format : QStringLiteral("LOCAL"));
        items.append(BandSong{displayTitle, std::move(m)});
    }

    for (const IndexedBand &b : m_bands) {
        if (b.artistNorm != normKey)
            continue;
        for (int idx : b.songIndices) {
            const IndexedSong &song = m_songs[idx];
            if (seenIds.contains(song.id))
                continue;
            seenIds.insert(song.id);
            QVariantMap m{
                {QStringLiteral("id"), song.id},
                {QStringLiteral("title"), song.title},
                {QStringLiteral("artist"), song.artist},
                {QStringLiteral("source"), QStringLiteral("tabs-folder")},
                {QStringLiteral("format"), song.format},
                {QStringLiteral("filePath"), song.filePath},
                {QStringLiteral("isLocal"), false},
                {QStringLiteral("isFavorite"), false},
                {QStringLiteral("instruments"), QStringList{song.format}}
            };
            items.append(BandSong{song.title, std::move(m)});
        }
        break;
    }

    std::sort(items.begin(), items.end(), [](const BandSong &a, const BandSong &b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });

    QVariantList out;
    out.reserve(items.size());
    for (const BandSong &item : items)
        out.append(item.map);
    return out;
}

QString TabIndex::normalizeForSearch(const QString &text) {
    const QString decomposed = text.normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(decomposed.size());

    bool prevSpace = true;
    for (qsizetype i = 0; i < decomposed.size(); ++i) {
        const QChar ch = decomposed.at(i);
        if (ch.category() == QChar::Mark_NonSpacing)
            continue;
        if (ch == QLatin1Char('\'') || ch == QChar(0x2019))
            continue;
        if (ch == QLatin1Char('_') && i + 1 < decomposed.size()
            && decomposed.at(i + 1) == QLatin1Char('\'')) {
            continue;
        }
        if (ch.isLetterOrNumber()) {
            out.append(ch.toLower());
            prevSpace = false;
        } else if (!prevSpace) {
            out.append(QLatin1Char(' '));
            prevSpace = true;
        }
    }
    if (out.endsWith(QLatin1Char(' ')))
        out.chop(1);
    return out;
}

QString TabIndex::deterministicIdForPath(const QString &relativePath) {
    const QByteArray digest = QCryptographicHash::hash(relativePath.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QStringLiteral("gp-") + QString::fromLatin1(digest.left(16));
}

void TabIndex::setIndexing(bool value) {
    if (m_indexing == value)
        return;
    m_indexing = value;
    emit indexingChanged();
}
