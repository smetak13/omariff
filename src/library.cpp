#include "library.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace {

QString defaultBaseDir() {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    return QDir(dataDir).filePath(QStringLiteral("omariff"));
}

QStringList extractInstruments(const TabDocument &doc) {
    QStringList result;
    for (const Track &t : doc.tracks) {
        QString label;
        if (t.isDrums)
            label = QStringLiteral("Drums");
        else if (t.instrument >= 32 && t.instrument <= 39)
            label = QStringLiteral("Bass");
        else if (t.instrument >= 24 && t.instrument <= 31)
            label = QStringLiteral("Guitar");
        else if (t.instrument >= 0 && t.instrument <= 7)
            label = QStringLiteral("Keys");
        else if (!t.name.isEmpty())
            label = t.name;
        if (!label.isEmpty() && !result.contains(label))
            result.append(label);
    }
    return result;
}

}

QVariantMap LibraryEntry::toVariantMap() const {
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("title"), title},
        {QStringLiteral("artist"), artist},
        {QStringLiteral("source"), source},
        {QStringLiteral("isFavorite"), isFavorite},
        {QStringLiteral("isCustom"), isCustom},
        {QStringLiteral("songsterrSongId"), songsterrSongId},
        {QStringLiteral("trackCount"), trackCount},
        {QStringLiteral("instruments"), instruments},
        {QStringLiteral("updatedAtMs"), updatedAtMs}
    };
}

QJsonObject LibraryEntry::toJson() const {
    QJsonArray instrumentsArr;
    for (const QString &inst : instruments)
        instrumentsArr.append(inst);
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("title"), title},
        {QStringLiteral("artist"), artist},
        {QStringLiteral("source"), source},
        {QStringLiteral("isFavorite"), isFavorite},
        {QStringLiteral("isCustom"), isCustom},
        {QStringLiteral("songsterrSongId"), songsterrSongId},
        {QStringLiteral("trackCount"), trackCount},
        {QStringLiteral("instruments"), instrumentsArr},
        {QStringLiteral("updatedAtMs"), static_cast<double>(updatedAtMs)}
    };
}

LibraryEntry LibraryEntry::fromJson(const QJsonObject &obj) {
    LibraryEntry e;
    e.id = obj.value(QStringLiteral("id")).toString();
    e.title = obj.value(QStringLiteral("title")).toString();
    e.artist = obj.value(QStringLiteral("artist")).toString();
    e.source = obj.value(QStringLiteral("source")).toString(QStringLiteral("local"));
    e.isFavorite = obj.value(QStringLiteral("isFavorite")).toBool(false);
    e.isCustom = obj.value(QStringLiteral("isCustom")).toBool(false);
    e.songsterrSongId = obj.value(QStringLiteral("songsterrSongId")).toInt(0);
    e.trackCount = obj.value(QStringLiteral("trackCount")).toInt(0);
    const QJsonArray instrumentsArr = obj.value(QStringLiteral("instruments")).toArray();
    for (const QJsonValue &v : instrumentsArr)
        e.instruments.append(v.toString());
    e.updatedAtMs = static_cast<qint64>(obj.value(QStringLiteral("updatedAtMs")).toDouble(0));
    return e;
}

LibraryEntry LibraryEntry::fromDocument(const TabDocument &doc, qint64 timestampMs) {
    LibraryEntry e;
    e.id = doc.id;
    e.title = doc.title;
    e.artist = doc.artist;
    e.source = doc.source;
    e.isFavorite = doc.isFavorite;
    e.isCustom = doc.isCustom;
    e.songsterrSongId = doc.songsterrSongId;
    e.trackCount = static_cast<int>(doc.tracks.size());
    e.instruments = extractInstruments(doc);
    e.updatedAtMs = timestampMs;
    return e;
}

Library::Library(const QString &baseDir, QObject *parent)
    : QObject(parent)
    , m_baseDir(baseDir.isEmpty() ? defaultBaseDir() : baseDir) {
    reload();
}

