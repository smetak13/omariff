#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <optional>

#include "tabmodel.h"

struct LibraryEntry {
    QString id;
    QString title;
    QString artist;
    QString source;
    bool isFavorite = false;
    bool isCustom = false;
    int songsterrSongId = 0;
    int trackCount = 0;
    QStringList instruments;
    qint64 updatedAtMs = 0;

    QVariantMap toVariantMap() const;
    QJsonObject toJson() const;
    static LibraryEntry fromJson(const QJsonObject &obj);
    static LibraryEntry fromDocument(const TabDocument &doc, qint64 timestampMs);
};

class Library : public QObject {
    Q_OBJECT

public:
    static constexpr int MaxRecentTabs = 10;

    explicit Library(const QString &baseDir = QString(), QObject *parent = nullptr);

    QVariantList favoriteTabs() const;
    QVariantList myTabs() const;
    QVariantList recentTabs() const;
    const QVector<LibraryEntry> &localEntries() const { return m_localTabs; }

    bool hasLocalTab(const QString &id) const;
    std::optional<TabDocument> loadTab(const QString &id) const;
    bool saveTab(const TabDocument &doc, QString *errorOut = nullptr);
    bool deleteTab(const QString &id, QString *errorOut = nullptr);
    bool setFavorite(const TabDocument &doc, bool favorite, QString *errorOut = nullptr);
    bool recordHistory(const TabDocument &doc, QString *errorOut = nullptr);
    void reload();

signals:
    void favoriteTabsChanged();
    void myTabsChanged();
    void recentTabsChanged();

private:
    QString tabsDirPath() const;
    QString tabFilePath(const QString &id) const;
    QString historyFilePath() const;
    bool isValidTabId(const QString &id) const;
    bool writeJsonAtomic(const QString &filePath, const QJsonDocument &doc, QString *errorOut) const;
    void loadLocalTabs();
    void loadHistory();
    bool saveHistory(QString *errorOut) const;
    void syncRecentEntry(const LibraryEntry &entry);

    QString m_baseDir;
    QVector<LibraryEntry> m_localTabs;
    QVector<LibraryEntry> m_recentTabs;
};
