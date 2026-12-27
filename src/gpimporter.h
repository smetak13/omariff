#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QThread>
#include <optional>

#include "tabmodel.h"

class GpImporter : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool importing READ importing NOTIFY importingChanged)

public:
    explicit GpImporter(QObject *parent = nullptr);
    ~GpImporter() override;

    bool importing() const { return m_importing; }

    void importFile(const QString &filePath);
    void cancel();

    static std::optional<TabDocument> parseFile(const QString &filePath, QString *errorOut = nullptr);

signals:
    void importingChanged();
    void importFinished(const TabDocument &doc);
    void importFailed(const QString &error);

private:
    void setImporting(bool value);

    bool m_importing = false;
    quint64 m_generation = 0;
    QPointer<QThread> m_worker;
};
