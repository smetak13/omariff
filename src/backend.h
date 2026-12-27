#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include "filepicker.h"
#include "gpimporter.h"
#include "library.h"
#include "songsterrclient.h"
#include "tabmodel.h"

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentView READ currentView NOTIFY currentViewChanged)
    Q_PROPERTY(QVariantList favoriteTabs READ favoriteTabs NOTIFY favoriteTabsChanged)
    Q_PROPERTY(QVariantList myTabs READ myTabs NOTIFY myTabsChanged)
    Q_PROPERTY(QVariantList recentTabs READ recentTabs NOTIFY recentTabsChanged)
    Q_PROPERTY(QVariantList tuningPresets READ tuningPresets CONSTANT)
    Q_PROPERTY(bool hasCurrentTab READ hasCurrentTab NOTIFY currentTabChanged)
    Q_PROPERTY(QString currentTabId READ currentTabId NOTIFY currentTabChanged)
    Q_PROPERTY(QString currentTabTitle READ currentTabTitle NOTIFY currentTabChanged)
    Q_PROPERTY(QString currentTabArtist READ currentTabArtist NOTIFY currentTabChanged)
    Q_PROPERTY(bool currentTabIsFavorite READ currentTabIsFavorite NOTIFY currentTabChanged)
    Q_PROPERTY(bool currentTabIsCustom READ currentTabIsCustom NOTIFY currentTabChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    Q_PROPERTY(bool loadingTab READ loadingTab NOTIFY loadingTabChanged)
    Q_PROPERTY(bool importingTab READ importingTab NOTIFY importingTabChanged)
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchResultsChanged)
    Q_PROPERTY(int activeTrackIndex READ activeTrackIndex WRITE setActiveTrackIndex NOTIFY activeTrackIndexChanged)
    Q_PROPERTY(QVariantList currentTracks READ currentTracks NOTIFY currentTabChanged)

public:
    explicit Backend(QObject *parent = nullptr, FilePicker *filePicker = nullptr);

    QString currentView() const { return m_currentView; }
    QVariantList favoriteTabs() const { return m_library.favoriteTabs(); }
    QVariantList myTabs() const { return m_library.myTabs(); }
    QVariantList recentTabs() const { return m_library.recentTabs(); }
    QVariantList tuningPresets() const;

    bool hasCurrentTab() const { return m_currentTab.isValid(); }
    QString currentTabId() const { return m_currentTab.id; }
    QString currentTabTitle() const { return m_currentTab.title; }
    QString currentTabArtist() const { return m_currentTab.artist; }
    bool currentTabIsFavorite() const { return m_currentTab.isFavorite; }
    bool currentTabIsCustom() const { return m_currentTab.isCustom; }
    QString errorMessage() const { return m_errorMessage; }
    bool searching() const { return m_songsterr.searching(); }
    bool loadingTab() const { return m_songsterr.loadingTab(); }
    bool importingTab() const { return m_gpImporter.importing(); }
    QVariantList searchResults() const { return m_songsterr.searchResults(); }
    int activeTrackIndex() const { return m_activeTrackIndex; }
    void setActiveTrackIndex(int index);
    QVariantList currentTracks() const;

    Q_INVOKABLE void showHome();
    Q_INVOKABLE void showPlayer();
    Q_INVOKABLE bool openLocalTab(const QString &id);
    Q_INVOKABLE void toggleFavorite(const QString &id = QString());
    Q_INVOKABLE bool saveCurrentTab();
    Q_INVOKABLE bool deleteLocalTab(const QString &id);
    Q_INVOKABLE bool createNewTab(const QString &title,
                                  const QString &artist,
                                  int tempo,
                                  int timeSigNum,
                                  int timeSigDen,
                                  int instrument,
                                  const QVariantList &tuning,
                                  bool isDrums);
    Q_INVOKABLE QString tuningLabel(const QVariantList &tuning, int transposeSemitones = 0) const;
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void searchSongsterr(const QString &query);
    Q_INVOKABLE void clearSongsterrSearch();
    Q_INVOKABLE void openSongsterrTab(int songId,
                                      const QString &title = QString(),
                                      const QString &artist = QString());
    Q_INVOKABLE void cancelSongsterrLoad();
    Q_INVOKABLE void importGuitarPro();
    Q_INVOKABLE void importGuitarProFile(const QString &filePath);
    Q_INVOKABLE void cancelImport();

    const TabDocument &currentDocument() const { return m_currentTab; }
    TabDocument &currentDocument() { return m_currentTab; }
    Library &library() { return m_library; }
    void openDocument(const TabDocument &doc);

signals:
    void currentViewChanged();
    void favoriteTabsChanged();
    void myTabsChanged();
    void recentTabsChanged();
    void currentTabChanged();
    void errorMessageChanged();
    void searchingChanged();
    void loadingTabChanged();
    void importingTabChanged();
    void searchResultsChanged();
    void activeTrackIndexChanged();

private:
    void setCurrentView(const QString &view);
    void setErrorMessage(const QString &message);

    QString m_currentView = QStringLiteral("home");
    Library m_library;
    SongsterrClient m_songsterr;
    GpImporter m_gpImporter;
    FilePicker *m_filePicker = nullptr;
    TabDocument m_currentTab;
    int m_activeTrackIndex = 0;
    QString m_errorMessage;
};
