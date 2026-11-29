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
#include <QDebug>
#include <QSet>
#include <QUrl>

namespace {

const QString SERVICE = QStringLiteral("com.lomiri.URLDispatcher");
const QString PATH = QStringLiteral("/com/lomiri/URLDispatcher");
const QString INTERFACE = QStringLiteral("com.lomiri.URLDispatcher");

QDBusMessage call(const QString &method, const QVariantList &args)
{
    QDBusMessage message = QDBusMessage::createMethodCall(SERVICE, PATH, INTERFACE, method);
    message.setArguments(args);
    QDBusMessage reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 10000);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qWarning() << "URL dispatcher" << method << args << reply.errorName() << reply.errorMessage();
    }
    return reply;
}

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

} // namespace

DefaultApps::DefaultApps(QObject *parent)
    : QObject(parent)
{
}

bool DefaultApps::available() const
{
    bool ok = false;
    handlersFor(QStringLiteral("http"), &ok);
    return ok;
}

QVariantList DefaultApps::handlersFor(const QString &scheme, bool *ok) const
{
    QVariantList apps;
    QDBusMessage reply = call(QStringLiteral("ListHandlers"), { scheme });
    if (ok) {
        *ok = reply.type() == QDBusMessage::ReplyMessage;
    }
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

QVariantList DefaultApps::handlers(const QStringList &schemes) const
{
    if (schemes.isEmpty()) {
        return QVariantList();
    }

    /* The apps of the first scheme that handle the others too (a browser
       for both http and https) */
    QVariantList apps = handlersFor(schemes.first());
    for (int i = 1; i < schemes.size(); i++) {
        QSet<QString> others;
        for (const QVariant &app : handlersFor(schemes.at(i))) {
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

QVariantMap DefaultApps::current(const QString &scheme) const
{
    QVariantMap info;
    info[QStringLiteral("desktopId")] = QString();
    info[QStringLiteral("name")] = QString();
    info[QStringLiteral("icon")] = QString();
    info[QStringLiteral("userSet")] = false;

    QDBusMessage reply = call(QStringLiteral("GetDefault"), { scheme });
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 2) {
        return info;
    }

    const QString desktopId = reply.arguments().at(0).toString();
    info[QStringLiteral("desktopId")] = desktopId;
    info[QStringLiteral("userSet")] = reply.arguments().at(1).toBool();
    if (desktopId.isEmpty()) {
        return info;
    }

    info[QStringLiteral("name")] = desktopId;
    for (const QVariant &app : handlersFor(scheme)) {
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
    bool ok = !schemes.isEmpty();
    for (const QString &scheme : schemes) {
        QDBusMessage reply = call(QStringLiteral("SetDefault"), { scheme, desktopId });
        ok = ok && reply.type() == QDBusMessage::ReplyMessage;
    }
    Q_EMIT changed();
    return ok;
}
