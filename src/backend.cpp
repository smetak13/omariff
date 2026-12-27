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

}

Backend::Backend(QObject *parent, FilePicker *filePicker)
    : QObject(parent)
    , m_library(QString(), this)
    , m_songsterr(this)
    , m_gpImporter(this)
    , m_filePicker(filePicker ? filePicker : new PortalFilePicker(this)) {
    connect(&m_library, &Library::favoriteTabsChanged, this, &Backend::favoriteTabsChanged);
    connect(&m_library, &Library::myTabsChanged, this, &Backend::myTabsChanged);
    connect(&m_library, &Library::recentTabsChanged, this, &Backend::recentTabsChanged);

    connect(&m_songsterr, &SongsterrClient::searchingChanged, this, &Backend::searchingChanged);
    connect(&m_songsterr, &SongsterrClient::loadingTabChanged, this, &Backend::loadingTabChanged);
    connect(&m_songsterr, &SongsterrClient::searchResultsChanged, this, &Backend::searchResultsChanged);
    connect(&m_songsterr, &SongsterrClient::errorMessageChanged, this, [this]() {
        if (!m_songsterr.errorMessage().isEmpty())
            setErrorMessage(m_songsterr.errorMessage());
    });
    connect(&m_songsterr, &SongsterrClient::tabLoaded, this, [this](TabDocument doc) {
        if (const std::optional<TabDocument> existing = m_library.loadTab(doc.id); existing.has_value()) {
            doc.isFavorite = existing->isFavorite;
            doc.isCustom = existing->isCustom;
        }
        QString err;
        m_library.saveTab(doc, &err);
        clearError();
        openDocument(doc);
    });

    connect(m_filePicker, &FilePicker::fileSelected, this, &Backend::importGuitarProFile);
    connect(m_filePicker, &FilePicker::failed, this, &Backend::setErrorMessage);

    connect(&m_gpImporter, &GpImporter::importingChanged, this, &Backend::importingTabChanged);
    connect(&m_gpImporter, &GpImporter::importFinished, this, [this](const TabDocument &doc) {
        QString err;
        if (!m_library.saveTab(doc, &err)) {
            setErrorMessage(err);
            return;
        }
        clearError();
        openDocument(doc);
    });
    connect(&m_gpImporter, &GpImporter::importFailed, this, &Backend::setErrorMessage);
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
        if (id.startsWith(QStringLiteral("songsterr-"))) {
            bool ok = false;
            const int songId = id.mid(10).toInt(&ok);
            if (ok && songId > 0) {
                openSongsterrTab(songId);
                return true;
            }
        }
        setErrorMessage(QStringLiteral("Could not open local tab."));
        return false;
    }
    clearError();
    openDocument(*loaded);
    return true;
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
    m_songsterr.clearError();
    setErrorMessage(QString());
}

void Backend::searchSongsterr(const QString &query) {
    m_songsterr.search(query);
}

void Backend::clearSongsterrSearch() {
    m_songsterr.clearSearch();
}

void Backend::openSongsterrTab(int songId, const QString &title, const QString &artist) {
    m_songsterr.loadTab(songId, title, artist);
}

void Backend::cancelSongsterrLoad() {
    m_songsterr.cancelLoad();
}

void Backend::importGuitarPro() {
    if (m_gpImporter.importing())
        return;
    clearError();
    m_filePicker->openGuitarProFile();
}

void Backend::importGuitarProFile(const QString &filePath) {
    clearError();
    m_gpImporter.importFile(filePath);
}

void Backend::cancelImport() {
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
