#include "backend.h"

#include <QVariantMap>

namespace {

QVector<int> variantListToTuning(const QVariantList &list) {
    QVector<int> tuning;
    tuning.reserve(list.size());
    for (const QVariant &v : list)
        tuning.append(v.toInt());
    return tuning;
}

}

Backend::Backend(QObject *parent)
    : QObject(parent)
    , m_library(QString(), this) {
    connect(&m_library, &Library::favoriteTabsChanged, this, &Backend::favoriteTabsChanged);
    connect(&m_library, &Library::myTabsChanged, this, &Backend::myTabsChanged);
    connect(&m_library, &Library::recentTabsChanged, this, &Backend::recentTabsChanged);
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

void Backend::clearError() {
    setErrorMessage(QString());
}

void Backend::openDocument(const TabDocument &doc) {
    m_currentTab = doc;
    m_library.recordHistory(m_currentTab);
    emit currentTabChanged();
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
