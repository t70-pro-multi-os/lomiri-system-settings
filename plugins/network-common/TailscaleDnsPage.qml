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

import QtQuick 2.12
import Lomiri.Components 1.3
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0

/* Tailscale's DNS, as the apps' DNS settings: using Tailscale DNS or not,
 * and what it is (MagicDNS, resolvers, search domains, split DNS), or the
 * system's resolvers when not. */
ItemPage {
    id: page
    objectName: "tailscaleDnsPage"
    title: i18n.tr("DNS settings")
    flickable: flick

    property Tailscale tailscale
    property var dns: ({})

    Component.onCompleted: tailscale.dnsStatus()

    Connections {
        target: tailscale
        function onDnsStatusFinished(status) { page.dns = status }
        function onPrefsChanged() { tailscale.dnsStatus() }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            width: flick.width

            SettingsListItems.Standard {
                objectName: "tailscaleUseDns"
                text: i18n.tr("Use Tailscale DNS")
                layout.subtitle.text: tailscale.state !== "Running"
                                      ? i18n.tr("Tailscale is not running. This device is using the system's DNS resolver.")
                                      : tailscale.prefs.corpDNS ? i18n.tr("This device is using Tailscale to resolve DNS names.")
                                                                : i18n.tr("This device is using the system DNS resolver.")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: dnsSwitch
                    enabled: !tailscale.busy
                    checked: tailscale.prefs.corpDNS === true
                    onTriggered: tailscale.set("accept-dns", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { dnsSwitch.checked = tailscale.prefs.corpDNS === true }
                    }
                }
            }

            SettingsListItems.SingleValue {
                visible: page.dns.valid === true
                text: "MagicDNS"
                value: page.dns.magicDNSEnabled ? i18n.tr("On") : i18n.tr("Off")
                layout.subtitle.text: page.dns.magicDNSSuffix || ""
            }

            CopyRow {
                text: i18n.tr("This device's name")
                value: page.dns.selfDNSName || ""
            }

            SettingsItemTitle {
                visible: page.dns.resolvers !== undefined && page.dns.resolvers.length > 0
                text: i18n.tr("Resolvers")
            }
            Repeater {
                model: page.dns.resolvers || []
                delegate: CopyRow {
                    text: modelData
                    value: modelData
                    layout.subtitle.text: ""
                }
            }

            SettingsItemTitle {
                visible: page.dns.searchDomains !== undefined && page.dns.searchDomains.length > 0
                text: i18n.tr("Search domains")
            }
            Repeater {
                model: page.dns.searchDomains || []
                delegate: SettingsListItems.Standard { text: modelData }
            }

            SettingsItemTitle {
                visible: page.dns.splitDNS !== undefined && page.dns.splitDNS.length > 0
                text: i18n.tr("Split DNS")
            }
            Repeater {
                model: page.dns.splitDNS || []
                delegate: SettingsListItems.Standard {
                    text: modelData.domain
                    layout.subtitle.text: modelData.resolvers.join(", ")
                }
            }

            SettingsItemTitle {
                visible: page.dns.valid === true
                text: i18n.tr("System DNS")
            }
            SettingsListItems.SingleValue {
                visible: page.dns.valid === true
                text: i18n.tr("Resolvers")
                value: page.dns.systemNameservers ? page.dns.systemNameservers.join(", ") : ""
            }
            SettingsListItems.SingleValue {
                visible: page.dns.systemSearchDomains !== undefined && page.dns.systemSearchDomains.length > 0
                text: i18n.tr("Search domains")
                value: page.dns.systemSearchDomains ? page.dns.systemSearchDomains.join(", ") : ""
            }
        }
    }
}
