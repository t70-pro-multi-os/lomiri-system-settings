/*
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "defaultapps.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <QSet>
#include <QUrl>

namespace {

const QString SERVICE = QStringLiteral("com.lomiri.URLDispatcher");
const QString PATH = QStringLiteral("/com/lomiri/URLDispatcher");
const QString INTERFACE = QStringLiteral("com.lomiri.URLDispatcher");

/* A GIcon string (g_icon_to_string) as an image URL: a theme icon name, a
   file path or URL, or a serialized themed icon (". GThemedIcon a b") */
QString iconUrl(const QString &icon)
{
    if (icon.isEmpty()) {
        return QString();
    }
    if (icon.startsWith(QLatin1Char('/'))) {
        return QUrl::fromLocalFile(icon).toString();
    }
    if (icon.contains(QStringLiteral("://"))) {
        return icon;
    }
    QString name = icon;
    if (icon.startsWith(QStringLiteral(". GThemedIcon "))) {
        name = icon.section(QLatin1Char(' '), 2, 2);
    }
    return QStringLiteral("image://theme/") + name;
}

QDBusPendingCall asyncCall(const QString &method, const QVariantList &args)
{
    QDBusMessage message = QDBusMessage::createMethodCall(SERVICE, PATH, INTERFACE, method);
    message.setArguments(args);
    return QDBusConnection::sessionBus().asyncCall(message, 10000);
}

QVariantList parseHandlers(const QDBusMessage &reply)
{
    QVariantList apps;
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        return apps;
    }
    const QDBusArgument arg = reply.arguments().at(0).value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        QString desktopId, appId, name, icon;
        arg.beginStructure();
        arg >> desktopId >> appId >> name >> icon;
        arg.endStructure();

        QVariantMap app;
        app[QStringLiteral("desktopId")] = desktopId;
        app[QStringLiteral("appId")] = appId;
        app[QStringLiteral("name")] = name;
        app[QStringLiteral("icon")] = iconUrl(icon);
        apps.append(app);
    }
    arg.endArray();
    return apps;
}

} // namespace

DefaultApps::DefaultApps(QObject *parent)
    : QObject(parent)
{
}

bool DefaultApps::available() const
{
    return m_available;
}

void DefaultApps::fetchHandlers(const QString &scheme)
{
    if (m_pendingHandlers.contains(scheme)) {
        return;
    }
    m_pendingHandlers.insert(scheme);
    auto *watcher = new QDBusPendingCallWatcher(asyncCall(QStringLiteral("ListHandlers"), { scheme }), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, scheme](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        m_pendingHandlers.remove(scheme);
        const QDBusMessage reply = w->reply();
        if (reply.type() != QDBusMessage::ReplyMessage) {
            qWarning() << "URL dispatcher ListHandlers" << scheme << reply.errorName() << reply.errorMessage();
            if (reply.errorName() == QLatin1String("org.freedesktop.DBus.Error.UnknownMethod")
                    || reply.errorName() == QLatin1String("org.freedesktop.DBus.Error.ServiceUnknown")) {
                m_available = false;
            }
        } else {
            m_available = true;
            m_handlers.insert(scheme, parseHandlers(reply));
        }
        Q_EMIT changed();
    });
}

void DefaultApps::fetchDefault(const QString &scheme)
{
    if (m_pendingDefaults.contains(scheme)) {
        return;
    }
    m_pendingDefaults.insert(scheme);
    auto *watcher = new QDBusPendingCallWatcher(asyncCall(QStringLiteral("GetDefault"), { scheme }), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, scheme](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        m_pendingDefaults.remove(scheme);
        const QDBusMessage reply = w->reply();
        if (reply.type() == QDBusMessage::ReplyMessage && reply.arguments().size() >= 2) {
            m_defaults.insert(scheme, qMakePair(reply.arguments().at(0).toString(),
                                                reply.arguments().at(1).toBool()));
        } else {
            qWarning() << "URL dispatcher GetDefault" << scheme << reply.errorName() << reply.errorMessage();
        }
        Q_EMIT changed();
    });
}

QVariantList DefaultApps::handlers(const QStringList &schemes)
{
    if (schemes.isEmpty()) {
        return QVariantList();
    }
    for (const QString &scheme : schemes) {
        if (!m_handlers.contains(scheme)) {
            fetchHandlers(scheme);
        }
    }

    /* The apps of the first scheme that handle the others too (a browser
       for both http and https) */
    QVariantList apps = m_handlers.value(schemes.first());
    for (int i = 1; i < schemes.size(); i++) {
        QSet<QString> others;
        for (const QVariant &app : m_handlers.value(schemes.at(i))) {
            others.insert(app.toMap().value(QStringLiteral("desktopId")).toString());
        }
        QVariantList both;
        for (const QVariant &app : apps) {
            if (others.contains(app.toMap().value(QStringLiteral("desktopId")).toString())) {
                both.append(app);
            }
        }
        apps = both;
    }
    return apps;
}

QVariantMap DefaultApps::current(const QString &scheme)
{
    QVariantMap info;
    info[QStringLiteral("desktopId")] = QString();
    info[QStringLiteral("name")] = QString();
    info[QStringLiteral("icon")] = QString();
    info[QStringLiteral("userSet")] = false;

    if (!m_defaults.contains(scheme)) {
        fetchDefault(scheme);
    }
    if (!m_handlers.contains(scheme)) {
        fetchHandlers(scheme);
    }
    if (!m_defaults.contains(scheme)) {
        return info;
    }

    const QString desktopId = m_defaults.value(scheme).first;
    info[QStringLiteral("desktopId")] = desktopId;
    info[QStringLiteral("userSet")] = m_defaults.value(scheme).second;
    if (desktopId.isEmpty()) {
        return info;
    }
    info[QStringLiteral("name")] = desktopId;
    for (const QVariant &app : m_handlers.value(scheme)) {
        const QVariantMap map = app.toMap();
        if (map.value(QStringLiteral("desktopId")).toString() == desktopId) {
            info[QStringLiteral("name")] = map.value(QStringLiteral("name"));
            info[QStringLiteral("icon")] = map.value(QStringLiteral("icon"));
            break;
        }
    }
    return info;
}

bool DefaultApps::setDefault(const QStringList &schemes, const QString &desktopId)
{
    if (schemes.isEmpty()) {
        return false;
    }
    for (const QString &scheme : schemes) {
        /* Shown at once; "Automatic" shows the system's choice once the
           dispatcher answers */
        if (desktopId.isEmpty()) {
            m_defaults.remove(scheme);
        } else {
            m_defaults.insert(scheme, qMakePair(desktopId, true));
        }
        auto *watcher = new QDBusPendingCallWatcher(asyncCall(QStringLiteral("SetDefault"), { scheme, desktopId }), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, scheme](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusMessage reply = w->reply();
            if (reply.type() != QDBusMessage::ReplyMessage) {
                qWarning() << "URL dispatcher SetDefault" << scheme << reply.errorName() << reply.errorMessage();
            }
            m_defaults.remove(scheme);
            fetchDefault(scheme);
        });
    }
    Q_EMIT changed();
    return true;
}

void DefaultApps::refresh()
{
    for (const QString &scheme : m_handlers.keys()) {
        fetchHandlers(scheme);
    }
    for (const QString &scheme : m_defaults.keys()) {
        fetchDefault(scheme);
    }
}
