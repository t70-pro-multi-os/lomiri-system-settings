#include "servicemanager.h"

#include <QDebug>
#include <QProcess>
#include <glib.h>

static const QString PKEXEC_PATH = QStringLiteral("/usr/bin/pkexec");
static const QString SYSTEMCTL_PATH = QStringLiteral("/usr/bin/systemctl");
static const QStringList AVAHI_UNITS = {
    QStringLiteral("avahi-daemon.service"), QStringLiteral("avahi-daemon.socket")
};

ServiceManager::ServiceManager(QObject *parent)
    : QObject(parent)
{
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
    runAvahiCommand(QStringLiteral("enable"));
}

void ServiceManager::disableAvahi()
{
    runAvahiCommand(QStringLiteral("disable"));
}

void ServiceManager::runAvahiCommand(const QString action)
{
    QStringList args;
    args << SYSTEMCTL_PATH << action << QStringLiteral("--now");
    args << AVAHI_UNITS;

    QProcess* systemctlProcess = new QProcess;
    connect(systemctlProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        [=](int, QProcess::ExitStatus)
        {
            // Always re-evaluate state
            Q_EMIT avahiEnabledChanged();
            systemctlProcess->deleteLater();
        }
    );
    systemctlProcess->start(PKEXEC_PATH, args);
}

bool ServiceManager::isAvahiEnabled()
{
    QStringList args;
    args << QStringLiteral("is-enabled") << AVAHI_UNITS;

    QProcess systemctlProcess;
    systemctlProcess.start(SYSTEMCTL_PATH, args);
    systemctlProcess.waitForFinished();
    return systemctlProcess.exitCode() == 0;
}
