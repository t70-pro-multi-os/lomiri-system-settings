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

#ifndef DEFAULT_APPS_H
#define DEFAULT_APPS_H

#include <QObject>
#include <QStringList>
#include <QVariant>

/* The default apps for URL schemes, through lomiri-url-dispatcher's
   ListHandlers, GetDefault and SetDefault: the dispatcher keeps them as the
   user's XDG defaults (mimeapps.list) and starts them for every link. */
class DefaultApps : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)

public:
    explicit DefaultApps(QObject *parent = nullptr);

    /* Whether the dispatcher has the default app methods */
    bool available() const;

    /* The apps that can open URLs of every scheme in @schemes, as maps of
       desktopId, appId, name and icon (an image URL) */
    Q_INVOKABLE QVariantList handlers(const QStringList &schemes) const;

    /* The app URLs of @scheme open with: desktopId ("" for none), name,
       icon and userSet (chosen by the user, not by the system) */
    Q_INVOKABLE QVariantMap current(const QString &scheme) const;

    /* Choose @desktopId for every scheme in @schemes; "" goes back to the
       system's choice */
    Q_INVOKABLE bool setDefault(const QStringList &schemes, const QString &desktopId);

Q_SIGNALS:
    void changed();

private:
    QVariantList handlersFor(const QString &scheme, bool *ok = nullptr) const;
};

#endif // DEFAULT_APPS_H