QVariantList Library::favoriteTabs() const {
    QVector<LibraryEntry> items;
    for (const LibraryEntry &e : m_localTabs) {
        if (e.isFavorite)
            items.append(e);
    }
    std::sort(items.begin(), items.end(), [](const LibraryEntry &a, const LibraryEntry &b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    out.reserve(items.size());
    for (const LibraryEntry &e : items)
        out.append(e.toVariantMap());
    return out;
}

QVariantList Library::myTabs() const {
    QVector<LibraryEntry> items;
    for (const LibraryEntry &e : m_localTabs) {
        if (e.isCustom)
            items.append(e);
    }
    std::sort(items.begin(), items.end(), [](const LibraryEntry &a, const LibraryEntry &b) {
        if (a.updatedAtMs != b.updatedAtMs)
            return a.updatedAtMs > b.updatedAtMs;
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    out.reserve(items.size());
    for (const LibraryEntry &e : items)
        out.append(e.toVariantMap());
    return out;
}

QVariantList Library::recentTabs() const {
    QVariantList out;
    out.reserve(m_recentTabs.size());
    for (const LibraryEntry &e : m_recentTabs)
        out.append(e.toVariantMap());
    return out;
}

bool Library::hasLocalTab(const QString &id) const {
    if (!isValidTabId(id))
        return false;
    return QFileInfo::exists(tabFilePath(id));
}

std::optional<TabDocument> Library::loadTab(const QString &id) const {
    if (!isValidTabId(id))
        return std::nullopt;
    QFile file(tabFilePath(id));
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    QJsonParseError err;
    const QJsonDocument jsonDoc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !jsonDoc.isObject())
        return std::nullopt;
    TabDocument doc = TabDocument::fromJson(jsonDoc.object());
    if (doc.id.isEmpty())
        doc.id = id;
    return doc;
}

bool Library::saveTab(const TabDocument &doc, QString *errorOut) {
    if (!isValidTabId(doc.id)) {
        if (errorOut)
            *errorOut = QStringLiteral("Invalid tab ID.");
        return false;
    }
    if (!QDir().mkpath(tabsDirPath())) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not create tabs directory.");
        return false;
    }

    const QJsonDocument jsonDoc(doc.toJson());
    if (!writeJsonAtomic(tabFilePath(doc.id), jsonDoc, errorOut))
        return false;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const LibraryEntry entry = LibraryEntry::fromDocument(doc, nowMs);
    auto it = std::find_if(m_localTabs.begin(), m_localTabs.end(), [&](const LibraryEntry &e) {
        return e.id == doc.id;
    });
    if (it != m_localTabs.end())
        *it = entry;
    else
        m_localTabs.append(entry);

    syncRecentEntry(entry);

    emit favoriteTabsChanged();
    emit myTabsChanged();
    return true;
}

bool Library::deleteTab(const QString &id, QString *errorOut) {
    if (!isValidTabId(id)) {
        if (errorOut)
            *errorOut = QStringLiteral("Invalid tab ID.");
        return false;
    }

    const QString path = tabFilePath(id);
    if (QFileInfo::exists(path) && !QFile::remove(path)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not delete tab file.");
        return false;
    }

    const qsizetype beforeLocal = m_localTabs.size();
    m_localTabs.erase(
        std::remove_if(m_localTabs.begin(), m_localTabs.end(), [&](const LibraryEntry &e) {
            return e.id == id;
        }),
        m_localTabs.end());

    const qsizetype beforeRecent = m_recentTabs.size();
    m_recentTabs.erase(
        std::remove_if(m_recentTabs.begin(), m_recentTabs.end(), [&](const LibraryEntry &e) {
            return e.id == id;
        }),
        m_recentTabs.end());

    if (m_recentTabs.size() != beforeRecent) {
        saveHistory(nullptr);
        emit recentTabsChanged();
    }
    if (m_localTabs.size() != beforeLocal) {
        emit favoriteTabsChanged();
        emit myTabsChanged();
    }
    return true;
}

bool Library::setFavorite(const TabDocument &doc, bool favorite, QString *errorOut) {
    TabDocument updated = doc;
    updated.isFavorite = favorite;
    return saveTab(updated, errorOut);
}

bool Library::recordHistory(const TabDocument &doc, QString *errorOut) {
    if (!isValidTabId(doc.id)) {
        if (errorOut)
            *errorOut = QStringLiteral("Invalid tab ID.");
        return false;
    }
    if (!QDir().mkpath(m_baseDir)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not create data directory.");
        return false;
    }

    m_recentTabs.erase(
        std::remove_if(m_recentTabs.begin(), m_recentTabs.end(), [&](const LibraryEntry &e) {
            return e.id == doc.id;
        }),
        m_recentTabs.end());

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    m_recentTabs.prepend(LibraryEntry::fromDocument(doc, nowMs));
    if (m_recentTabs.size() > MaxRecentTabs)
        m_recentTabs.resize(MaxRecentTabs);

    const bool ok = saveHistory(errorOut);
    emit recentTabsChanged();
    return ok;
}

void Library::reload() {
    loadLocalTabs();
    loadHistory();
    emit favoriteTabsChanged();
    emit myTabsChanged();
    emit recentTabsChanged();
}

QString Library::tabsDirPath() const {
    return QDir(m_baseDir).filePath(QStringLiteral("tabs"));
}

QString Library::tabFilePath(const QString &id) const {
    return QDir(tabsDirPath()).filePath(id + QStringLiteral(".json"));
}

QString Library::historyFilePath() const {
    return QDir(m_baseDir).filePath(QStringLiteral("history.json"));
}

bool Library::isValidTabId(const QString &id) const {
    return !id.isEmpty()
        && !id.contains(QLatin1Char('/'))
        && !id.contains(QLatin1Char('\\'))
        && !id.contains(QStringLiteral(".."));
}

bool Library::writeJsonAtomic(const QString &filePath, const QJsonDocument &doc, QString *errorOut) const {
    QSaveFile file(filePath);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    const QByteArray payload = doc.toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        if (errorOut)
            *errorOut = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (errorOut)
            *errorOut = file.errorString();
        return false;
    }
    return true;
}

void Library::loadLocalTabs() {
    m_localTabs.clear();
    QDir dir(tabsDirPath());
    if (!dir.exists())
        return;

    const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files);
    for (const QFileInfo &fi : files) {
        QFile file(fi.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        QJsonParseError err;
        const QJsonDocument jsonDoc = QJsonDocument::fromJson(file.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !jsonDoc.isObject())
            continue;
        TabDocument doc = TabDocument::fromJson(jsonDoc.object());
        if (doc.id.isEmpty())
            doc.id = fi.completeBaseName();
        m_localTabs.append(LibraryEntry::fromDocument(doc, fi.lastModified().toMSecsSinceEpoch()));
    }
}

void Library::loadHistory() {
    m_recentTabs.clear();
    QFile file(historyFilePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    QJsonParseError err;
    const QJsonDocument jsonDoc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !jsonDoc.isArray())
        return;

    const QJsonArray arr = jsonDoc.array();
    for (const QJsonValue &v : arr) {
        if (m_recentTabs.size() >= MaxRecentTabs)
            break;
        LibraryEntry entry = LibraryEntry::fromJson(v.toObject());
        if (!isValidTabId(entry.id))
            continue;
        const bool duplicate = std::any_of(m_recentTabs.cbegin(), m_recentTabs.cend(), [&](const LibraryEntry &e) {
            return e.id == entry.id;
        });
        if (duplicate)
            continue;
        auto localIt = std::find_if(m_localTabs.cbegin(), m_localTabs.cend(), [&](const LibraryEntry &e) {
            return e.id == entry.id;
        });
        if (localIt != m_localTabs.cend()) {
            entry.title = localIt->title;
            entry.artist = localIt->artist;
            entry.isFavorite = localIt->isFavorite;
            entry.isCustom = localIt->isCustom;
            entry.trackCount = localIt->trackCount;
            entry.instruments = localIt->instruments;
        }
        m_recentTabs.append(entry);
    }
}

bool Library::saveHistory(QString *errorOut) const {
    if (!QDir().mkpath(m_baseDir)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not create data directory.");
        return false;
    }
    QJsonArray arr;
    for (const LibraryEntry &e : m_recentTabs)
        arr.append(e.toJson());
    return writeJsonAtomic(historyFilePath(), QJsonDocument(arr), errorOut);
}

void Library::syncRecentEntry(const LibraryEntry &entry) {
    bool changed = false;
    for (LibraryEntry &recent : m_recentTabs) {
        if (recent.id == entry.id) {
            recent.title = entry.title;
            recent.artist = entry.artist;
            recent.source = entry.source;
            recent.isFavorite = entry.isFavorite;
            recent.isCustom = entry.isCustom;
            recent.trackCount = entry.trackCount;
            recent.instruments = entry.instruments;
            changed = true;
            break;
        }
    }
    if (changed) {
        saveHistory(nullptr);
        emit recentTabsChanged();
    }
}
