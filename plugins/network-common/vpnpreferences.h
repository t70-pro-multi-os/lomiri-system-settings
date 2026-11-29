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

#ifndef LSS_NETWORK_VPNPREFERENCES_H
#define LSS_NETWORK_VPNPREFERENCES_H

#include <QObject>
#include <QSettings>

/* The VPN page's own preferences, in
 * ~/.config/lomiri-system-settings/vpn.conf: whether several WireGuard VPNs
 * may be on at once (the WireGuard apps' "Allow multiple simultaneous
 * tunnels", off by default). */
class VpnPreferences : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool multipleTunnels READ multipleTunnels WRITE setMultipleTunnels NOTIFY multipleTunnelsChanged)

public:
    explicit VpnPreferences(QObject *parent = nullptr)
        : QObject(parent)
        , m_settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("lomiri-system-settings"),
                     QStringLiteral("vpn"))
    {
    }

    bool multipleTunnels() const { return m_settings.value(QStringLiteral("wireguard/multipleTunnels"), false).toBool(); }
    void setMultipleTunnels(bool on)
    {
        if (on == multipleTunnels())
            return;
        m_settings.setValue(QStringLiteral("wireguard/multipleTunnels"), on);
        Q_EMIT multipleTunnelsChanged();
    }

Q_SIGNALS:
    void multipleTunnelsChanged();

private:
    QSettings m_settings;
};

#endif
