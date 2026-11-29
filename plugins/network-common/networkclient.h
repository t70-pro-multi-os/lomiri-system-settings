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

#ifndef LSS_NETWORK_CLIENT_H
#define LSS_NETWORK_CLIENT_H

#include <NetworkManager.h>

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

/* The process's NetworkManager client (libnm), shared by the network pages.
 * libnm keeps its objects current from NetworkManager's D-Bus signals on the
 * main GLib context, which Qt's event loop runs. changed() follows any change
 * of a connection profile, a device (state, addresses, access points) or an
 * active connection, at most once per event loop pass. */
class NetworkClient : public QObject
{
    Q_OBJECT

public:
    static NetworkClient *instance();

    NMClient *client() const { return m_client; }
    QString error() const { return m_error; }

    NMRemoteConnection *connectionByUuid(const QString &uuid) const;
    // The active connection of a profile, or null.
    NMActiveConnection *activeConnection(const QString &uuid) const;
    // The device a profile is active on, or null.
    NMDevice *deviceOf(const QString &uuid) const;
    // Whether a device can activate a profile now (a saved Wi-Fi network in
    // range, an Ethernet profile with the cable in).
    bool isAvailable(const QString &uuid) const;

    // "wifi", "ethernet", "gsm", "wireguard" (profiles only) or "other".
    static QString kind(NMConnection *connection);
    static QString kind(NMDevice *device);
    // A profile's name as people know it: a Wi-Fi network's SSID, otherwise
    // the profile's name.
    static QString displayName(NMConnection *connection);

    // What the settings pages show of a device: {iface, state ("connected",
    // "connecting", "disconnected", "unavailable", "deactivating",
    // "failed"), carrier, speed (Mb/s), hwAddress, ipv4 ["a.b.c.d/p"],
    // ipv6 [...], gateway, gateway6, dns [...], connectionUuid,
    // connectionName, availableUuids [...]}, and for Wi-Fi ssid, strength
    // (%), frequency (MHz), bitrate (Mb/s).
    static QVariantMap deviceStatus(NMDevice *device);

Q_SIGNALS:
    void changed();

private:
    NetworkClient();

    void watch(gpointer object);
    void watchConnection(NMRemoteConnection *connection);
    void watchDevice(NMDevice *device);
    void queueChanged();

    static void onAnySignal(gpointer instance, gpointer self);
    static void onNotify(GObject *object, GParamSpec *spec, gpointer self);
    static void onObjectAdded(GObject *client, GObject *object, gpointer self);
    static void onWatchedGone(gpointer self, GObject *gone);

    NMClient *m_client = nullptr;
    QString m_error;
    QSet<gpointer> m_watched;
    QTimer m_changed;
};

#endif
