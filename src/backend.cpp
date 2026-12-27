#include "backend.h"
#include "portalfilepicker.h"

#include <QVariantMap>

namespace {

QVector<int> variantListToTuning(const QVariantList &list) {
    QVector<int> tuning;
    tuning.reserve(list.size());
    for (const QVariant &v : list)
        tuning.append(v.toInt());
    return tuning;
}

int defaultTrackIndex(const TabDocument &doc) {
    for (int i = 0; i < doc.tracks.size(); ++i) {
        const Track &t = doc.tracks[i];
        if (!t.isDrums && t.instrument >= 24 && t.instrument <= 31)
            return i;
    }
    for (int i = 0; i < doc.tracks.size(); ++i) {
        const Track &t = doc.tracks[i];
        if (!t.isDrums && t.name.contains(QStringLiteral("guitar"), Qt::CaseInsensitive))
            return i;
    }
    return 0;
}

QString normalizeScope(const QString &scope) {
    if (scope == QLatin1String("bands") || scope == QLatin1String("songs"))
        return scope;
    return QStringLiteral("all");
}

}

Backend::Backend(QObject *parent, FilePicker *filePicker)
    : QObject(parent)
    , m_library(QString(), this)
    , m_tabIndex(QString(), this)
    , m_gpImporter(this)
    , m_tabEditor(this)
    , m_midiEngine(this)
    , m_audioSyncEngine(this)
    , m_tunerEngine(this)
    , m_filePicker(filePicker ? filePicker : new PortalFilePicker(this)) {
    connect(&m_library, &Library::favoriteTabsChanged, this, [this]() {
        emit favoriteTabsChanged();
        if (!m_searchQuery.isEmpty())
            recomputeSearch();
        if (!m_selectedBandKey.isEmpty())
            recomputeSelectedBand();
    });
    connect(&m_library, &Library::myTabsChanged, this, [this]() {
        emit myTabsChanged();
        if (!m_searchQuery.isEmpty())
            recomputeSearch();
        if (!m_selectedBandKey.isEmpty())
            recomputeSelectedBand();
    });
    connect(&m_library, &Library::recentTabsChanged, this, &Backend::recentTabsChanged);

    connect(&m_tabIndex, &TabIndex::indexingChanged, this, &Backend::indexingTabsChanged);
    connect(&m_tabIndex, &TabIndex::indexUpdated, this, [this]() {
        emit tabIndexChanged();
        if (!m_searchQuery.isEmpty())
            recomputeSearch();
        if (!m_selectedBandKey.isEmpty())
            recomputeSelectedBand();
    });

    connect(m_filePicker, &FilePicker::fileSelected, this, &Backend::importGuitarProFile);
    connect(m_filePicker, &FilePicker::failed, this, &Backend::setErrorMessage);

    connect(&m_gpImporter, &GpImporter::importingChanged, this, &Backend::importingTabChanged);
    connect(&m_gpImporter, &GpImporter::importFinished, this, [this](TabDocument doc) {
        if (m_pendingIndexedOpen.has_value()) {
            const PendingIndexedOpen pending = *m_pendingIndexedOpen;
            m_pendingIndexedOpen.reset();
            doc.id = pending.id;
            doc.source = QStringLiteral("tabs-folder");
            doc.isCustom = false;
            if (!pending.fallbackTitle.isEmpty())
                doc.title = pending.fallbackTitle;
            if (!pending.fallbackArtist.isEmpty())
                doc.artist = pending.fallbackArtist;
            if (const std::optional<TabDocument> existing = m_library.loadTab(doc.id); existing.has_value()) {
                doc.isFavorite = existing->isFavorite;
                doc.isCustom = existing->isCustom;
            }
        }
        QString err;
        if (!m_library.saveTab(doc, &err)) {
            setErrorMessage(err);
            return;
        }
        clearError();
        openDocument(doc);
    });
    connect(&m_gpImporter, &GpImporter::importFailed, this, [this](const QString &err) {
        m_pendingIndexedOpen.reset();
        setErrorMessage(err);
    });

    connect(&m_tabEditor, &TabEditor::cursorChanged, this, [this]() {
        emit editorCursorChanged();
        emit editorStateChanged();
    });
    connect(&m_tabEditor, &TabEditor::stateChanged, this, &Backend::editorStateChanged);

    connect(&m_midiEngine, &MidiEngine::playingChanged, this, [this](bool playing) {
        m_midiPlaying = playing;
        updatePlayingState();
    });
    connect(&m_midiEngine, &MidiEngine::playheadUpdated, this, [this](int measureIndex, int beatIndex) {
        if (audioSource() != QLatin1String("midi"))
            return;
        if (m_playheadMeasure == measureIndex && m_playheadBeat == beatIndex)
            return;
        m_playheadMeasure = measureIndex;
        m_playheadBeat = beatIndex;
        emit playheadChanged();
    });
    connect(&m_midiEngine, &MidiEngine::countInUpdated, this, [this](bool active, int beat, int total) {
        if (audioSource() != QLatin1String("midi"))
            return;
        if (m_countInActive == active && m_countInBeat == beat && m_countInTotalBeats == total)
            return;
        m_countInActive = active;
        m_countInBeat = beat;
        m_countInTotalBeats = total;
        emit countInStateChanged();
    });
    connect(&m_midiEngine, &MidiEngine::speedPercentUpdated, this, [this](int percent) {
        if (audioSource() != QLatin1String("midi"))
            return;
        const int clamped = qBound(25, percent, 200);
        m_audioSyncEngine.setSpeedPercent(clamped);
        if (m_speedPercent == clamped)
            return;
        m_speedPercent = clamped;
        emit speedChanged();
    });
    connect(&m_midiEngine, &MidiEngine::playbackFinished, this, [this]() {
        if (audioSource() != QLatin1String("midi"))
            return;
        jumpToStart();
    });
    connect(&m_midiEngine, &MidiEngine::errorOccurred, this, &Backend::setErrorMessage);

    connect(&m_audioSyncEngine, &AudioSyncEngine::playingChanged, this, [this](bool playing) {
        m_audioPlaying = playing;
        updatePlayingState();
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::playheadUpdated, this, [this](int measureIndex, int beatIndex) {
        if (audioSource() != QLatin1String("original"))
            return;
        if (m_playheadMeasure == measureIndex && m_playheadBeat == beatIndex)
            return;
        m_playheadMeasure = measureIndex;
        m_playheadBeat = beatIndex;
        emit playheadChanged();
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::countInUpdated, this, [this](bool active, int beat, int total) {
        if (audioSource() != QLatin1String("original"))
            return;
        if (m_countInActive == active && m_countInBeat == beat && m_countInTotalBeats == total)
            return;
        m_countInActive = active;
        m_countInBeat = beat;
        m_countInTotalBeats = total;
        emit countInStateChanged();
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::speedPercentUpdated, this, [this](int percent) {
        if (audioSource() != QLatin1String("original"))
            return;
        const int clamped = qBound(25, percent, 200);
        m_midiEngine.setSpeedPercent(clamped);
        if (m_speedPercent == clamped)
            return;
        m_speedPercent = clamped;
        emit speedChanged();
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::loadingChanged, this, &Backend::audioLoadingChanged);
    connect(&m_audioSyncEngine, &AudioSyncEngine::statusChanged, this, &Backend::audioStatusChanged);
    connect(&m_audioSyncEngine, &AudioSyncEngine::audioOffsetChanged, this, [this](int offsetMs, bool isAuto) {
        if (m_audioOffsetMs == offsetMs && m_audioOffsetAuto == isAuto)
            return;
        m_audioOffsetMs = offsetMs;
        m_audioOffsetAuto = isAuto;
        emit audioOffsetChanged();
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::audioCached, this, [this](const QString &cacheKey) {
        if (!m_currentTab.isValid() || cacheKey.isEmpty() || m_currentTab.audioCacheKey == cacheKey)
            return;
        m_currentTab.audioCacheKey = cacheKey;
        m_tabEditor.syncAudioCacheKey(m_currentTab);
        if (m_library.hasLocalTab(m_currentTab.id))
            m_library.saveTab(m_currentTab);
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::playbackFinished, this, [this]() {
        if (audioSource() != QLatin1String("original"))
            return;
        jumpToStart();
    });
    connect(&m_audioSyncEngine, &AudioSyncEngine::errorOccurred, this, &Backend::setErrorMessage);

    connect(&m_tunerEngine, &TunerEngine::devicesChanged, this, &Backend::tunerDevicesChanged);
    connect(&m_tunerEngine, &TunerEngine::modeChanged, this, &Backend::tunerModeChanged);
    connect(&m_tunerEngine, &TunerEngine::targetStringsChanged, this, &Backend::tunerTargetStringsChanged);
    connect(&m_tunerEngine, &TunerEngine::readingChanged, this, &Backend::tunerReadingChanged);
    connect(&m_tunerEngine, &TunerEngine::statusChanged, this, &Backend::tunerStatusChanged);

    m_tabIndex.rebuildIndex();
}

QVariantList Backend::tuningPresets() const {
    QVariantList out;
    const QVector<TuningPreset> presets = ::tuningPresets();
    out.reserve(presets.size());
    for (const TuningPreset &preset : presets) {
        QVariantList notes;
        notes.reserve(preset.tuning.size());
        for (int midi : preset.tuning)
            notes.append(midi);
        out.append(QVariantMap{
            {QStringLiteral("name"), preset.name},
            {QStringLiteral("category"), preset.category},
            {QStringLiteral("tuning"), notes}
        });
    }
    return out;
}

void Backend::showHome() {
    m_audioSyncEngine.cancelDownload();
    if (m_midiPlaying)
        m_midiEngine.pause();
    if (m_audioPlaying)
        m_audioSyncEngine.pause();
    setTunerOpen(false);
    setCurrentView(QStringLiteral("home"));
}

void Backend::showPlayer() {
    setCurrentView(QStringLiteral("player"));
}

bool Backend::openLocalTab(const QString &id) {
    const std::optional<TabDocument> loaded = m_library.loadTab(id);
    if (!loaded.has_value()) {
        setErrorMessage(QStringLiteral("Could not open local tab."));
        return false;
    }
    clearError();
    openDocument(*loaded);
    return true;
}

void Backend::openIndexedTab(const QString &id,
                             const QString &filePath,
                             const QString &fallbackTitle,
                             const QString &fallbackArtist) {
    if (!id.isEmpty()) {
        if (std::optional<TabDocument> cached = m_library.loadTab(id); cached.has_value()) {
            const bool needsRefresh = !cached->isCustom
                && cached->formatVersion < kCurrentTabFormatVersion
                && !filePath.trimmed().isEmpty();
            if (!needsRefresh) {
                if (!cached->isCustom && cached->source == QLatin1String("tabs-folder")) {
                    bool metaChanged = false;
                    if (!fallbackTitle.trimmed().isEmpty() && cached->title != fallbackTitle) {
                        cached->title = fallbackTitle;
                        metaChanged = true;
                    }
                    if (!fallbackArtist.trimmed().isEmpty() && cached->artist != fallbackArtist) {
                        cached->artist = fallbackArtist;
                        metaChanged = true;
                    }
                    if (metaChanged)
                        m_library.saveTab(*cached);
                }
                clearError();
                openDocument(*cached);
                return;
            }
        }
    }
    if (filePath.trimmed().isEmpty()) {
        setErrorMessage(QStringLiteral("Could not locate tab file."));
        return;
    }
    clearError();
    m_pendingIndexedOpen = PendingIndexedOpen{id, fallbackTitle, fallbackArtist};
    m_gpImporter.importFile(filePath);
}

void Backend::toggleFavorite(const QString &id) {
    QString err;
    if (id.isEmpty() || (m_currentTab.isValid() && m_currentTab.id == id)) {
        if (!m_currentTab.isValid())
            return;
        const bool nextFavorite = !m_currentTab.isFavorite;
        if (!m_library.setFavorite(m_currentTab, nextFavorite, &err)) {
            setErrorMessage(err);
            return;
        }
        m_currentTab.isFavorite = nextFavorite;
        m_tabEditor.updateSavedFavorite(nextFavorite);
        clearError();
        emit currentTabChanged();
        return;
    }

    const std::optional<TabDocument> loaded = m_library.loadTab(id);
    if (!loaded.has_value()) {
        setErrorMessage(QStringLiteral("Could not find tab to update favorite."));
        return;
    }
    if (!m_library.setFavorite(*loaded, !loaded->isFavorite, &err)) {
        setErrorMessage(err);
        return;
    }
    clearError();
}

bool Backend::saveCurrentTab() {
    if (!m_currentTab.isValid())
        return false;
    m_currentTab.isCustom = true;
    if (m_currentTab.source == QLatin1String("songsterr"))
        m_currentTab.source = QStringLiteral("local");
    m_currentTab.playbackSettings = currentPlaybackSettings();
    QString err;
    if (!m_library.saveTab(m_currentTab, &err)) {
        setErrorMessage(err);
        return false;
    }
    m_tabEditor.markSaved(m_currentTab);
    m_library.recordHistory(m_currentTab);
    clearError();
    emit currentTabChanged();
    emit editorStateChanged();
    return true;
}

bool Backend::deleteLocalTab(const QString &id) {
    QString err;
    if (!m_library.deleteTab(id, &err)) {
        setErrorMessage(err);
        return false;
    }
    if (m_currentTab.isValid() && m_currentTab.id == id) {
        m_midiEngine.stop();
        m_audioSyncEngine.stop();
        m_currentTab = TabDocument{};
        m_tabEditor.resetForDocument(m_currentTab);
        m_midiEngine.setDocument(m_currentTab, 0);
        m_audioSyncEngine.setDocument(m_currentTab, 0);
        setTunerOpen(false);
        syncTunerTuning();
        emit currentTabChanged();
        emit tracksChanged();
        setCurrentView(QStringLiteral("home"));
    }
    clearError();
    return true;
}

bool Backend::createNewTab(const QString &title,
                           const QString &artist,
                           int tempo,
                           int timeSigNum,
                           int timeSigDen,
                           int instrument,
                           const QVariantList &tuning,
                           bool isDrums) {
    const TabDocument doc = createBlankDocument(
        title,
        artist,
        tempo,
        timeSigNum,
        timeSigDen,
        instrument,
        variantListToTuning(tuning),
        isDrums);
    QString err;
    if (!m_library.saveTab(doc, &err)) {
        setErrorMessage(err);
        return false;
    }
    clearError();
    openDocument(doc);
    return true;
}

QString Backend::tuningLabel(const QVariantList &tuning, int transposeSemitones) const {
    return ::tuningLabel(variantListToTuning(tuning), transposeSemitones);
}

void Backend::setSearchScope(const QString &scope) {
    const QString normalized = normalizeScope(scope);
    if (m_searchScope == normalized)
        return;
    m_searchScope = normalized;
    emit searchScopeChanged();
    if (!m_searchQuery.isEmpty())
        recomputeSearch();
}

void Backend::setActiveTrackIndex(int index) {
    if (m_currentTab.tracks.isEmpty())
        index = 0;
    else
        index = qBound(0, index, static_cast<int>(m_currentTab.tracks.size()) - 1);
    if (m_activeTrackIndex == index)
        return;
    m_activeTrackIndex = index;
    ++m_documentRevision;
    m_tabEditor.clampCursor(m_currentTab, index);
    m_midiEngine.setActiveTrackIndex(index);
    m_audioSyncEngine.setActiveTrackIndex(index);
    syncTunerTuning();
    emit activeTrackIndexChanged();
    emit activeTrackTuningChanged();
    emit documentRevisionChanged();
    emit editorStateChanged();
}

QVariantList Backend::currentTracks() const {
    QVariantList out;
    out.reserve(m_currentTab.tracks.size());
    for (int i = 0; i < m_currentTab.tracks.size(); ++i) {
        const Track &t = m_currentTab.tracks[i];
        out.append(QVariantMap{
            {QStringLiteral("index"), i},
            {QStringLiteral("name"), t.name},
            {QStringLiteral("instrument"), t.instrument},
            {QStringLiteral("instrumentName"), gmInstrumentName(t.instrument, t.isDrums)},
            {QStringLiteral("isDrums"), t.isDrums},
            {QStringLiteral("tuningLabel"), t.isDrums ? QStringLiteral("Drums") : ::tuningLabel(t.tuning)},
            {QStringLiteral("volume"), t.volume},
            {QStringLiteral("muted"), t.muted},
            {QStringLiteral("solo"), t.solo}
        });
    }
    return out;
}

QString Backend::activeTrackTuningLabel() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return {};
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    if (t.isDrums)
        return QStringLiteral("Drums");
    return ::tuningLabel(t.tuning, m_transposeSemitones);
}

bool Backend::activeTrackIsDrums() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return false;
    return m_currentTab.tracks[m_activeTrackIndex].isDrums;
}

void Backend::togglePlay() {
    if (!m_currentTab.isValid())
        return;
    if (m_playing) {
        if (m_midiPlaying)
            m_midiEngine.pause();
        if (m_audioPlaying)
            m_audioSyncEngine.pause();
        return;
    }
    if (audioSource() == QLatin1String("original")) {
        if (m_audioSyncEngine.isLoading()) {
            m_audioSyncEngine.cancelDownload();
            return;
        }
        clearError();
        if (m_midiPlaying)
            m_midiEngine.pause();
        m_audioSyncEngine.play();
        return;
    }
    clearError();
    m_audioSyncEngine.cancelDownload();
    if (m_audioPlaying)
        m_audioSyncEngine.pause();
    m_midiEngine.play();
}

void Backend::stopPlayback() {
    m_midiEngine.stop();
    m_audioSyncEngine.stop();
    m_midiPlaying = false;
    m_audioPlaying = false;
    updatePlayingState();
    jumpToStart();
}

void Backend::cancelAudioDownload() {
    m_audioSyncEngine.cancelDownload();
}

void Backend::seekTo(int measureIndex, int beatIndex) {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return;
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    if (t.measures.isEmpty())
        return;
    const int clampedMeasure = qBound(0, measureIndex, static_cast<int>(t.measures.size()) - 1);
    const int beatCount = static_cast<int>(t.measures[clampedMeasure].beats.size());
    const int clampedBeat = beatCount > 0 ? qBound(0, beatIndex, beatCount - 1) : 0;
    m_midiEngine.seekTo(clampedMeasure, clampedBeat);
    m_audioSyncEngine.seekTo(clampedMeasure, clampedBeat);
    if (m_playheadMeasure == clampedMeasure && m_playheadBeat == clampedBeat)
        return;
    m_playheadMeasure = clampedMeasure;
    m_playheadBeat = clampedBeat;
    emit playheadChanged();
}

void Backend::jumpToStart() {
    const int targetMeasure = (m_loopEnabled && m_loopStartMeasure >= 0) ? m_loopStartMeasure : 0;
    seekTo(targetMeasure, 0);
}

void Backend::setAudioSource(const QString &source) {
    const QString normalized = (source == QLatin1String("original"))
        ? QStringLiteral("original")
        : QStringLiteral("midi");
    if (m_transposeSemitones != 0 && normalized == QLatin1String("original"))
        return;
    if (m_audioSource == normalized)
        return;

    if (normalized == QLatin1String("midi")) {
        m_audioSyncEngine.cancelDownload();
        if (m_audioPlaying)
            m_audioSyncEngine.pause();
        m_midiEngine.seekTo(m_playheadMeasure, m_playheadBeat);
    } else {
        if (m_midiPlaying)
            m_midiEngine.pause();
        m_audioSyncEngine.seekTo(m_playheadMeasure, m_playheadBeat);
    }

    m_audioSource = normalized;
    emit audioSourceChanged();
    emit editorStateChanged();
}

void Backend::setMetronomeEnabled(bool enabled) {
    if (m_metronomeEnabled == enabled)
        return;
    m_metronomeEnabled = enabled;
    m_midiEngine.setMetronomeEnabled(enabled);
    m_audioSyncEngine.setMetronomeEnabled(enabled);
    emit metronomeEnabledChanged();
    emit editorStateChanged();
}

void Backend::setCountInBars(int bars) {
    const int normalized = (bars == 1 || bars == 2) ? bars : 0;
    if (m_countInBars == normalized)
        return;
    m_countInBars = normalized;
    m_midiEngine.setCountInBars(normalized);
    m_audioSyncEngine.setCountInBars(normalized);
    emit countInBarsChanged();
    emit editorStateChanged();
}

void Backend::setLoopEnabled(bool enabled) {
    if (enabled && (m_loopStartMeasure < 0 || m_loopEndMeasure < 0)) {
        if (m_activeTrackIndex >= 0 && m_activeTrackIndex < m_currentTab.tracks.size()
            && !m_currentTab.tracks[m_activeTrackIndex].measures.isEmpty()) {
            const int last = static_cast<int>(m_currentTab.tracks[m_activeTrackIndex].measures.size()) - 1;
            const int m = qBound(0, m_playheadMeasure, last);
            m_loopStartMeasure = m;
            m_loopEndMeasure = m;
        }
    }
    if (m_loopEnabled == enabled)
        return;
    m_loopEnabled = enabled;
    m_midiEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    m_audioSyncEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    emit loopChanged();
    emit editorStateChanged();
}

void Backend::setLoopRange(int startMeasure, int endMeasure) {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return;
    const int count = static_cast<int>(m_currentTab.tracks[m_activeTrackIndex].measures.size());
    if (count <= 0)
        return;
    int a = qBound(0, startMeasure, count - 1);
    int b = qBound(0, endMeasure, count - 1);
    if (a > b)
        std::swap(a, b);
    if (m_loopStartMeasure == a && m_loopEndMeasure == b && m_loopEnabled)
        return;
    m_loopStartMeasure = a;
    m_loopEndMeasure = b;
    m_loopEnabled = true;
    m_midiEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    m_audioSyncEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    emit loopChanged();
    emit editorStateChanged();
}

void Backend::clearLoopRange() {
    if (!m_loopEnabled && m_loopStartMeasure == -1 && m_loopEndMeasure == -1)
        return;
    m_loopEnabled = false;
    m_loopStartMeasure = -1;
    m_loopEndMeasure = -1;
    m_midiEngine.setLoopState(false, -1, -1);
    m_audioSyncEngine.setLoopState(false, -1, -1);
    emit loopChanged();
    emit editorStateChanged();
}

void Backend::setSpeedPercent(int percent) {
    const int clamped = qBound(25, percent, 200);
    if (m_speedPercent == clamped)
        return;
    m_speedPercent = clamped;
    m_midiEngine.setSpeedPercent(clamped);
    m_audioSyncEngine.setSpeedPercent(clamped);
    emit speedChanged();
    emit editorStateChanged();
}

void Backend::setGradualSpeedupEnabled(bool enabled) {
    if (m_gradualSpeedupEnabled == enabled)
        return;
    m_gradualSpeedupEnabled = enabled;
    m_midiEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    m_audioSyncEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    if (m_gradualSpeedupEnabled)
        setSpeedPercent(m_gradualStartPercent);
    emit gradualSpeedupChanged();
    emit editorStateChanged();
}

void Backend::setGradualStartPercent(int percent) {
    const int clamped = qBound(25, percent, 200);
    if (m_gradualStartPercent == clamped)
        return;
    m_gradualStartPercent = clamped;
    if (m_gradualTargetPercent < m_gradualStartPercent)
        m_gradualTargetPercent = m_gradualStartPercent;
    m_midiEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    m_audioSyncEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    if (m_gradualSpeedupEnabled && !m_playing)
        setSpeedPercent(m_gradualStartPercent);
    emit gradualSpeedupChanged();
    emit editorStateChanged();
}

void Backend::setGradualStepPercent(int percent) {
    const int clamped = qBound(1, percent, 50);
    if (m_gradualStepPercent == clamped)
        return;
    m_gradualStepPercent = clamped;
    m_midiEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    m_audioSyncEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    emit gradualSpeedupChanged();
    emit editorStateChanged();
}

void Backend::setGradualTargetPercent(int percent) {
    const int clamped = qBound(25, percent, 200);
    if (m_gradualTargetPercent == clamped)
        return;
    m_gradualTargetPercent = clamped;
    if (m_gradualStartPercent > m_gradualTargetPercent)
        m_gradualStartPercent = m_gradualTargetPercent;
    m_midiEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    m_audioSyncEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    emit gradualSpeedupChanged();
    emit editorStateChanged();
}

void Backend::setTransposeSemitones(int semitones) {
    const int clamped = qBound(-12, semitones, 12);
    if (m_transposeSemitones == clamped)
        return;
    const QString prevEffectiveSource = audioSource();
    m_transposeSemitones = clamped;
    m_midiEngine.setTransposeSemitones(clamped);
    syncTunerTuning();
    if (prevEffectiveSource != audioSource()) {
        m_audioSyncEngine.cancelDownload();
        if (m_audioPlaying)
            m_audioSyncEngine.pause();
        m_midiEngine.seekTo(m_playheadMeasure, m_playheadBeat);
    }
    emit transposeChanged();
    emit activeTrackTuningChanged();
    if (prevEffectiveSource != audioSource())
        emit audioSourceChanged();
    emit editorStateChanged();
}

void Backend::nudgeAudioOffset(int deltaMs) {
    setAudioOffsetMs(m_audioOffsetMs + deltaMs);
}

void Backend::setAudioOffsetMs(int offsetMs) {
    if (!m_currentTab.isValid())
        return;
    const int clamped = qBound(-15000, offsetMs, 15000);
    m_currentTab.hasAudioOffset = true;
    m_currentTab.audioOffsetMs = clamped;
    m_tabEditor.syncAudioOffset(m_currentTab);
    m_audioSyncEngine.setManualAudioOffset(true, clamped);
    if (m_library.hasLocalTab(m_currentTab.id))
        m_library.saveTab(m_currentTab);
}

void Backend::resetAudioOffsetAuto() {
    if (!m_currentTab.isValid())
        return;
    m_currentTab.hasAudioOffset = false;
    m_currentTab.audioOffsetMs = 0;
    m_tabEditor.syncAudioOffset(m_currentTab);
    m_audioSyncEngine.setManualAudioOffset(false, 0);
    if (m_library.hasLocalTab(m_currentTab.id))
        m_library.saveTab(m_currentTab);
}

void Backend::setEditMode(bool enabled) {
    if (m_editMode == enabled)
        return;
    m_editMode = enabled;
    if (m_editMode) {
        m_tabEditor.setCursor(m_currentTab, m_activeTrackIndex, m_playheadMeasure, m_playheadBeat, m_tabEditor.cursorString());
    } else {
        m_tabEditor.clearFretBuffer();
    }
    emit editModeChanged();
    emit editorStateChanged();
}

const Beat *Backend::currentCursorBeatPtr() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return nullptr;
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    const int mi = m_tabEditor.cursorMeasure();
    if (mi < 0 || mi >= t.measures.size())
        return nullptr;
    const Measure &m = t.measures[mi];
    const int bi = m_tabEditor.cursorBeat();
    if (bi < 0 || bi >= m.beats.size())
        return nullptr;
    return &m.beats[bi];
}

const Note *Backend::currentCursorNotePtr() const {
    const Beat *b = currentCursorBeatPtr();
    if (!b)
        return nullptr;
    const int s = m_tabEditor.cursorString();
    for (const Note &n : b->notes) {
        if (n.string == s)
            return &n;
    }
    return nullptr;
}

int Backend::currentBeatDuration() const {
    const Beat *b = currentCursorBeatPtr();
    return b ? b->duration : 4;
}

bool Backend::currentBeatDotted() const {
    const Beat *b = currentCursorBeatPtr();
    return b && b->dotted;
}

bool Backend::currentBeatTriplet() const {
    const Beat *b = currentCursorBeatPtr();
    return b && b->tuplet == 3;
}

bool Backend::currentBeatPalmMute() const {
    const Beat *b = currentCursorBeatPtr();
    return b && b->palmMute;
}

bool Backend::currentNoteHammerOn() const {
    const Note *n = currentCursorNotePtr();
    return n && n->hammerOn;
}

bool Backend::currentNoteSlide() const {
    const Note *n = currentCursorNotePtr();
    return n && n->slide;
}

bool Backend::currentNoteBend() const {
    const Note *n = currentCursorNotePtr();
    return n && n->bend;
}

bool Backend::currentNoteVibrato() const {
    const Note *n = currentCursorNotePtr();
    return n && n->vibrato;
}

bool Backend::currentNoteTie() const {
    const Note *n = currentCursorNotePtr();
    return n && n->tie;
}

bool Backend::currentNoteGhost() const {
    const Note *n = currentCursorNotePtr();
    return n && n->ghost;
}

int Backend::currentMeasureCount() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return 0;
    return static_cast<int>(m_currentTab.tracks[m_activeTrackIndex].measures.size());
}

int Backend::currentMeasureTempo() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return 120;
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    if (t.measures.isEmpty())
        return 120;
    const int mi = qBound(0, m_tabEditor.cursorMeasure(), static_cast<int>(t.measures.size()) - 1);
    return t.measures[mi].tempo > 0 ? t.measures[mi].tempo : 120;
}

int Backend::currentMeasureTimeSigNum() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return 4;
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    if (t.measures.isEmpty())
        return 4;
    const int mi = qBound(0, m_tabEditor.cursorMeasure(), static_cast<int>(t.measures.size()) - 1);
    return t.measures[mi].timeSigNum > 0 ? t.measures[mi].timeSigNum : 4;
}

