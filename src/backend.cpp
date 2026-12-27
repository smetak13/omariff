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
            if (doc.title.trimmed().isEmpty() && !pending.fallbackTitle.isEmpty())
                doc.title = pending.fallbackTitle;
            if (doc.artist.trimmed().isEmpty() && !pending.fallbackArtist.isEmpty())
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
        if (const std::optional<TabDocument> cached = m_library.loadTab(id); cached.has_value()) {
            clearError();
            openDocument(*cached);
            return;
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
    QString err;
    if (!m_library.saveTab(m_currentTab, &err)) {
        setErrorMessage(err);
        return false;
    }
    m_library.recordHistory(m_currentTab);
    clearError();
    emit currentTabChanged();
    return true;
}

bool Backend::deleteLocalTab(const QString &id) {
    QString err;
    if (!m_library.deleteTab(id, &err)) {
        setErrorMessage(err);
        return false;
    }
    if (m_currentTab.isValid() && m_currentTab.id == id) {
        m_currentTab = TabDocument{};
        emit currentTabChanged();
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
    emit activeTrackIndexChanged();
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
            {QStringLiteral("isDrums"), t.isDrums},
            {QStringLiteral("tuningLabel"), ::tuningLabel(t.tuning)}
        });
    }
    return out;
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

void Backend::openDocument(const TabDocument &doc) {
    m_currentTab = doc;
    m_activeTrackIndex = defaultTrackIndex(m_currentTab);
    m_library.recordHistory(m_currentTab);
    emit currentTabChanged();
    emit activeTrackIndexChanged();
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
