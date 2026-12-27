#pragma once

#include "filepicker.h"

#include <QDBusMessage>
#include <QVariantMap>

class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void openGuitarProFile() override;

private slots:
    void onPortalResponse(uint response, const QVariantMap &results);

private:
    void disconnectRequest();
    QString expectedRequestPath(const QString &handleToken) const;

    bool m_active = false;
    QString m_requestPath;
};
