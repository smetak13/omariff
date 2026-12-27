#pragma once

#include <QObject>
#include <QString>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentView READ currentView NOTIFY currentViewChanged)

public:
    explicit Backend(QObject *parent = nullptr) : QObject(parent) {}

    QString currentView() const { return m_currentView; }
    Q_INVOKABLE void showHome();
    Q_INVOKABLE void showPlayer();

signals:
    void currentViewChanged();

private:
    void setCurrentView(const QString &view);

    QString m_currentView = QStringLiteral("home");
};
