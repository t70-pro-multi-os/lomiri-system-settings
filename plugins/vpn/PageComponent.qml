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
    property string exportMessage: ""

    // As the WireGuard apps' "Allow multiple simultaneous tunnels": off,
    // turning one WireGuard VPN on turns the others off.
    VpnPreferences {
        id: vpnSettings
    }

    WireGuardExporter {
        id: exporter
        onExported: function(ok, path, error) {
            root.exportMessage = ok ? i18n.tr("Saved to “%1”. It holds private keys: keep it safe.").arg(path)
                               : error === "none" ? i18n.tr("No WireGuard VPNs to export.")
                               : i18n.tr("Could not export: %1").arg(error);
        }
    }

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
                id: wgRepeater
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
                        onTriggered: {
                            if (checked && !vpnSettings.multipleTunnels) {
                                for (var i = 0; i < wgRepeater.count; i++) {
                                    var other = wgRepeater.itemAt(i);
                                    if (i !== index && other && other.connection.state !== "")
                                        other.connection.disconnectNow();
                                }
                            }
                            checked ? wgItem.connection.connectNow() : wgItem.connection.disconnectNow();
                        }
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

            SettingsListItems.Standard {
                objectName: "wireguardMultiple"
                text: i18n.tr("Allow several WireGuard VPNs at once")
                layout.subtitle.text: vpnSettings.multipleTunnels ? i18n.tr("Several WireGuard VPNs may be on at the same time.")
                                                                 : i18n.tr("Turning one WireGuard VPN on turns the others off.")
                layout.subtitle.maximumLineCount: 2
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    objectName: "wireguardMultipleSwitch"
                    checked: vpnSettings.multipleTunnels
                    onTriggered: vpnSettings.multipleTunnels = checked
                }
            }

            SettingsListItems.Standard {
                objectName: "wireguardAllOff"
                visible: wireguard.count > 0
                text: i18n.tr("Turn All WireGuard VPNs Off")
                onClicked: {
                    for (var i = 0; i < wgRepeater.count; i++) {
                        var item = wgRepeater.itemAt(i);
                        if (item && item.connection.state !== "")
                            item.connection.disconnectNow();
                    }
                }
            }

            SettingsListItems.StandardProgression {
                objectName: "wireguardExportAll"
                visible: wireguard.count > 0
                text: i18n.tr("Export WireGuard VPNs to a Zip File")
                layout.subtitle.text: root.exportMessage !== "" ? root.exportMessage : i18n.tr("Saved in Downloads")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                enabled: !exporter.busy
                progressionVisible: false
                onClicked: exporter.exportAll()
            }

            SettingsListItems.StandardProgression {
                objectName: "wireguardLog"
                text: i18n.tr("WireGuard Log")
                onClicked: pageStack.addPageToNextColumn(root, logPage,
                                                         { unit: "NetworkManager.service", matches: ["wireguard", "wg"],
                                                           fileName: "wireguard-log" })
            }

            /* Tailscale, when installed (the tailscale snap): its page has the
               accounts, exit node, subnets, DNS, devices and settings. */

            Tailscale {
                id: tailscale
            }

            Timer {
                interval: 5000
                repeat: true
                triggeredOnStart: true
                running: tailscale.available && root.visible
                onTriggered: tailscale.refresh()
            }

            SettingsItemTitle {
                visible: tailscale.available
                text: "Tailscale"
            }

            SettingsListItems.StandardProgression {
                objectName: "tailscale"
                visible: tailscale.available
                text: "Tailscale"
                layout.subtitle.text: root.tailscaleState()
                layout.subtitle.maximumLineCount: 2
                layout.subtitle.wrapMode: Text.WordWrap
                onClicked: pageStack.addPageToNextColumn(root, tailscalePage, { tailscale: tailscale })

                ActivityIndicator {
                    running: tailscale.busy
                    visible: running
                }
                Icon {
                    visible: (tailscale.info.health || []).length > 0
                    width: units.gu(2.5)
                    height: width
                    name: "dialog-warning-symbolic"
                    color: theme.palette.normal.activity
                }
                Switch {
                    id: tailscaleSwitch
                    objectName: "tailscaleSwitch"
                    enabled: !tailscale.busy && tailscale.state !== "" && tailscale.state !== "NeedsLogin"
                             && tailscale.state !== "NeedsMachineAuth" && tailscale.state !== "NoState"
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
        }
    }

    function tailscaleState() {
        if (tailscale.error === "operator")
            return i18n.tr("Could not get permission to control Tailscale.");
        switch (tailscale.state) {
        case "Running":
            var exit = tailscale.prefs.autoExitNode ? i18n.tr("Best available") : "";
            for (var i = 0; exit === "" && i < tailscale.peers.length; i++) {
                if (tailscale.peers[i].exitNode)
                    exit = tailscale.peers[i].name;
            }
            var ip = tailscale.self.ipv4 || "";
            return exit !== "" ? i18n.tr("Connected, using exit node %1").arg(exit)
                 : ip !== "" ? i18n.tr("Connected (%1)").arg(ip) : i18n.tr("Connected");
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
        id: tailscalePage
        TailscalePage {}
    }

    Component {
        id: logPage
        LogPage {}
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
