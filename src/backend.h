#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <optional>

#include "filepicker.h"
#include "gpimporter.h"
#include "library.h"
#include "tabindex.h"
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
    Q_PROPERTY(bool importingTab READ importingTab NOTIFY importingTabChanged)
    Q_PROPERTY(bool indexingTabs READ indexingTabs NOTIFY indexingTabsChanged)
    Q_PROPERTY(int indexedTabCount READ indexedTabCount NOTIFY tabIndexChanged)
    Q_PROPERTY(int indexedBandCount READ indexedBandCount NOTIFY tabIndexChanged)
    Q_PROPERTY(bool tabsFolderAvailable READ tabsFolderAvailable NOTIFY tabIndexChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery NOTIFY searchResultsChanged)
    Q_PROPERTY(QString searchScope READ searchScope WRITE setSearchScope NOTIFY searchScopeChanged)
    Q_PROPERTY(QVariantList searchBands READ searchBands NOTIFY searchResultsChanged)
    Q_PROPERTY(QVariantList searchSongs READ searchSongs NOTIFY searchResultsChanged)
    Q_PROPERTY(QString selectedBandName READ selectedBandName NOTIFY selectedBandChanged)
    Q_PROPERTY(QString selectedBandKey READ selectedBandKey NOTIFY selectedBandChanged)
    Q_PROPERTY(QVariantList selectedBandSongs READ selectedBandSongs NOTIFY selectedBandChanged)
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
    bool importingTab() const { return m_gpImporter.importing(); }
    bool indexingTabs() const { return m_tabIndex.indexing(); }
    int indexedTabCount() const { return m_tabIndex.indexedTabCount(); }
    int indexedBandCount() const { return m_tabIndex.indexedBandCount(); }
    bool tabsFolderAvailable() const { return m_tabIndex.tabsFolderAvailable(); }
    QString searchQuery() const { return m_searchQuery; }
    QString searchScope() const { return m_searchScope; }
    void setSearchScope(const QString &scope);
    QVariantList searchBands() const { return m_searchBands; }
    QVariantList searchSongs() const { return m_searchSongs; }
    QString selectedBandName() const { return m_selectedBandName; }
    QString selectedBandKey() const { return m_selectedBandKey; }
    QVariantList selectedBandSongs() const { return m_selectedBandSongs; }
    int activeTrackIndex() const { return m_activeTrackIndex; }
    void setActiveTrackIndex(int index);
    QVariantList currentTracks() const;

    Q_INVOKABLE void showHome();
    Q_INVOKABLE void showPlayer();
    Q_INVOKABLE bool openLocalTab(const QString &id);
    Q_INVOKABLE void openIndexedTab(const QString &id,
                                    const QString &filePath,
                                    const QString &fallbackTitle = QString(),
                                    const QString &fallbackArtist = QString());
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
    Q_INVOKABLE void searchTabs(const QString &query, const QString &scope = QString());
    Q_INVOKABLE void clearSearch();
    Q_INVOKABLE void selectBand(const QString &artistName, const QString &artistKey);
    Q_INVOKABLE void clearSelectedBand();
    Q_INVOKABLE void refreshTabIndex();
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
    void importingTabChanged();
    void indexingTabsChanged();
    void tabIndexChanged();
    void searchScopeChanged();
    void searchResultsChanged();
    void selectedBandChanged();
    void activeTrackIndexChanged();

private:
    struct PendingIndexedOpen {
        QString id;
        QString fallbackTitle;
        QString fallbackArtist;
    };

    void setCurrentView(const QString &view);
    void setErrorMessage(const QString &message);
    void recomputeSearch();
    void recomputeSelectedBand();

    QString m_currentView = QStringLiteral("home");
    Library m_library;
    TabIndex m_tabIndex;
    GpImporter m_gpImporter;
    FilePicker *m_filePicker = nullptr;
    TabDocument m_currentTab;
    int m_activeTrackIndex = 0;
    QString m_errorMessage;

    QString m_searchQuery;
    QString m_searchScope = QStringLiteral("all");
    QVariantList m_searchBands;
    QVariantList m_searchSongs;
    QString m_selectedBandName;
    QString m_selectedBandKey;
    QVariantList m_selectedBandSongs;
    std::optional<PendingIndexedOpen> m_pendingIndexedOpen;
};
