/*
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranties of
 * MERCHANTABILITY, SATISFACTORY QUALITY, or FITNESS FOR A PARTICULAR
 * PURPOSE.  See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef LSS_NETWORK_PROXYDATA_H
#define LSS_NETWORK_PROXYDATA_H

#include <QByteArray>
#include <QString>

typedef struct _NMConnection NMConnection;
typedef struct _GError GError;

/* A manual proxy, which NetworkManager has no setting for, is kept in the
 * profile's "user" setting (NetworkManager's data for applications) as
 * com.lomiri.system-settings.proxy.mode=manual, .host, .port and .exclude
 * (a comma list); lomiri-system-settings-extras' proxy service applies it.
 * (A PAC URL is NetworkManager's own proxy setting, method auto.)
 *
 * An earlier version kept these keys under another namespace
 * (<namespace>.proxy.mode=manual with .host and .port). They are read while
 * the profile has none of the current ones (so does the proxy service) and
 * replaced by the current ones when the network is saved. */
namespace ProxyData {

extern const char Namespace[];

struct Manual {
    bool set = false;
    QString host;
    QString port;
    QString exclude;
};

// The manual proxy kept in the profile; set is false for none.
Manual read(NMConnection *connection);

// Keeps a manual proxy (exclude may be empty) or, manual false, none, in
// the current keys only: an earlier namespace's keys go. A user setting
// left without data goes too.
bool write(NMConnection *connection, bool manual, const QByteArray &host, const QByteArray &port,
           const QByteArray &exclude, GError **error);

} // namespace ProxyData

#endif // LSS_NETWORK_PROXYDATA_H
