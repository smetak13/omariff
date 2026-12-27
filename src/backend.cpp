#include "backend.h"

void Backend::showHome() {
    setCurrentView(QStringLiteral("home"));
}

void Backend::showPlayer() {
    setCurrentView(QStringLiteral("player"));
}

void Backend::setCurrentView(const QString &view) {
    if (m_currentView == view)
        return;
    m_currentView = view;
    emit currentViewChanged();
}
