#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVector>

#include "library.h"

struct IndexedSong {
    QString id;
    QString title;
    QString artist;
    QString filePath;
    QString format;
    QString titleNorm;
    QString artistNorm;
    QString combinedNorm;
};

struct IndexedBand {
    QString artist;
    QString artistNorm;
    QVector<int> songIndices;
};

class TabIndex : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool indexing READ indexing NOTIFY indexingChanged)
    Q_PROPERTY(int indexedTabCount READ indexedTabCount NOTIFY indexUpdated)
    Q_PROPERTY(int indexedBandCount READ indexedBandCount NOTIFY indexUpdated)
    Q_PROPERTY(bool tabsFolderAvailable READ tabsFolderAvailable NOTIFY indexUpdated)
    Q_PROPERTY(QString tabsFolderPath READ tabsFolderPath CONSTANT)

public:
    explicit TabIndex(const QString &tabsDir = QString(), QObject *parent = nullptr);
    ~TabIndex() override;

    bool indexing() const { return m_indexing; }
    int indexedTabCount() const { return static_cast<int>(m_songs.size()); }
    int indexedBandCount() const { return static_cast<int>(m_bands.size()); }
    bool tabsFolderAvailable() const { return m_tabsFolderAvailable; }
    QString tabsFolderPath() const { return m_tabsDir; }

    void rebuildIndex();

    struct SearchResults {
        QVariantList bands;
        QVariantList songs;
    };

    SearchResults search(const QString &query,
                         const QString &scope,
                         const QVector<LibraryEntry> &localEntries) const;

    QVariantList songsForBand(const QString &artistKey,
                              const QVector<LibraryEntry> &localEntries) const;

    static QString normalizeForSearch(const QString &text);
    static QString deterministicIdForPath(const QString &relativePath);

signals:
    void indexingChanged();
    void indexUpdated();

private:
    void setIndexing(bool value);

    QString m_tabsDir;
    bool m_indexing = false;
    bool m_tabsFolderAvailable = false;
    quint64 m_generation = 0;
    QPointer<QThread> m_worker;

    QVector<IndexedSong> m_songs;
    QVector<IndexedBand> m_bands;
};
