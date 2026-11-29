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
#include <QHash>
#include <QPair>
#include <QSet>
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

    /* Whether the dispatcher has the default app methods (true until a
       call says otherwise) */
    bool available() const;

    /* The apps that can open URLs of every scheme in @schemes, as maps of
       desktopId, appId, name and icon (an image URL). Answers from what is
       known and asks the dispatcher for the rest without waiting: changed()
       follows when the answer arrives, so the page never blocks. */
    Q_INVOKABLE QVariantList handlers(const QStringList &schemes);

    /* The app URLs of @scheme open with: desktopId ("" for none), name,
       icon and userSet (chosen by the user, not by the system); from what
       is known, as handlers() */
    Q_INVOKABLE QVariantMap current(const QString &scheme);

    /* Choose @desktopId for every scheme in @schemes; "" goes back to the
       system's choice. Shown at once, confirmed by the dispatcher after. */
    Q_INVOKABLE bool setDefault(const QStringList &schemes, const QString &desktopId);

    /* Ask the dispatcher again for everything known, keeping what is
       shown until the answers arrive (the page calls it when it shows) */
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void changed();

private:
    void fetchHandlers(const QString &scheme);
    void fetchDefault(const QString &scheme);

    bool m_available = true;
    QHash<QString, QVariantList> m_handlers;
    QHash<QString, QPair<QString, bool>> m_defaults;
    QSet<QString> m_pendingHandlers;
    QSet<QString> m_pendingDefaults;
};

#endif // DEFAULT_APPS_H
