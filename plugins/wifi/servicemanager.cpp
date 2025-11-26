#include "servicemanager.h"

#include <QDebug>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <glib.h>

#define SYSTEMD_SERVICE "org.freedesktop.systemd1"
#define SYSTEMD_PATH "/org/freedesktop/systemd1"
#define SYSTEMD_MANAGER_INTERFACE "org.freedesktop.systemd1.Manager"

static const QStringList AVAHI_UNITS = {
    QStringLiteral("avahi-daemon.service"),
    QStringLiteral("avahi-daemon.socket"),
    QStringLiteral("avahi-dnsconfd.service")
};

struct Change
{
    QString action;
    QString unit;
    QString target;
};
typedef QList<Change> Changes;
Q_DECLARE_METATYPE(Change)
Q_DECLARE_METATYPE(Changes)

QDBusArgument &operator<<(QDBusArgument &argument, const Change &change)
{
    argument.beginStructure();
    argument << change.action << change.unit << change.target;
    argument.endStructure();

    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, Change &change)
{
    argument.beginStructure();
    argument >> change.action >> change.unit >> change.target;
    argument.endStructure();

    return argument;
}

QDebug operator<<(QDebug debug, const Change& change)
{
    QDebugStateSaver saver(debug);
    debug.nospace() << '(' << change.action << ", " << change.unit << ", " << change.target << ')';
    return debug;
}

ServiceManager::ServiceManager(QObject *parent)
    : QObject(parent),
      m_systemd(SYSTEMD_SERVICE,
                SYSTEMD_PATH,
                SYSTEMD_MANAGER_INTERFACE,
                QDBusConnection::systemBus())
{
    qDBusRegisterMetaType<Change>();
    qDBusRegisterMetaType<Changes>();
}

ServiceManager::~ServiceManager()
{
}

bool ServiceManager::isSupported()
{
    const auto distro_id = std::string(g_get_os_info("ID"));
    const auto distro_variant = std::string(g_get_os_info("VARIANT_ID"));
    return (distro_id == "ubuntu" && distro_variant == "touch");
}

void ServiceManager::enableAvahi()
{
    auto msg = QDBusMessage::createMethodCall(SYSTEMD_SERVICE,
                                              SYSTEMD_PATH,
                                              SYSTEMD_MANAGER_INTERFACE,
                                              "UnmaskUnitFiles");
    msg.setArguments({AVAHI_UNITS, false});
    msg.setInteractiveAuthorizationAllowed(true);

    QDBusReply<Changes> reply = QDBusConnection::systemBus().call(msg);
    if (!reply.isValid()) {
        qWarning() << Q_FUNC_INFO << "DBus error:" << reply.error().message();
        return;
    } else {
        qDebug() << reply.value();
    }

    m_systemd.call("Reload");

    for (const auto& unit : AVAHI_UNITS) {
        QDBusReply<QDBusObjectPath> reply = m_systemd.call("StartUnit", unit, "replace");
        if (!reply.isValid() || reply.value().path().isEmpty()) {
            qWarning() << Q_FUNC_INFO << "DBus error (StartUnit):" << reply.error().message();
            return;
        }
    }

    Q_EMIT avahiEnabledChanged();
}

void ServiceManager::disableAvahi()
{
    auto msg = QDBusMessage::createMethodCall(SYSTEMD_SERVICE,
                                              SYSTEMD_PATH,
                                              SYSTEMD_MANAGER_INTERFACE,
                                              "MaskUnitFiles");
    msg.setArguments({AVAHI_UNITS, false, false});
    msg.setInteractiveAuthorizationAllowed(true);

    QDBusReply<Changes> reply = QDBusConnection::systemBus().call(msg);
    if (!reply.isValid()) {
        qWarning() << Q_FUNC_INFO << "DBus error:" << reply.error().message();
        return;
    } else {
        qDebug() << reply.value();
    }

    m_systemd.call("Reload");

    for (const auto& unit : AVAHI_UNITS) {
        QDBusReply<QDBusObjectPath> reply = m_systemd.call("StopUnit", unit, "replace");
        if (!reply.isValid() || reply.value().path().isEmpty()) {
            qWarning() << Q_FUNC_INFO << "DBus error (StopUnit):" << reply.error().message();
            return;
        }
    }

    Q_EMIT avahiEnabledChanged();
}

bool ServiceManager::isAvahiEnabled()
{
    bool ret = false;

    for (const auto& unit : AVAHI_UNITS) {
        QDBusReply<QString> reply = m_systemd.call("GetUnitFileState", unit);
        if (!reply.isValid()) {
            qWarning() << Q_FUNC_INFO << "DBus error:" << reply.error().message();
            return false;
        }

        const auto state = reply.value();
        if (state != QStringLiteral("masked"))
            ret = true;
    }

    return ret;
}
