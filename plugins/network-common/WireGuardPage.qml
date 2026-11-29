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

/* A WireGuard VPN, new or saved: name, the interface's keys, addresses, DNS
 * servers and listen port, and its peers (public key, endpoint, allowed IPs,
 * persistent keepalive, preshared key). Keys stay hidden; a saved key field
 * left empty keeps the saved key. */
ItemPage {
    id: page
    objectName: "wireGuardPage"

    property alias uuid: editor.uuid
    // [{publicKey, endpoint, allowedIps, keepalive, presharedKey,
    // hasPresharedKey}] as edited.
    property var peers: []
    property string loadedUuid: ""

    title: editor.uuid === "" ? i18n.tr("Add WireGuard VPN")
                              : (editor.values.name !== undefined ? editor.values.name : "WireGuard")
    flickable: flick

    function newPeer() {
        return { publicKey: "", endpoint: "", allowedIps: "0.0.0.0/0, ::/0", keepalive: "25",
                 presharedKey: "", hasPresharedKey: false };
    }

    function load() {
        var v = editor.values;
        if (v.name === undefined) {
            if (peers.length === 0)
                peers = [newPeer()];
            return;
        }
        if (loadedUuid === editor.uuid) {
            // The secrets came in: the public key and which peers have a
            // preshared key.
            publicKeyField.text = privateKeyField.text !== "" ? editor.publicKey(privateKeyField.text) : v.publicKey;
            for (var i = 0; i < v.peers.length && i < peers.length; i++)
                peers[i].hasPresharedKey = v.peers[i].hasPresharedKey;
            peersChanged();
            return;
        }
        loadedUuid = editor.uuid;
        nameField.text = v.name;
        addressesField.text = v.addresses;
        dnsField.text = v.dns;
        portField.text = v.listenPort > 0 ? String(v.listenPort) : "";
        publicKeyField.text = v.publicKey;
        var list = [];
        for (var j = 0; j < v.peers.length; j++) {
            var p = v.peers[j];
            list.push({ publicKey: p.publicKey, endpoint: p.endpoint, allowedIps: p.allowedIps,
                        keepalive: p.keepalive > 0 ? String(p.keepalive) : "", presharedKey: "",
                        hasPresharedKey: p.hasPresharedKey });
        }
        peers = list;
    }

    function save() {
        var list = [];
        for (var i = 0; i < peers.length; i++)
            list.push({ publicKey: peers[i].publicKey, endpoint: peers[i].endpoint,
                        allowedIps: peers[i].allowedIps, keepalive: peers[i].keepalive,
                        presharedKey: peers[i].presharedKey });
        editor.save({ name: nameField.text, privateKey: privateKeyField.text, addresses: addressesField.text,
                      dns: dnsField.text, listenPort: portField.text, peers: list });
    }

    function errorText(error) {
        switch (error) {
        case "":
            return "";
        case "name":
            return i18n.tr("Enter a name.");
        case "privateKey":
            return i18n.tr("Enter or generate a valid private key.");
        case "address":
            return i18n.tr("Enter addresses as 10.0.0.2/32, separated by commas.");
        case "dns":
            return i18n.tr("Enter a valid DNS server address.");
        case "listenPort":
            return i18n.tr("Enter a listen port from 1 to 65535, or leave it empty.");
        case "noPeer":
            return i18n.tr("Add a peer.");
        case "peerKey":
            return i18n.tr("Enter the peer's public key.");
        case "endpoint":
            return i18n.tr("Enter the endpoint as host:port.");
        case "allowedIps":
            return i18n.tr("Enter the allowed IPs as 0.0.0.0/0, separated by commas.");
        case "keepalive":
            return i18n.tr("Enter the keepalive in seconds, or leave it empty.");
        case "presharedKey":
            return i18n.tr("Enter a valid preshared key, or leave it empty.");
        case "secrets":
            return i18n.tr("Could not read the saved keys. Try again.");
        case "file":
        case "gone":
            return i18n.tr("This VPN is no longer saved.");
        default:
            return error;
        }
    }

    WireGuardEditor {
        id: editor
        onValuesChanged: page.load()
        onSaved: function(ok, error, uuid) {
            if (ok)
                pageStack.removePages(page);
        }
    }

    NetworkConnection {
        id: conn
        uuid: editor.uuid
        onForgotten: function(ok, error) {
            if (ok)
                pageStack.removePages(page);
        }
    }

    Component.onCompleted: load()

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            width: flick.width

            Column {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                spacing: units.gu(1)
                topPadding: units.gu(2)
                bottomPadding: units.gu(1)

                Label { text: i18n.tr("Name") }
                TextField {
                    id: nameField
                    objectName: "wgName"
                    width: parent.width
                    placeholderText: i18n.tr("Home VPN")
                }

                Label { text: i18n.tr("Private key") }
                Row {
                    width: parent.width
                    spacing: units.gu(1)
                    TextField {
                        id: privateKeyField
                        objectName: "wgPrivateKey"
                        width: parent.width - generate.width - parent.spacing
                        echoMode: TextInput.Password
                        inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                        placeholderText: editor.values.hasPrivateKey ? i18n.tr("Saved (unchanged)") : i18n.tr("Required")
                        onTextChanged: publicKeyField.text = text !== "" ? editor.publicKey(text)
                                                                         : (editor.values.publicKey || "")
                    }
                    Button {
                        id: generate
                        objectName: "wgGenerate"
                        text: i18n.tr("Generate")
                        onClicked: privateKeyField.text = editor.generateKeyPair().privateKey
                    }
                }

                Label { text: i18n.tr("Public key") }
                TextField {
                    id: publicKeyField
                    objectName: "wgPublicKey"
                    width: parent.width
                    readOnly: true
                    placeholderText: i18n.tr("From the private key")
                }

                Label { text: i18n.tr("Addresses") }
                TextField {
                    id: addressesField
                    objectName: "wgAddresses"
                    width: parent.width
                    placeholderText: "10.0.0.2/32, fd00::2/128"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                }

                Label { text: i18n.tr("DNS servers") }
                TextField {
                    id: dnsField
                    objectName: "wgDns"
                    width: parent.width
                    placeholderText: "10.0.0.1"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                }

                Label { text: i18n.tr("Listen port") }
                TextField {
                    id: portField
                    objectName: "wgListenPort"
                    width: parent.width
                    placeholderText: i18n.tr("Automatic")
                    inputMethodHints: Qt.ImhDigitsOnly
                }
            }

            Repeater {
                model: page.peers.length
                delegate: Column {
                    id: peerItem
                    width: column.width

                    readonly property var peer: page.peers[index] || page.newPeer()

                    SettingsItemTitle {
                        text: page.peers.length > 1 ? i18n.tr("Peer %1").arg(index + 1) : i18n.tr("Peer")
                    }

                    Column {
                        anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                        spacing: units.gu(1)
                        bottomPadding: units.gu(1)

                        Label { text: i18n.tr("Public key") }
                        TextField {
                            objectName: "wgPeerKey_" + index
                            width: parent.width
                            text: peerItem.peer.publicKey
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                            onTextChanged: if (page.peers[index]) page.peers[index].publicKey = text
                        }
                        Label { text: i18n.tr("Endpoint") }
                        TextField {
                            objectName: "wgPeerEndpoint_" + index
                            width: parent.width
                            text: peerItem.peer.endpoint
                            placeholderText: "vpn.example.com:51820"
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhUrlCharactersOnly
                            onTextChanged: if (page.peers[index]) page.peers[index].endpoint = text
                        }
                        Label { text: i18n.tr("Allowed IPs") }
                        TextField {
                            objectName: "wgPeerAllowed_" + index
                            width: parent.width
                            text: peerItem.peer.allowedIps
                            placeholderText: "0.0.0.0/0, ::/0"
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                            onTextChanged: if (page.peers[index]) page.peers[index].allowedIps = text
                        }
                        Label { text: i18n.tr("Persistent keepalive (seconds)") }
                        TextField {
                            objectName: "wgPeerKeepalive_" + index
                            width: parent.width
                            text: peerItem.peer.keepalive
                            placeholderText: i18n.tr("Off")
                            inputMethodHints: Qt.ImhDigitsOnly
                            onTextChanged: if (page.peers[index]) page.peers[index].keepalive = text
                        }
                        Label { text: i18n.tr("Preshared key") }
                        TextField {
                            objectName: "wgPeerPsk_" + index
                            width: parent.width
                            echoMode: TextInput.Password
                            placeholderText: peerItem.peer.hasPresharedKey ? i18n.tr("Saved (unchanged)") : i18n.tr("Optional")
                            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                            onTextChanged: if (page.peers[index]) page.peers[index].presharedKey = text
                        }
                        Button {
                            objectName: "wgRemovePeer_" + index
                            visible: page.peers.length > 1
                            text: i18n.tr("Remove peer")
                            onClicked: {
                                page.peers.splice(index, 1);
                                page.peersChanged();
                            }
                        }
                    }
                }
            }

            SettingsListItems.SingleControl {
                Button {
                    objectName: "wgAddPeer"
                    text: i18n.tr("Add peer")
                    anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                    onClicked: {
                        page.peers.push(page.newPeer());
                        page.peersChanged();
                    }
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: page.errorText(editor.error)
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
            }

            SettingsListItems.SingleControl {
                Button {
                    objectName: "wgSave"
                    text: i18n.tr("Save")
                    color: theme.palette.normal.positive
                    enabled: !editor.busy
                    anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                    onClicked: page.save()
                }
            }

            SettingsListItems.SingleControl {
                visible: editor.uuid !== ""
                Button {
                    objectName: "wgDelete"
                    text: i18n.tr("Delete this VPN")
                    color: theme.palette.normal.negative
                    anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                    onClicked: conn.forget()
                }
            }
        }
    }
}
