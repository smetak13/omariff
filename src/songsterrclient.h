#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <optional>

#include "tabmodel.h"

class QNetworkReply;

class SongsterrClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    Q_PROPERTY(bool loadingTab READ loadingTab NOTIFY loadingTabChanged)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchResultsChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit SongsterrClient(QObject *parent = nullptr);

    bool searching() const { return m_searching; }
    bool loadingTab() const { return m_loadingTab; }
    QVariantList searchResults() const { return m_searchResults; }
    QString errorMessage() const { return m_errorMessage; }

    void search(const QString &query);
    void clearSearch();
    void loadTab(int songId,
                 const QString &fallbackTitle = QString(),
                 const QString &fallbackArtist = QString());
    void cancelLoad();
    void clearError();

signals:
    void searchingChanged();
    void loadingTabChanged();
    void searchResultsChanged();
    void errorMessageChanged();
    void tabLoaded(const TabDocument &doc);
    void loadFailed(const QString &error);

private:
    struct TrackMeta {
        QString name;
        int instrument = 30;
        bool isDrums = false;
        QVector<int> tuning;
        int capo = 0;
        double volume = 1.0;
        QString hash;
    };

    struct LoadContext {
        int generation = 0;
        int songId = 0;
        int revisionId = 0;
        QString image;
        QString title;
        QString artist;
        QStringList cdnHosts;
        QVector<TrackMeta> trackMetas;
        QVector<std::optional<Track>> parsedTracks;
        int pendingTracks = 0;
        bool videoPointsDone = false;
        QString youtubeVideoId;
        QVector<SyncPoint> syncPoints;
        QString lastTrackError;
    };

    void setSearching(bool value);
    void setLoadingTab(bool value);
    void setSearchResults(const QVariantList &results);
    void setErrorMessage(const QString &message);

    void abortLoadReplies();
    void handleMetaReply(QNetworkReply *reply, int generation);
    void fetchTrack(int generation, int trackIndex, int hostAttempt);
    void fetchVideoPoints(int generation);
    void tryFinishLoad(int generation);

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_searchReply;
    QVector<QPointer<QNetworkReply>> m_loadReplies;

    bool m_searching = false;
    bool m_loadingTab = false;
    QVariantList m_searchResults;
    QString m_errorMessage;

    int m_loadGeneration = 0;
    std::optional<LoadContext> m_loadCtx;
};
