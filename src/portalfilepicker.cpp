#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QList>
#include <QMetaType>
#include <QUrl>
#include <QUuid>

struct PortalFilterRule {
    uint type = 0;
    QString pattern;
};

struct PortalFilter {
    QString name;
    QList<PortalFilterRule> rules;
};

Q_DECLARE_METATYPE(PortalFilterRule)
Q_DECLARE_METATYPE(QList<PortalFilterRule>)
Q_DECLARE_METATYPE(PortalFilter)
Q_DECLARE_METATYPE(QList<PortalFilter>)

static QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilterRule &rule) {
    arg.beginStructure();
    arg << rule.type << rule.pattern;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilterRule &rule) {
    arg.beginStructure();
    arg >> rule.type >> rule.pattern;
    arg.endStructure();
    return arg;
}

static QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilter &filter) {
    arg.beginStructure();
    arg << filter.name << filter.rules;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilter &filter) {
    arg.beginStructure();
    arg >> filter.name >> filter.rules;
    arg.endStructure();
    return arg;
}

namespace {

constexpr const char *kPortalService = "org.freedesktop.portal.Desktop";
constexpr const char *kPortalPath = "/org/freedesktop/portal/desktop";
constexpr const char *kFileChooserInterface = "org.freedesktop.portal.FileChooser";
constexpr const char *kRequestInterface = "org.freedesktop.portal.Request";

void ensurePortalTypesRegistered() {
    static bool registered = false;
    if (registered)
        return;
    qDBusRegisterMetaType<PortalFilterRule>();
    qDBusRegisterMetaType<QList<PortalFilterRule>>();
    qDBusRegisterMetaType<PortalFilter>();
    qDBusRegisterMetaType<QList<PortalFilter>>();
    registered = true;
}

QList<PortalFilter> guitarProFilters() {
    PortalFilter gpFilter;
    gpFilter.name = QStringLiteral("Guitar Pro files (*.gp3, *.gp4, *.gp5, *.gp)");
    gpFilter.rules = {
        {0u, QStringLiteral("*.gp3")},
        {0u, QStringLiteral("*.gp4")},
        {0u, QStringLiteral("*.gp5")},
        {0u, QStringLiteral("*.gp")},
        {0u, QStringLiteral("*.GP3")},
        {0u, QStringLiteral("*.GP4")},
        {0u, QStringLiteral("*.GP5")},
        {0u, QStringLiteral("*.GP")},
    };

    PortalFilter allFilter;
    allFilter.name = QStringLiteral("All files");
    allFilter.rules = {{0u, QStringLiteral("*")}};

    return {gpFilter, allFilter};
}

}

PortalFilePicker::PortalFilePicker(QObject *parent)
    : FilePicker(parent) {
    ensurePortalTypesRegistered();
}

PortalFilePicker::~PortalFilePicker() {
    disconnectRequest();
}

void PortalFilePicker::openGuitarProFile() {
    if (m_active)
        return;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit failed(QStringLiteral("Could not connect to the desktop session D-Bus."));
        return;
    }

    m_active = true;

    const QString handleToken = QStringLiteral("omariff_%1")
        .arg(QUuid::createUuid().toString(QUuid::Id128));
    m_requestPath = expectedRequestPath(handleToken);

    if (!m_requestPath.isEmpty()) {
        bus.connect(
            QString::fromLatin1(kPortalService),
            m_requestPath,
            QString::fromLatin1(kRequestInterface),
            QStringLiteral("Response"),
            this,
            SLOT(onPortalResponse(uint,QVariantMap)));
    }

    QVariantMap options;
    options.insert(QStringLiteral("handle_token"), handleToken);
    options.insert(QStringLiteral("multiple"), false);
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("accept_label"), QStringLiteral("Import"));
    options.insert(QStringLiteral("filters"), QVariant::fromValue(guitarProFilters()));

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kPortalService),
        QString::fromLatin1(kPortalPath),
        QString::fromLatin1(kFileChooserInterface),
        QStringLiteral("OpenFile"));
    msg << QString() << QStringLiteral("Import Guitar Pro Tab") << options;

    QDBusPendingCall pending = bus.asyncCall(msg);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]() {
        watcher->deleteLater();
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        if (reply.isError()) {
            disconnectRequest();
            m_active = false;
            emit failed(QStringLiteral("Could not open file chooser: %1").arg(reply.error().message()));
            return;
        }

        const QString actualPath = reply.value().path();
        if (!actualPath.isEmpty() && actualPath != m_requestPath) {
            disconnectRequest();
            m_requestPath = actualPath;
            QDBusConnection::sessionBus().connect(
                QString::fromLatin1(kPortalService),
                m_requestPath,
                QString::fromLatin1(kRequestInterface),
                QStringLiteral("Response"),
                this,
                SLOT(onPortalResponse(uint,QVariantMap)));
        }
    });
}

void PortalFilePicker::onPortalResponse(uint response, const QVariantMap &results) {
    disconnectRequest();
    m_active = false;

    if (response == 1) {
        emit cancelled();
        return;
    }
    if (response != 0) {
        emit failed(QStringLiteral("File chooser was closed unexpectedly."));
        return;
    }

    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    if (uris.isEmpty()) {
        emit cancelled();
        return;
    }

    const QUrl url(uris.constFirst());
    const QString localPath = url.isLocalFile() ? url.toLocalFile() : uris.constFirst();
    if (localPath.isEmpty()) {
        emit failed(QStringLiteral("Selected file path is not accessible."));
        return;
    }

    emit fileSelected(localPath);
}

void PortalFilePicker::disconnectRequest() {
    if (m_requestPath.isEmpty())
        return;
    QDBusConnection::sessionBus().disconnect(
        QString::fromLatin1(kPortalService),
        m_requestPath,
        QString::fromLatin1(kRequestInterface),
        QStringLiteral("Response"),
        this,
        SLOT(onPortalResponse(uint,QVariantMap)));
    m_requestPath.clear();
}

QString PortalFilePicker::expectedRequestPath(const QString &handleToken) const {
    QString sender = QDBusConnection::sessionBus().baseService();
    if (sender.startsWith(QLatin1Char(':')))
        sender.remove(0, 1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    if (sender.isEmpty())
        return {};
    return QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, handleToken);
}
