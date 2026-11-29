/*
 * This file is part of system-settings
 *
 * Copyright (C) 2016 Canonical Ltd.
 *
 * Contact: Jonas G. Drange <jonas.drange@canonical.com>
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
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import Lomiri.Components.Popups 1.3
import Lomiri.Connectivity 1.0
import Lomiri.Settings.Vpn 0.1
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0

ItemPage {
    id: root
    title: i18n.tr("VPN")
    objectName: "vpnPage"
    flickable: scrollWidget

    property var diag

    function openConnection(connection, isNew) {
        pageStack.addPageToNextColumn(root, vpnEditorDialog, {
            "connection": connection,
            "isNew": isNew
        });
    }

    function previewConnection(connection) {
        diag = PopupUtils.open(vpnPreviewDialog, root, {"connection": connection});
    }

    Flickable {
        id: scrollWidget
        anchors {
            fill: parent
            topMargin: units.gu(1)
            bottomMargin: units.gu(1)
        }
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: (contentHeight > root.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            anchors { left: parent.left; right: parent.right }

            VpnList {
                id: list
                anchors { left: parent.left; right: parent.right }
                model: Connectivity.vpnConnections

                onClickedConnection: previewConnection(connection)
            }

            ListItem.Caption {
                // We do not yet support configuration files.
                visible: false
                anchors {
                    left: parent.left
                    right: parent.right
                }
                text : i18n.tr("To add a VPN configuration, download its config file or configure it manually.")
            }

            ListItem.SingleControl {
                control: Button {
                    objectName: "addVpnButton"
                    text : i18n.tr("Add Manual Configuration…")
                    onClicked: Connectivity.vpnConnections.add(VpnConnection.OPENVPN)
                }
            }

            /* WireGuard: NetworkManager's own WireGuard connections (the
               OpenVPN and PPTP list above is lomiri-indicator-network's). */

            SettingsItemTitle {
                text: "WireGuard"
            }

            ConnectionsModel {
                id: wireguard
                type: "wireguard"
            }

            Repeater {
                model: wireguard
                delegate: SettingsListItems.Standard {
                    id: wgItem
                    objectName: "wireguard_" + index
                    text: model.name
                    property NetworkConnection connection: NetworkConnection {
                        uuid: model.uuid
                    }
                    layout.subtitle.text: connection.state === "connected" ? i18n.tr("Connected")
                                        : connection.state === "connecting" ? i18n.tr("Connecting…")
                                        : connection.error !== "" ? connection.error : ""
                    onClicked: pageStack.addPageToNextColumn(root, wireGuardPage, { uuid: model.uuid })

                    Switch {
                        id: wgSwitch
                        objectName: "wireguardSwitch_" + index
                        checked: wgItem.connection.state !== ""
                        onTriggered: checked ? wgItem.connection.connectNow() : wgItem.connection.disconnectNow()
                        Connections {
                            target: wgItem.connection
                            function onChanged() { wgSwitch.checked = wgItem.connection.state !== "" }
                        }
                    }
                }
            }

            ListItem.SingleControl {
                control: Button {
                    objectName: "addWireGuardButton"
                    text: i18n.tr("Add WireGuard VPN…")
                    onClicked: pageStack.addPageToNextColumn(root, wireGuardPage, { uuid: "" })
                }
            }

            ListItem.SingleControl {
                control: Button {
                    objectName: "importWireGuardButton"
                    text: i18n.tr("Import WireGuard Configuration…")
                    onClicked: pageStack.addPageToNextColumn(root, wireGuardImport)
                }
            }

            /* Tailscale, when installed (the tailscale snap). */

            Tailscale {
                id: tailscale
                onLoginUrl: function(url) { Qt.openUrlExternally(url) }
            }

            Timer {
                interval: 5000
                repeat: true
                running: tailscale.available && root.visible
                onTriggered: tailscale.refresh()
            }

            SettingsItemTitle {
                visible: tailscale.available
                text: "Tailscale"
            }

            SettingsListItems.Standard {
                objectName: "tailscale"
                visible: tailscale.available
                text: "Tailscale"
                layout.subtitle.text: root.tailscaleState()
                layout.subtitle.maximumLineCount: 2

                ActivityIndicator {
                    running: tailscale.busy
                    visible: running
                }
                Switch {
                    id: tailscaleSwitch
                    objectName: "tailscaleSwitch"
                    enabled: !tailscale.busy && tailscale.state !== "" && tailscale.state !== "NeedsLogin"
                             && tailscale.state !== "NeedsMachineAuth"
                    checked: tailscale.state === "Running" || tailscale.state === "Starting"
                    onTriggered: tailscale.setRunning(checked)
                    Connections {
                        target: tailscale
                        function onChanged() {
                            tailscaleSwitch.checked = tailscale.state === "Running" || tailscale.state === "Starting"
                        }
                        function onBusyChanged() {
                            if (!tailscale.busy)
                                tailscaleSwitch.checked = tailscale.state === "Running" || tailscale.state === "Starting"
                        }
                    }
                }
            }

            SettingsListItems.SingleValue {
                visible: tailscale.available && tailscale.state === "Running" && tailscale.hostName !== ""
                text: i18n.tr("Device name")
                value: tailscale.hostName
            }

            SettingsListItems.SingleValue {
                visible: tailscale.available && tailscale.state === "Running" && tailscale.addresses.length > 0
                text: i18n.tr("Tailscale addresses")
                value: tailscale.addresses.join(", ")
            }

            SettingsListItems.SingleValue {
                visible: tailscale.available && tailscale.state === "Running" && tailscale.tailnet !== ""
                text: i18n.tr("Tailnet")
                value: tailscale.tailnet
            }

            ListItem.SingleControl {
                visible: tailscale.available && tailscale.state === "NeedsLogin"
                control: Button {
                    objectName: "tailscaleLogin"
                    text: i18n.tr("Log In to Tailscale…")
                    enabled: !tailscale.busy
                    onClicked: tailscale.login()
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: tailscale.available && text !== ""
                text: tailscale.error === "" ? ""
                      : tailscale.error === "operator" ? i18n.tr("Could not get permission to control Tailscale.")
                      : tailscale.error === "daemon" ? i18n.tr("The Tailscale service is not running.")
                      : tailscale.error
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
            }
        }
    }

    function tailscaleState() {
        switch (tailscale.state) {
        case "Running":
            return tailscale.addresses.length > 0
                   ? i18n.tr("Connected (%1)").arg(tailscale.addresses[0]) : i18n.tr("Connected");
        case "Starting":
            return i18n.tr("Connecting…");
        case "Stopped":
            return i18n.ctr("Tailscale state", "Off");
        case "NeedsLogin":
            return i18n.tr("Not logged in");
        case "NeedsMachineAuth":
            return i18n.tr("Waiting for the tailnet admin to approve this device");
        default:
            return i18n.tr("The Tailscale service is not running.");
        }
    }

    Component {
        id: wireGuardPage
        WireGuardPage {}
    }

    Component {
        id: wireGuardImport
        WireGuardImportPage {}
    }

    Component {
        id: vpnEditorDialog
        VpnEditor {
            id: vpnEditorPage
            onTypeChanged: {
                connection.remove();
                pageStack.removePages(vpnEditorPage);
                Connectivity.vpnConnections.add(type);
            }
            onReconnectionPrompt: PopupUtils.open(reconnPrompt)
            onDone: pageStack.removePages(vpnEditorPage)
        }
    }

    Component {
        id: vpnPreviewDialog
        VpnPreviewDialog {
            onChangeClicked: {
                PopupUtils.close(diag);
                openConnection(connection);
            }
        }
    }

    Component {
        id: reconnPrompt
        Dialog {
            id: reconnPromptDiag
            title: i18n.tr("VPN reconnection required.")
            text: i18n.tr("You need to reconnect for changes to have an effect.")

            ListItem.SingleControl {
                control: Button {
                    width: parent.width
                    text : i18n.tr("OK")
                    onClicked: PopupUtils.close(reconnPromptDiag);
                }
            }
        }
    }

    Connections {
        target: Connectivity.vpnConnections
        function onAddFinished(connection) { openConnection(connection, true) }
    }
}
