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

#include "logreader.h"
#include "networkconnection.h"
#include "networkmodels.h"
#include "qrdecoder.h"
#include "tailscale.h"
#include "vpnpreferences.h"
#include "wireguard.h"

#include <QtQml/QQmlExtensionPlugin>
#include <QtQml/qqml.h>

/* Lomiri.SystemSettings.Network: the network settings the Wi-Fi, Ethernet,
 * Cellular and VPN pages share (a network's settings page, saved networks,
 * WireGuard with its archive export, status and QR codes, Tailscale). */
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
        qmlRegisterType<WireGuardExporter>(uri, 1, 0, "WireGuardExporter");
        qmlRegisterType<WireGuardStatus>(uri, 1, 0, "WireGuardStatus");
        qmlRegisterType<QrDecoder>(uri, 1, 0, "QrDecoder");
        qmlRegisterType<LogReader>(uri, 1, 0, "LogReader");
        qmlRegisterType<VpnPreferences>(uri, 1, 0, "VpnPreferences");
        qmlRegisterType<Tailscale>(uri, 1, 0, "Tailscale");
    }
};

#include "plugin.moc"
