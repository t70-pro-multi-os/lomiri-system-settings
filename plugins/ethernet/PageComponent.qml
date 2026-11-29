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

/* Each Ethernet adapter: link, speed, MAC address and addresses, and the
 * settings of the network it uses (IP settings, DNS, metered). */
ItemPage {
    id: root
    objectName: "ethernetPage"
    title: i18n.tr("Ethernet")
    flickable: flick

    NetworkDevices {
        id: adapters
        type: "ethernet"
    }

    // While an adapter goes away.
    readonly property var noDevice: ({ iface: "", state: "", carrier: false, speed: 0, ipv4: [], ipv6: [],
                                       gateway: "", dns: [], hwAddress: "", connectionUuid: "",
                                       availableUuids: [] })

    function stateText(device) {
        switch (device.state) {
        case "connected":
            return i18n.tr("Connected");
        case "connecting":
            return i18n.tr("Connecting…");
        case "deactivating":
            return i18n.tr("Disconnecting…");
        case "failed":
            return i18n.tr("Could not connect");
        default:
            return device.carrier ? i18n.tr("Not connected") : i18n.tr("Cable unplugged");
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(2)
        boundsBehavior: (contentHeight > root.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            width: flick.width

            Item {
                width: parent.width
                height: units.gu(2)
                visible: !adapters.present
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: !adapters.present
                text: i18n.tr("No Ethernet adapter is connected.")
                wrapMode: Text.WordWrap
            }

            Repeater {
                // By count, so that a status change updates the adapter's
                // items instead of making them anew (and losing edits).
                model: adapters.devices.length
                delegate: Column {
                    id: adapter
                    width: column.width

                    readonly property var device: adapters.devices[index] || root.noDevice
                    // The profile in use, else the one NetworkManager would
                    // use with the cable in.
                    readonly property string profile: device.connectionUuid !== ""
                                                      ? device.connectionUuid
                                                      : (device.availableUuids.length > 0 ? device.availableUuids[0] : "")

                    SettingsItemTitle {
                        visible: adapters.devices.length > 1
                        text: adapter.device.iface
                    }
                    SettingsListItems.SingleValue {
                        text: i18n.tr("Status")
                        value: root.stateText(adapter.device)
                    }
                    SettingsListItems.SingleValue {
                        visible: adapter.device.carrier && adapter.device.speed > 0
                        text: i18n.tr("Link speed")
                        value: i18n.tr("%1 Mbps").arg(adapter.device.speed)
                    }
                    Repeater {
                        model: adapter.device.ipv4
                        delegate: SettingsListItems.SingleValue {
                            text: i18n.tr("IP address")
                            value: modelData
                        }
                    }
                    SettingsListItems.SingleValue {
                        visible: adapter.device.gateway !== ""
                        text: i18n.tr("Gateway")
                        value: adapter.device.gateway
                    }
                    Repeater {
                        model: adapter.device.ipv6
                        delegate: SettingsListItems.SingleValue {
                            text: i18n.tr("IPv6 address")
                            value: modelData
                        }
                    }
                    SettingsListItems.SingleValue {
                        visible: adapter.device.dns.length > 0
                        text: i18n.tr("DNS servers")
                        value: adapter.device.dns.join(", ")
                    }
                    SettingsListItems.SingleValue {
                        text: i18n.tr("MAC address")
                        value: adapter.device.hwAddress
                    }
                    ConnectionSettings {
                        width: column.width
                        visible: adapter.profile !== ""
                        uuid: adapter.profile
                        showStatus: false
                    }
                }
            }
        }
    }
}