int Backend::currentMeasureTimeSigDen() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return 4;
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    if (t.measures.isEmpty())
        return 4;
    const int mi = qBound(0, m_tabEditor.cursorMeasure(), static_cast<int>(t.measures.size()) - 1);
    return t.measures[mi].timeSigDen > 0 ? t.measures[mi].timeSigDen : 4;
}

QString Backend::activeTrackName() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return {};
    return m_currentTab.tracks[m_activeTrackIndex].name;
}

int Backend::activeTrackInstrument() const {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return 30;
    return m_currentTab.tracks[m_activeTrackIndex].instrument;
}

QVariantList Backend::activeTrackTuning() const {
    QVariantList out;
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size())
        return out;
    const QVector<int> &tuning = m_currentTab.tracks[m_activeTrackIndex].tuning;
    out.reserve(tuning.size());
    for (int midi : tuning)
        out.append(midi);
    return out;
}

void Backend::syncEnginesAfterEdit(bool metadataChanged) {
    if (m_currentTab.tracks.isEmpty()) {
        m_activeTrackIndex = 0;
    } else {
        m_activeTrackIndex = qBound(0, m_activeTrackIndex, static_cast<int>(m_currentTab.tracks.size()) - 1);
    }
    m_tabEditor.clampCursor(m_currentTab, m_activeTrackIndex);

    if (m_activeTrackIndex >= 0 && m_activeTrackIndex < m_currentTab.tracks.size()) {
        const Track &t = m_currentTab.tracks[m_activeTrackIndex];
        if (t.measures.isEmpty()) {
            m_playheadMeasure = 0;
            m_playheadBeat = 0;
            m_loopEnabled = false;
            m_loopStartMeasure = -1;
            m_loopEndMeasure = -1;
        } else {
            const int lastM = static_cast<int>(t.measures.size()) - 1;
            m_playheadMeasure = qBound(0, m_playheadMeasure, lastM);
            const int beatCount = static_cast<int>(t.measures[m_playheadMeasure].beats.size());
            m_playheadBeat = beatCount > 0 ? qBound(0, m_playheadBeat, beatCount - 1) : 0;
            if (m_loopStartMeasure >= 0 || m_loopEndMeasure >= 0) {
                m_loopStartMeasure = qBound(0, m_loopStartMeasure, lastM);
                m_loopEndMeasure = qBound(m_loopStartMeasure, m_loopEndMeasure, lastM);
            }
        }
    }

    ++m_documentRevision;
    m_midiEngine.setDocument(m_currentTab, m_activeTrackIndex);
    m_midiEngine.setSpeedPercent(m_speedPercent);
    m_midiEngine.setTransposeSemitones(m_transposeSemitones);
    m_midiEngine.setMetronomeEnabled(m_metronomeEnabled);
    m_midiEngine.setCountInBars(m_countInBars);
    m_midiEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    m_midiEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    m_midiEngine.seekTo(m_playheadMeasure, m_playheadBeat);

    m_audioSyncEngine.setDocument(m_currentTab, m_activeTrackIndex);
    m_audioSyncEngine.setSpeedPercent(m_speedPercent);
    m_audioSyncEngine.setMetronomeEnabled(m_metronomeEnabled);
    m_audioSyncEngine.setCountInBars(m_countInBars);
    m_audioSyncEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    m_audioSyncEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);
    m_audioSyncEngine.seekTo(m_playheadMeasure, m_playheadBeat);
    syncTunerTuning();

    if (metadataChanged)
        emit currentTabChanged();
    emit tracksChanged();
    emit activeTrackIndexChanged();
    emit activeTrackTuningChanged();
    emit documentRevisionChanged();
    emit loopChanged();
    emit playheadChanged();
    emit editorCursorChanged();
    emit editorStateChanged();
}

