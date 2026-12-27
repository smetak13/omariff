#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <optional>

#include "audiosyncengine.h"
#include "filepicker.h"
#include "gpimporter.h"
#include "library.h"
#include "midiengine.h"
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
    Q_PROPERTY(QVariantList currentTracks READ currentTracks NOTIFY tracksChanged)
    Q_PROPERTY(int documentRevision READ documentRevision NOTIFY documentRevisionChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(int playheadMeasure READ playheadMeasure NOTIFY playheadChanged)
    Q_PROPERTY(int playheadBeat READ playheadBeat NOTIFY playheadChanged)
    Q_PROPERTY(bool countInActive READ countInActive NOTIFY countInStateChanged)
    Q_PROPERTY(int countInBeat READ countInBeat NOTIFY countInStateChanged)
    Q_PROPERTY(int countInTotalBeats READ countInTotalBeats NOTIFY countInStateChanged)
    Q_PROPERTY(QString audioSource READ audioSource WRITE setAudioSource NOTIFY audioSourceChanged)
    Q_PROPERTY(bool originalAudioLocked READ originalAudioLocked NOTIFY transposeChanged)
    Q_PROPERTY(bool audioLoading READ audioLoading NOTIFY audioLoadingChanged)
    Q_PROPERTY(QString audioStatus READ audioStatus NOTIFY audioStatusChanged)
    Q_PROPERTY(bool hasYoutubeVideoId READ hasYoutubeVideoId NOTIFY currentTabChanged)
    Q_PROPERTY(bool metronomeEnabled READ metronomeEnabled WRITE setMetronomeEnabled NOTIFY metronomeEnabledChanged)
    Q_PROPERTY(int countInBars READ countInBars WRITE setCountInBars NOTIFY countInBarsChanged)
    Q_PROPERTY(bool loopEnabled READ loopEnabled WRITE setLoopEnabled NOTIFY loopChanged)
    Q_PROPERTY(int loopStartMeasure READ loopStartMeasure NOTIFY loopChanged)
    Q_PROPERTY(int loopEndMeasure READ loopEndMeasure NOTIFY loopChanged)
    Q_PROPERTY(int speedPercent READ speedPercent WRITE setSpeedPercent NOTIFY speedChanged)
    Q_PROPERTY(bool gradualSpeedupEnabled READ gradualSpeedupEnabled WRITE setGradualSpeedupEnabled NOTIFY gradualSpeedupChanged)
    Q_PROPERTY(int gradualStartPercent READ gradualStartPercent WRITE setGradualStartPercent NOTIFY gradualSpeedupChanged)
    Q_PROPERTY(int gradualStepPercent READ gradualStepPercent WRITE setGradualStepPercent NOTIFY gradualSpeedupChanged)
    Q_PROPERTY(int gradualTargetPercent READ gradualTargetPercent WRITE setGradualTargetPercent NOTIFY gradualSpeedupChanged)
    Q_PROPERTY(int transposeSemitones READ transposeSemitones WRITE setTransposeSemitones NOTIFY transposeChanged)
    Q_PROPERTY(QString activeTrackTuningLabel READ activeTrackTuningLabel NOTIFY activeTrackTuningChanged)
    Q_PROPERTY(bool activeTrackIsDrums READ activeTrackIsDrums NOTIFY activeTrackIndexChanged)
    Q_PROPERTY(bool editMode READ editMode WRITE setEditMode NOTIFY editModeChanged)
    Q_PROPERTY(bool mixerOpen READ mixerOpen WRITE setMixerOpen NOTIFY mixerOpenChanged)
    Q_PROPERTY(bool tunerOpen READ tunerOpen WRITE setTunerOpen NOTIFY tunerOpenChanged)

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
    int documentRevision() const { return m_documentRevision; }
    bool playing() const { return m_playing; }
    int playheadMeasure() const { return m_playheadMeasure; }
    int playheadBeat() const { return m_playheadBeat; }
    bool countInActive() const { return m_countInActive; }
    int countInBeat() const { return m_countInBeat; }
    int countInTotalBeats() const { return m_countInTotalBeats; }
    QString audioSource() const { return m_transposeSemitones != 0 ? QStringLiteral("midi") : m_audioSource; }
    bool originalAudioLocked() const { return m_transposeSemitones != 0; }
    bool audioLoading() const { return m_audioSyncEngine.isLoading(); }
    QString audioStatus() const { return m_audioSyncEngine.statusMessage(); }
    bool hasYoutubeVideoId() const { return !m_currentTab.youtubeVideoId.trimmed().isEmpty(); }
    bool metronomeEnabled() const { return m_metronomeEnabled; }
    int countInBars() const { return m_countInBars; }
    bool loopEnabled() const { return m_loopEnabled; }
    int loopStartMeasure() const { return m_loopStartMeasure; }
    int loopEndMeasure() const { return m_loopEndMeasure; }
    int speedPercent() const { return m_speedPercent; }
    bool gradualSpeedupEnabled() const { return m_gradualSpeedupEnabled; }
    int gradualStartPercent() const { return m_gradualStartPercent; }
    int gradualStepPercent() const { return m_gradualStepPercent; }
    int gradualTargetPercent() const { return m_gradualTargetPercent; }
    int transposeSemitones() const { return m_transposeSemitones; }
    QString activeTrackTuningLabel() const;
    bool activeTrackIsDrums() const;
    bool editMode() const { return m_editMode; }
    bool mixerOpen() const { return m_mixerOpen; }
    bool tunerOpen() const { return m_tunerOpen; }

    Q_INVOKABLE void showHome();
    Q_INVOKABLE void showPlayer();
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void stopPlayback();
    Q_INVOKABLE void cancelAudioDownload();
    Q_INVOKABLE void seekTo(int measureIndex, int beatIndex);
    Q_INVOKABLE void jumpToStart();
    Q_INVOKABLE void setAudioSource(const QString &source);
    Q_INVOKABLE void setMetronomeEnabled(bool enabled);
    Q_INVOKABLE void setCountInBars(int bars);
    Q_INVOKABLE void setLoopEnabled(bool enabled);
    Q_INVOKABLE void setLoopRange(int startMeasure, int endMeasure);
    Q_INVOKABLE void clearLoopRange();
    Q_INVOKABLE void setSpeedPercent(int percent);
    Q_INVOKABLE void setGradualSpeedupEnabled(bool enabled);
    Q_INVOKABLE void setGradualStartPercent(int percent);
    Q_INVOKABLE void setGradualStepPercent(int percent);
    Q_INVOKABLE void setGradualTargetPercent(int percent);
    Q_INVOKABLE void setTransposeSemitones(int semitones);
    Q_INVOKABLE void setEditMode(bool enabled);
    Q_INVOKABLE void setMixerOpen(bool open);
    Q_INVOKABLE void setTunerOpen(bool open);
    Q_INVOKABLE void setTrackMuted(int trackIndex, bool muted);
    Q_INVOKABLE void setTrackSolo(int trackIndex, bool solo);
    Q_INVOKABLE void setTrackVolume(int trackIndex, double volume);
    Q_INVOKABLE void resetMixer();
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
    void tracksChanged();
    void documentRevisionChanged();
    void playingChanged();
    void playheadChanged();
    void countInStateChanged();
    void audioSourceChanged();
    void audioLoadingChanged();
    void audioStatusChanged();
    void metronomeEnabledChanged();
    void countInBarsChanged();
    void loopChanged();
    void speedChanged();
    void gradualSpeedupChanged();
    void transposeChanged();
    void activeTrackTuningChanged();
    void editModeChanged();
    void mixerOpenChanged();
    void tunerOpenChanged();

private:
    struct PendingIndexedOpen {
        QString id;
        QString fallbackTitle;
        QString fallbackArtist;
    };

    void setCurrentView(const QString &view);
    void setErrorMessage(const QString &message);
    void updatePlayingState();
    void recomputeSearch();
    void recomputeSelectedBand();

    QString m_currentView = QStringLiteral("home");
    Library m_library;
    TabIndex m_tabIndex;
    GpImporter m_gpImporter;
    MidiEngine m_midiEngine;
    AudioSyncEngine m_audioSyncEngine;
    FilePicker *m_filePicker = nullptr;
    TabDocument m_currentTab;
    int m_activeTrackIndex = 0;
    int m_documentRevision = 0;
    bool m_playing = false;
    bool m_midiPlaying = false;
    bool m_audioPlaying = false;
    int m_playheadMeasure = 0;
    int m_playheadBeat = 0;
    bool m_countInActive = false;
    int m_countInBeat = 0;
    int m_countInTotalBeats = 0;
    QString m_audioSource = QStringLiteral("midi");
    bool m_metronomeEnabled = false;
    int m_countInBars = 0;
    bool m_loopEnabled = false;
    int m_loopStartMeasure = -1;
    int m_loopEndMeasure = -1;
    int m_speedPercent = 100;
    bool m_gradualSpeedupEnabled = false;
    int m_gradualStartPercent = 50;
    int m_gradualStepPercent = 5;
    int m_gradualTargetPercent = 100;
    int m_transposeSemitones = 0;
    bool m_editMode = false;
    bool m_mixerOpen = false;
    bool m_tunerOpen = false;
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
