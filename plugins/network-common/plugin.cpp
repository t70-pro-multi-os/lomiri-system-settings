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

#include "networkconnection.h"
#include "networkmodels.h"
#include "tailscale.h"
#include "wireguard.h"

#include <QtQml/QQmlExtensionPlugin>
#include <QtQml/qqml.h>

/* Lomiri.SystemSettings.Network: the network settings the Wi-Fi, Ethernet,
 * Cellular and VPN pages share (a network's settings page, saved networks,
 * WireGuard, Tailscale). */
class NetworkSettingsPlugin : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QQmlExtensionInterface")

public:
    void registerTypes(const char *uri) override
    {
        Q_ASSERT(uri == QLatin1String("Lomiri.SystemSettings.Network"));
        qmlRegisterType<NetworkConnection>(uri, 1, 0, "NetworkConnection");
        qmlRegisterType<ConnectionsModel>(uri, 1, 0, "ConnectionsModel");
        qmlRegisterType<NetworkDevices>(uri, 1, 0, "NetworkDevices");
        qmlRegisterType<WireGuardEditor>(uri, 1, 0, "WireGuardEditor");
        qmlRegisterType<Tailscale>(uri, 1, 0, "Tailscale");
    }
};

#include "plugin.moc"
