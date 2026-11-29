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
import Lomiri.Content 1.3
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0
import "TailscaleTime.js" as T

/* A device of the tailnet, as the apps' device details: its addresses and
 * MagicDNS name to copy, system, owner, status, key expiry, connection,
 * routes; ping; sending it files with Taildrop; using it as exit node. */
ItemPage {
    id: page
    objectName: "tailscalePeerPage"
    title: peer.name || i18n.tr("Device")
    flickable: flick

    property Tailscale tailscale
    property string peerId
    property var peer: find()
    property var pings: []
    property bool pinging: false
    property string sendState: ""   // "", "sending", "sent", or an error
    property var activeTransfer: null

    function find() {
        for (var i = 0; i < tailscale.peers.length; i++) {
            if (tailscale.peers[i].id === peerId)
                return tailscale.peers[i];
        }
        return {};
    }

    function connectionText() {
        if (peer.connection === "direct")
            return i18n.tr("Direct connection");
        if (peer.connection === "relay")
            return peer.relay ? i18n.tr("Relayed connection (%1)").arg(peer.relay) : i18n.tr("Relayed connection");
        return peer.online ? i18n.tr("Idle") : "";
    }

    function taildropReason() {
        if (peer.taildrop)
            return "";
        switch (peer.taildropStatus) {
        case 5: return i18n.tr("This device is offline.");
        case 7: return i18n.tr("This device cannot receive files.");
        case 9: return i18n.tr("Files can be sent only to your own devices.");
        case 4: return i18n.tr("The tailnet does not allow Taildrop.");
        default: return peer.noFileSharingReason || i18n.tr("This device cannot receive files now.");
        }
    }

    function send(url) {
        page.sendState = "sending";
        tailscale.sendFile(url, peer.ipv4 || peer.ipv6 || peer.name);
    }

    Connections {
        target: tailscale
        function onChanged() { page.peer = page.find() }
        function onPingResult(result) {
            var list = page.pings.slice();
            list.push(result);
            if (list.length > 20)
                list.shift();
            page.pings = list;
        }
        function onPingFinished(ok) { page.pinging = false }
        function onFileSent(ok, message) {
            page.sendState = ok ? "sent" : (message || i18n.tr("Could not send the file."));
            if (page.activeTransfer) {
                page.activeTransfer.state = ContentTransfer.Finalized;
                page.activeTransfer = null;
            }
        }
    }

    Component.onDestruction: tailscale.stopPing()

    Connections {
        target: page.activeTransfer
        function onStateChanged() {
            // The file stays in the hub's store until it is sent.
            if (page.activeTransfer.state === ContentTransfer.Charged && page.activeTransfer.items.length > 0)
                page.send(String(page.activeTransfer.items[0].url));
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            width: flick.width

            CopyRow {
                objectName: "peerIPv4"
                text: i18n.tr("Tailscale IPv4 address")
                value: page.peer.ipv4 || ""
            }
            CopyRow {
                objectName: "peerIPv6"
                text: i18n.tr("Tailscale IPv6 address")
                value: page.peer.ipv6 || ""
            }
            CopyRow {
                objectName: "peerDnsName"
                text: i18n.tr("MagicDNS name")
                value: page.peer.dnsName || ""
            }

            SettingsListItems.SingleValue {
                text: i18n.tr("Status")
                value: page.peer.name !== undefined ? T.presence(page.peer) : ""
            }
            SettingsListItems.SingleValue {
                visible: value !== ""
                text: i18n.tr("Connection")
                value: page.connectionText()
            }
            SettingsListItems.SingleValue {
                visible: value !== ""
                text: i18n.tr("OS")
                value: T.osName(page.peer.os)
            }
            SettingsListItems.SingleValue {
                visible: value !== ""
                text: i18n.tr("Owner")
                value: page.peer.tags && page.peer.tags.length > 0 ? page.peer.tags.join(", ") : (page.peer.user || "")
            }
            SettingsListItems.SingleValue {
                visible: (page.peer.keyExpiry || "") !== ""
                text: i18n.tr("Key expiry")
                value: T.until(page.peer.keyExpiry || "")
                layout.subtitle.text: T.date(page.peer.keyExpiry || "")
            }
            SettingsListItems.SingleValue {
                visible: !!page.peer.primaryRoutes && page.peer.primaryRoutes.length > 0
                text: i18n.tr("Subnet routes")
                value: page.peer.primaryRoutes ? page.peer.primaryRoutes.filter(function(r) { return r !== "0.0.0.0/0" && r !== "::/0"; }).join(", ") : ""
            }
            SettingsListItems.SingleValue {
                visible: page.peer.exitNodeOption === true
                text: i18n.tr("Exit node")
                value: page.peer.exitNode ? i18n.tr("In use") : i18n.tr("Available")
            }

            ButtonRow {
                visible: page.peer.exitNodeOption === true
                objectName: "peerUseExitNode"
                text: page.peer.exitNode ? i18n.tr("Stop Using as Exit Node") : i18n.tr("Use as Exit Node")
                enabled: !tailscale.busy && !!(page.peer.online || page.peer.exitNode)
                onClicked: tailscale.setExitNode(page.peer.exitNode ? "" : (page.peer.ipv4 || page.peer.ipv6))
            }

            SettingsItemTitle {
                text: i18n.tr("Ping")
            }

            ButtonRow {
                objectName: "peerPing"
                text: page.pinging ? i18n.tr("Stop") : i18n.tr("Ping")
                onClicked: {
                    if (page.pinging) {
                        tailscale.stopPing();
                    } else {
                        page.pings = [];
                        page.pinging = true;
                        tailscale.ping(page.peer.ipv4 || page.peer.ipv6);
                    }
                }
            }

            Repeater {
                model: page.pings
                delegate: SettingsListItems.Standard {
                    text: modelData.ok ? modelData.latency : i18n.tr("No reply")
                    layout.subtitle.text: modelData.ok
                                          ? (modelData.direct ? i18n.tr("Direct connection (%1)").arg(modelData.via)
                                                              : i18n.tr("Relayed connection (%1)").arg(modelData.via))
                                          : modelData.text
                    layout.subtitle.maximumLineCount: 2
                    layout.subtitle.wrapMode: Text.WordWrap
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Taildrop")
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: page.taildropReason()
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            ButtonRow {
                objectName: "peerSendFile"
                text: i18n.tr("Send a File…")
                enabled: page.peer.taildrop === true && page.sendState !== "sending"
                onClicked: pageStack.addPageToNextColumn(page, pickerPage)
            }

            Row {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.sendState !== ""
                spacing: units.gu(1)
                ActivityIndicator {
                    running: page.sendState === "sending"
                    visible: running
                }
                Label {
                    width: parent.width - units.gu(4)
                    text: page.sendState === "sending" ? i18n.tr("Sending…")
                          : page.sendState === "sent" ? i18n.tr("Sent.") : page.sendState
                    color: page.sendState === "sending" || page.sendState === "sent" ? theme.palette.normal.backgroundText
                                                                                       : theme.palette.normal.negative
                    wrapMode: Text.WordWrap
                }
            }
        }
    }

    Component {
        id: pickerPage
        Page {
            id: picker
            header: PageHeader {
                title: i18n.tr("Send with Taildrop")
            }
            ContentStore {
                id: store
                scope: ContentScope.App
            }
            ContentPeerPicker {
                anchors { fill: parent; topMargin: picker.header.height }
                handler: ContentHandler.Source
                contentType: ContentType.All
                onPeerSelected: {
                    peer.selectionType = ContentTransfer.Single;
                    page.activeTransfer = peer.request(store);
                    pageStack.removePages(picker);
                }
                onCancelPressed: pageStack.removePages(picker)
            }
        }
    }
}