void Backend::undo() {
    if (m_tabEditor.undo(m_currentTab)) {
        m_playheadMeasure = m_tabEditor.cursorMeasure();
        m_playheadBeat = m_tabEditor.cursorBeat();
        syncEnginesAfterEdit(true);
    }
}

void Backend::redo() {
    if (m_tabEditor.redo(m_currentTab)) {
        m_playheadMeasure = m_tabEditor.cursorMeasure();
        m_playheadBeat = m_tabEditor.cursorBeat();
        syncEnginesAfterEdit(true);
    }
}

void Backend::handleEditCanvasClick(int measureIndex, int beatIndex, int stringIndex) {
    m_tabEditor.setCursor(m_currentTab, m_activeTrackIndex, measureIndex, beatIndex, stringIndex);
    seekTo(m_tabEditor.cursorMeasure(), m_tabEditor.cursorBeat());
    if (activeTrackIsDrums() && m_tabEditor.toggleDrumHit(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::moveCursorLeft() {
    if (m_tabEditor.moveCursorLeft(m_currentTab, m_activeTrackIndex))
        seekTo(m_tabEditor.cursorMeasure(), m_tabEditor.cursorBeat());
}

void Backend::moveCursorRight() {
    if (m_tabEditor.moveCursorRight(m_currentTab, m_activeTrackIndex))
        seekTo(m_tabEditor.cursorMeasure(), m_tabEditor.cursorBeat());
}

void Backend::moveCursorUp() {
    m_tabEditor.moveCursorUp(m_currentTab, m_activeTrackIndex);
}

void Backend::moveCursorDown() {
    m_tabEditor.moveCursorDown(m_currentTab, m_activeTrackIndex);
}

void Backend::enterFretDigit(int digit) {
    if (m_tabEditor.enterFretDigit(m_currentTab, m_activeTrackIndex, digit))
        syncEnginesAfterEdit(false);
}

void Backend::clearNoteOrRest() {
    if (m_tabEditor.clearNoteOrRest(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::setBeatDuration(int duration) {
    if (m_tabEditor.setBeatDuration(m_currentTab, m_activeTrackIndex, duration))
        syncEnginesAfterEdit(false);
}

void Backend::toggleDotted() {
    if (m_tabEditor.toggleDotted(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleTriplet() {
    if (m_tabEditor.toggleTriplet(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::togglePalmMute() {
    if (m_tabEditor.togglePalmMute(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleHammerOn() {
    if (m_tabEditor.toggleHammerOn(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleSlide() {
    if (m_tabEditor.toggleSlide(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleBend() {
    if (m_tabEditor.toggleBend(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleVibrato() {
    if (m_tabEditor.toggleVibrato(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleTie() {
    if (m_tabEditor.toggleTie(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleGhost() {
    if (m_tabEditor.toggleGhost(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::toggleDrumHit() {
    if (m_tabEditor.toggleDrumHit(m_currentTab, m_activeTrackIndex))
        syncEnginesAfterEdit(false);
}

void Backend::insertMeasureBefore() {
    if (m_tabEditor.insertMeasureBefore(m_currentTab, m_activeTrackIndex, m_tabEditor.cursorMeasure())) {
        m_playheadMeasure = m_tabEditor.cursorMeasure();
        m_playheadBeat = m_tabEditor.cursorBeat();
        syncEnginesAfterEdit(false);
    }
}

void Backend::insertMeasureAfter() {
    if (m_tabEditor.insertMeasureAfter(m_currentTab, m_activeTrackIndex, m_tabEditor.cursorMeasure())) {
        m_playheadMeasure = m_tabEditor.cursorMeasure();
        m_playheadBeat = m_tabEditor.cursorBeat();
        syncEnginesAfterEdit(false);
    }
}

void Backend::deleteMeasure() {
    if (m_tabEditor.deleteMeasure(m_currentTab, m_activeTrackIndex, m_tabEditor.cursorMeasure())) {
        m_playheadMeasure = m_tabEditor.cursorMeasure();
        m_playheadBeat = m_tabEditor.cursorBeat();
        syncEnginesAfterEdit(false);
    }
}

void Backend::copyMeasure() {
    m_tabEditor.copyMeasure(m_currentTab, m_activeTrackIndex, m_tabEditor.cursorMeasure());
}

void Backend::pasteMeasure() {
    if (m_tabEditor.pasteMeasure(m_currentTab, m_activeTrackIndex, m_tabEditor.cursorMeasure()))
        syncEnginesAfterEdit(false);
}

bool Backend::updateSongAndTrackProperties(const QString &title,
                                           const QString &artist,
                                           int measureTempo,
                                           int timeSigNum,
                                           int timeSigDen,
                                           const QString &trackName,
                                           int instrument,
                                           const QVariantList &tuning,
                                           bool isDrums) {
    const bool ok = m_tabEditor.updateProperties(
        m_currentTab,
        m_activeTrackIndex,
        m_tabEditor.cursorMeasure(),
        title,
        artist,
        measureTempo,
        timeSigNum,
        timeSigDen,
        trackName,
        instrument,
        variantListToTuning(tuning),
        isDrums);
    if (ok)
        syncEnginesAfterEdit(true);
    return true;
}

bool Backend::addTrack(const QString &name,
                       int instrument,
                       const QVariantList &tuning,
                       bool isDrums) {
    int newIdx = m_activeTrackIndex;
    if (!m_tabEditor.addTrack(m_currentTab, name, instrument, variantListToTuning(tuning), isDrums, &newIdx))
        return false;
    m_activeTrackIndex = newIdx;
    syncEnginesAfterEdit(false);
    return true;
}

bool Backend::removeTrack(int trackIndex) {
    int nextIdx = m_activeTrackIndex;
    if (!m_tabEditor.removeTrack(m_currentTab, trackIndex, &nextIdx))
        return false;
    m_activeTrackIndex = nextIdx;
    syncEnginesAfterEdit(false);
    return true;
}

QString Backend::midiNoteName(int midiNote) const {
    return ::midiNoteName(midiNote);
}

void Backend::setMixerOpen(bool open) {
    if (m_mixerOpen == open)
        return;
    m_mixerOpen = open;
    emit mixerOpenChanged();
    if (m_mixerOpen && m_tunerOpen)
        setTunerOpen(false);
}

void Backend::setTunerOpen(bool open) {
    if (m_tunerOpen == open)
        return;
    m_tunerOpen = open;
    if (m_tunerOpen && m_mixerOpen) {
        m_mixerOpen = false;
        emit mixerOpenChanged();
    }
    if (m_tunerOpen)
        syncTunerTuning();
    m_tunerEngine.setActive(m_tunerOpen);
    emit tunerOpenChanged();
}

void Backend::setTunerMode(const QString &mode) {
    m_tunerEngine.setMode(mode);
}

void Backend::setTunerDeviceIndex(int index) {
    m_tunerEngine.setSelectedDeviceIndex(index);
}

void Backend::refreshTunerDevices() {
    m_tunerEngine.refreshInputDevices();
}

void Backend::syncTunerTuning() {
    if (m_activeTrackIndex < 0 || m_activeTrackIndex >= m_currentTab.tracks.size()) {
        m_tunerEngine.setTuning({}, m_transposeSemitones, false);
        return;
    }
    const Track &t = m_currentTab.tracks[m_activeTrackIndex];
    m_tunerEngine.setTuning(t.tuning, m_transposeSemitones, t.isDrums);
}

void Backend::setTrackMuted(int trackIndex, bool muted) {
    if (trackIndex < 0 || trackIndex >= m_currentTab.tracks.size())
        return;
    Track &t = m_currentTab.tracks[trackIndex];
    if (t.muted == muted)
        return;
    t.muted = muted;
    m_midiEngine.setTrackMix(trackIndex, t.volume, t.muted, t.solo);
    emit tracksChanged();
    emit editorStateChanged();
}

void Backend::setTrackSolo(int trackIndex, bool solo) {
    if (trackIndex < 0 || trackIndex >= m_currentTab.tracks.size())
        return;
    Track &t = m_currentTab.tracks[trackIndex];
    if (t.solo == solo)
        return;
    t.solo = solo;
    m_midiEngine.setTrackMix(trackIndex, t.volume, t.muted, t.solo);
    emit tracksChanged();
    emit editorStateChanged();
}

void Backend::setTrackVolume(int trackIndex, double volume) {
    if (trackIndex < 0 || trackIndex >= m_currentTab.tracks.size())
        return;
    const double clamped = qBound(0.0, volume, 1.0);
    Track &t = m_currentTab.tracks[trackIndex];
    if (qFuzzyCompare(t.volume + 1.0, clamped + 1.0))
        return;
    t.volume = clamped;
    m_midiEngine.setTrackMix(trackIndex, t.volume, t.muted, t.solo);
    emit editorStateChanged();
}

void Backend::resetMixer() {
    if (m_currentTab.tracks.isEmpty())
        return;
    for (int i = 0; i < m_currentTab.tracks.size(); ++i) {
        Track &t = m_currentTab.tracks[i];
        t.volume = 1.0;
        t.muted = false;
        t.solo = false;
        m_midiEngine.setTrackMix(i, t.volume, t.muted, t.solo);
    }
    emit tracksChanged();
    emit editorStateChanged();
}

void Backend::clearError() {
    setErrorMessage(QString());
}

void Backend::searchTabs(const QString &query, const QString &scope) {
    if (!scope.isEmpty()) {
        const QString normalized = normalizeScope(scope);
        if (m_searchScope != normalized) {
            m_searchScope = normalized;
            emit searchScopeChanged();
        }
    }
    m_searchQuery = query.trimmed();
    if (!m_selectedBandKey.isEmpty()) {
        m_selectedBandName.clear();
        m_selectedBandKey.clear();
        m_selectedBandSongs.clear();
        emit selectedBandChanged();
    }
    recomputeSearch();
}

void Backend::clearSearch() {
    const bool hadSearch = !m_searchQuery.isEmpty() || !m_searchBands.isEmpty() || !m_searchSongs.isEmpty();
    m_searchQuery.clear();
    m_searchBands.clear();
    m_searchSongs.clear();
    if (hadSearch)
        emit searchResultsChanged();
    clearSelectedBand();
}

void Backend::selectBand(const QString &artistName, const QString &artistKey) {
    m_selectedBandName = artistName;
    m_selectedBandKey = artistKey;
    recomputeSelectedBand();
}

void Backend::clearSelectedBand() {
    if (m_selectedBandName.isEmpty() && m_selectedBandKey.isEmpty() && m_selectedBandSongs.isEmpty())
        return;
    m_selectedBandName.clear();
    m_selectedBandKey.clear();
    m_selectedBandSongs.clear();
    emit selectedBandChanged();
}

void Backend::refreshTabIndex() {
    m_tabIndex.rebuildIndex();
}

void Backend::importGuitarPro() {
    if (m_gpImporter.importing())
        return;
    clearError();
    m_filePicker->openGuitarProFile();
}

void Backend::importGuitarProFile(const QString &filePath) {
    clearError();
    m_pendingIndexedOpen.reset();
    m_gpImporter.importFile(filePath);
}

void Backend::cancelImport() {
    m_pendingIndexedOpen.reset();
    m_gpImporter.cancel();
}

bool Backend::isDirty() const {
    if (!m_currentTab.isValid())
        return false;
    return m_tabEditor.isDirty(m_currentTab)
        || currentPlaybackSettings() != m_currentTab.playbackSettings;
}

PlaybackSettings Backend::currentPlaybackSettings() const {
    PlaybackSettings ps;
    ps.activeTrackIndex = m_activeTrackIndex;
    ps.speedPercent = m_speedPercent;
    ps.transposeSemitones = m_transposeSemitones;
    ps.audioSource = m_audioSource;
    ps.metronomeEnabled = m_metronomeEnabled;
    ps.countInBars = m_countInBars;
    ps.loopEnabled = m_loopEnabled;
    ps.loopStartMeasure = m_loopStartMeasure;
    ps.loopEndMeasure = m_loopEndMeasure;
    ps.gradualSpeedupEnabled = m_gradualSpeedupEnabled;
    ps.gradualStartPercent = m_gradualStartPercent;
    ps.gradualStepPercent = m_gradualStepPercent;
    ps.gradualTargetPercent = m_gradualTargetPercent;
    return ps;
}

void Backend::openDocument(const TabDocument &doc) {
    m_currentTab = doc;
    const PlaybackSettings &ps = m_currentTab.playbackSettings;
    if (ps.activeTrackIndex >= 0 && ps.activeTrackIndex < m_currentTab.tracks.size())
        m_activeTrackIndex = ps.activeTrackIndex;
    else
        m_activeTrackIndex = defaultTrackIndex(m_currentTab);
    ++m_documentRevision;
    m_playing = false;
    m_midiPlaying = false;
    m_audioPlaying = false;
    m_playheadMeasure = 0;
    m_playheadBeat = 0;
    m_countInActive = false;
    m_countInBeat = 0;
    m_countInTotalBeats = 0;

    m_speedPercent = qBound(25, ps.speedPercent, 200);
    m_transposeSemitones = qBound(-12, ps.transposeSemitones, 12);
    m_audioSource = (ps.audioSource == QLatin1String("original"))
        ? QStringLiteral("original")
        : QStringLiteral("midi");
    m_metronomeEnabled = ps.metronomeEnabled;
    m_countInBars = (ps.countInBars == 1 || ps.countInBars == 2) ? ps.countInBars : 0;

    m_loopEnabled = false;
    m_loopStartMeasure = -1;
    m_loopEndMeasure = -1;
    if (m_activeTrackIndex >= 0 && m_activeTrackIndex < m_currentTab.tracks.size()) {
        const int measureCount = static_cast<int>(m_currentTab.tracks[m_activeTrackIndex].measures.size());
        if (measureCount > 0 && ps.loopStartMeasure >= 0 && ps.loopEndMeasure >= ps.loopStartMeasure
            && ps.loopEndMeasure < measureCount) {
            m_loopStartMeasure = ps.loopStartMeasure;
            m_loopEndMeasure = ps.loopEndMeasure;
            m_loopEnabled = ps.loopEnabled;
        }
    }

    m_gradualSpeedupEnabled = ps.gradualSpeedupEnabled;
    m_gradualStartPercent = qBound(25, ps.gradualStartPercent, 200);
    m_gradualStepPercent = qBound(1, ps.gradualStepPercent, 50);
    m_gradualTargetPercent = qBound(m_gradualStartPercent, ps.gradualTargetPercent, 200);

    m_editMode = false;
    m_currentTab.playbackSettings = currentPlaybackSettings();
    m_tabEditor.resetForDocument(m_currentTab);

    m_midiEngine.setDocument(m_currentTab, m_activeTrackIndex);
    m_midiEngine.setSpeedPercent(m_speedPercent);
    m_midiEngine.setTransposeSemitones(m_transposeSemitones);
    m_midiEngine.setMetronomeEnabled(m_metronomeEnabled);
    m_midiEngine.setCountInBars(m_countInBars);
    m_midiEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    m_midiEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);

    m_audioSyncEngine.setDocument(m_currentTab, m_activeTrackIndex);
    m_audioSyncEngine.setSpeedPercent(m_speedPercent);
    m_audioSyncEngine.setMetronomeEnabled(m_metronomeEnabled);
    m_audioSyncEngine.setCountInBars(m_countInBars);
    m_audioSyncEngine.setLoopState(m_loopEnabled, m_loopStartMeasure, m_loopEndMeasure);
    m_audioSyncEngine.setGradualSpeedup(
        m_gradualSpeedupEnabled,
        m_gradualStartPercent,
        m_gradualStepPercent,
        m_gradualTargetPercent);

    m_library.recordHistory(m_currentTab);
    syncTunerTuning();
    emit currentTabChanged();
    emit tracksChanged();
    emit activeTrackIndexChanged();
    emit activeTrackTuningChanged();
    emit documentRevisionChanged();
    emit playingChanged();
    emit playheadChanged();
    emit countInStateChanged();
    emit speedChanged();
    emit metronomeEnabledChanged();
    emit countInBarsChanged();
    emit loopChanged();
    emit gradualSpeedupChanged();
    emit transposeChanged();
    emit audioSourceChanged();
    emit editModeChanged();
    emit editorCursorChanged();
    emit editorStateChanged();
    setCurrentView(QStringLiteral("player"));
}

void Backend::setCurrentView(const QString &view) {
    if (m_currentView == view)
        return;
    m_currentView = view;
    emit currentViewChanged();
}

void Backend::setErrorMessage(const QString &message) {
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}

void Backend::updatePlayingState() {
    const bool nextPlaying = m_midiPlaying || m_audioPlaying;
    if (m_playing == nextPlaying)
        return;
    m_playing = nextPlaying;
    emit playingChanged();
}

void Backend::recomputeSearch() {
    if (m_searchQuery.isEmpty()) {
        m_searchBands.clear();
        m_searchSongs.clear();
    } else {
        const TabIndex::SearchResults res = m_tabIndex.search(
            m_searchQuery,
            m_searchScope,
            m_library.localEntries());
        m_searchBands = res.bands;
        m_searchSongs = res.songs;
    }
    emit searchResultsChanged();
}

void Backend::recomputeSelectedBand() {
    if (m_selectedBandKey.isEmpty())
        m_selectedBandSongs.clear();
    else
        m_selectedBandSongs = m_tabIndex.songsForBand(m_selectedBandKey, m_library.localEntries());
    emit selectedBandChanged();
}
