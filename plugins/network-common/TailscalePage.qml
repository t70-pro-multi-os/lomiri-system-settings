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
import Lomiri.Components.Popups 1.3
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0
import "TailscaleTime.js" as T

/* Tailscale, as its apps have it: the connection and its health, the
 * account, the exit node, subnets and DNS, this device, the other devices
 * of the tailnet, and the settings (incoming connections, Tailscale SSH,
 * the web client, Taildrop, updates). */
ItemPage {
    id: page
    objectName: "tailscalePage"
    title: "Tailscale"
    flickable: flick

    property Tailscale tailscale
    property string search: ""

    readonly property bool running: tailscale.state === "Running"
    readonly property bool loggedIn: tailscale.state !== "" && tailscale.state !== "NeedsLogin"
                                     && tailscale.state !== "NoState"
    readonly property var prefs: tailscale.prefs
    readonly property var self: tailscale.self

    // The exit node in use: a peer, {auto} for the best available, or null.
    function currentExitNode() {
        var id = prefs.exitNodeID || "", ip = prefs.exitNodeIP || "";
        if (prefs.autoExitNode)
            return { auto: true };
        for (var i = 0; i < tailscale.peers.length; i++) {
            var p = tailscale.peers[i];
            if (p.exitNode || (id !== "" && p.id === id))
                return p;
        }
        return id !== "" || ip !== "" ? { name: ip || id } : null;
    }

    function exitNodeText() {
        var node = currentExitNode();
        if (!node)
            return i18n.tr("None");
        if (node.auto)
            return i18n.tr("Best available");
        return node.online === false ? i18n.tr("%1 (offline)").arg(node.name) : node.name;
    }

    function stateText() {
        switch (tailscale.state) {
        case "Running":
            var node = currentExitNode();
            return node ? i18n.tr("Connected, using exit node %1").arg(page.exitNodeText()) : i18n.tr("Connected");
        case "Starting":
            return i18n.tr("Connecting…");
        case "Stopped":
            return i18n.tr("Not connected");
        case "NeedsLogin":
            return i18n.tr("Not logged in");
        case "NeedsMachineAuth":
            return i18n.tr("Waiting for the tailnet admin to approve this device");
        default:
            return i18n.tr("The Tailscale service is not running.");
        }
    }

    function errorText(error) {
        return error === "" ? ""
             : error === "operator" ? i18n.tr("Could not get permission to control Tailscale.")
             : error === "daemon" ? i18n.tr("The Tailscale service is not running.")
             : error;
    }

    // The devices shown: matching the search, mine first, then by owner.
    function shownPeers() {
        var q = search.toLowerCase();
        var list = [];
        for (var i = 0; i < tailscale.peers.length; i++) {
            var p = tailscale.peers[i];
            if (q !== "" && (p.name + " " + p.dnsName + " " + p.addresses.join(" ") + " " + p.user + " " + p.os)
                    .toLowerCase().indexOf(q) < 0)
                continue;
            list.push({ peer: p, order: i });
        }
        // Mine first, then by owner; by name (the order tailscale.peers
        // has) within each.
        list.sort(function(a, b) {
            if (a.peer.mine !== b.peer.mine)
                return a.peer.mine ? -1 : 1;
            if (a.peer.user !== b.peer.user)
                return a.peer.user.localeCompare(b.peer.user);
            return a.order - b.order;
        });
        return list.map(function(e) { return e.peer; });
    }

    function openPeer(peer) {
        pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscalePeerPage.qml"),
                                      { tailscale: tailscale, peerId: peer.id });
    }

    Timer {
        interval: 5000
        repeat: true
        running: page.visible
        triggeredOnStart: true
        onTriggered: tailscale.refresh()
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
                objectName: "tailscaleConnect"
                text: i18n.tr("Connect")
                layout.subtitle.text: page.stateText()
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                ActivityIndicator {
                    running: tailscale.busy
                    visible: running
                }
                Switch {
                    id: connectSwitch
                    objectName: "tailscaleConnectSwitch"
                    enabled: !tailscale.busy && page.loggedIn && tailscale.state !== "NeedsMachineAuth"
                    checked: tailscale.state === "Running" || tailscale.state === "Starting"
                    onTriggered: tailscale.setRunning(checked)
                    Connections {
                        target: tailscale
                        function onChanged() {
                            connectSwitch.checked = tailscale.state === "Running" || tailscale.state === "Starting"
                        }
                        function onBusyChanged() {
                            if (!tailscale.busy)
                                connectSwitch.checked = tailscale.state === "Running" || tailscale.state === "Starting"
                        }
                    }
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: page.errorText(tailscale.error)
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            /* tailscaled's own warnings ("Health"), as the apps' health view. */
            Repeater {
                model: tailscale.info.health || []
                delegate: SettingsListItems.Standard {
                    objectName: "tailscaleHealth_" + index
                    text: i18n.tr("Warning")
                    layout.subtitle.text: modelData
                    layout.subtitle.maximumLineCount: 6
                    layout.subtitle.wrapMode: Text.WordWrap
                    Icon {
                        SlotsLayout.position: SlotsLayout.Leading
                        width: units.gu(3)
                        height: width
                        name: "dialog-warning-symbolic"
                        color: theme.palette.normal.activity
                    }
                }
            }

            ButtonRow {
                visible: tailscale.state === "NeedsLogin" || tailscale.state === "NoState"
                objectName: "tailscaleLogIn"
                text: i18n.tr("Log In…")
                color: theme.palette.normal.positive
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleLoginPage.qml"),
                                                         { tailscale: tailscale })
            }

            SettingsListItems.StandardProgression {
                objectName: "tailscaleAccount"
                visible: page.loggedIn || tailscale.profiles.length > 0
                text: page.prefs.displayName || page.prefs.loginName || i18n.tr("Accounts")
                layout.subtitle.text: tailscale.info.tailnet || page.prefs.controlURL || ""
                Icon {
                    SlotsLayout.position: SlotsLayout.Leading
                    width: units.gu(3)
                    height: width
                    name: "contact"
                }
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleAccountsPage.qml"),
                                                         { tailscale: tailscale })
            }

            SettingsItemTitle {
                visible: page.loggedIn
                text: i18n.tr("Network")
            }

            SettingsListItems.SingleValueProgression {
                objectName: "tailscaleExitNode"
                visible: page.loggedIn
                text: i18n.tr("Exit node")
                value: page.exitNodeText()
                layout.subtitle.text: page.prefs.advertiseExitNode ? i18n.tr("This device runs as an exit node") : ""
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleExitNodePage.qml"),
                                                         { tailscale: tailscale })
            }

            SettingsListItems.Standard {
                objectName: "tailscaleAcceptRoutes"
                visible: page.loggedIn
                text: i18n.tr("Use Tailscale subnets")
                layout.subtitle.text: {
                    var routes = tailscale.info.offeredRoutes || [];
                    if (routes.length === 0)
                        return i18n.tr("Route traffic according to your network's rules.");
                    var names = [];
                    for (var i = 0; i < routes.length && i < 4; i++)
                        names.push(routes[i].route);
                    return i18n.tr("Subnets in your tailnet: %1").arg(names.join(", ") + (routes.length > 4 ? ", …" : ""));
                }
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: routesSwitch
                    objectName: "tailscaleAcceptRoutesSwitch"
                    enabled: !tailscale.busy
                    checked: page.prefs.routeAll === true
                    onTriggered: tailscale.set("accept-routes", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { routesSwitch.checked = page.prefs.routeAll === true }
                    }
                }
            }

            SettingsListItems.StandardProgression {
                objectName: "tailscaleSubnets"
                visible: page.loggedIn
                text: i18n.tr("Subnet routing")
                layout.subtitle.text: page.prefs.advertiseRoutes && page.prefs.advertiseRoutes.length > 0
                                      ? i18n.tr("Advertising %1").arg(page.prefs.advertiseRoutes.join(", "))
                                      : i18n.tr("Subnets of the tailnet, and advertising routes from this device")
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleSubnetsPage.qml"),
                                                         { tailscale: tailscale })
            }

            SettingsListItems.StandardProgression {
                objectName: "tailscaleDns"
                visible: page.loggedIn
                text: i18n.tr("DNS settings")
                layout.subtitle.text: page.prefs.corpDNS ? i18n.tr("Using Tailscale DNS") : i18n.tr("Not using Tailscale DNS")
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleDnsPage.qml"),
                                                         { tailscale: tailscale })
            }

            SettingsItemTitle {
                visible: page.loggedIn && page.self.name !== undefined
                text: i18n.tr("This device")
            }

            SettingsListItems.SingleValue {
                objectName: "tailscaleDeviceName"
                visible: page.loggedIn && page.self.name !== undefined
                text: i18n.tr("Device name")
                value: page.prefs.hostname || page.self.hostName || ""
                layout.subtitle.text: page.self.dnsName || ""
                onClicked: PopupUtils.open(hostnameDialog)
                Icon {
                    SlotsLayout.position: SlotsLayout.Trailing
                    width: units.gu(2)
                    height: width
                    name: "edit"
                }
            }

            CopyRow {
                objectName: "tailscaleIPv4"
                text: i18n.tr("Tailscale IPv4 address")
                value: page.loggedIn ? (page.self.ipv4 || "") : ""
            }

            CopyRow {
                objectName: "tailscaleIPv6"
                text: i18n.tr("Tailscale IPv6 address")
                value: page.loggedIn ? (page.self.ipv6 || "") : ""
            }

            SettingsItemTitle {
                visible: page.running
                text: i18n.tr("Devices")
            }

            TextField {
                id: searchField
                objectName: "tailscaleSearch"
                visible: page.running && tailscale.peers.length > 0
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                placeholderText: i18n.tr("Search…")
                inputMethodHints: Qt.ImhNoPredictiveText
                primaryItem: Icon {
                    height: units.gu(2)
                    width: height
                    name: "find"
                }
                onTextChanged: page.search = text
            }

            Item {
                width: 1
                height: units.gu(1)
                visible: searchField.visible
            }

            Repeater {
                id: peerList
                model: page.running ? page.shownPeers() : []
                delegate: Column {
                    width: column.width
                    readonly property var peer: modelData
                    readonly property string group: peer.mine ? i18n.tr("My devices") : (peer.user || i18n.tr("Other users"))
                    readonly property var before: index > 0 ? peerList.model[index - 1] : null

                    Item {
                        id: groupHeader
                        readonly property string group: parent.group
                        visible: !parent.before || (parent.before.mine ? i18n.tr("My devices") : (parent.before.user || i18n.tr("Other users"))) !== group
                        width: parent.width
                        height: visible ? units.gu(4) : 0
                        Label {
                            anchors { left: parent.left; leftMargin: units.gu(2); bottom: parent.bottom; bottomMargin: units.gu(0.5) }
                            text: groupHeader.group
                            textSize: Label.Small
                            font.weight: Font.Medium
                            color: theme.palette.normal.backgroundSecondaryText
                        }
                    }

                    SettingsListItems.StandardProgression {
                        objectName: "tailscalePeer_" + index
                        text: peer.name
                        layout.subtitle.text: [peer.ipv4, T.osName(peer.os), T.presence(peer)]
                                              .filter(function(s) { return s; }).join(" · ")
                        layout.subtitle.maximumLineCount: 2
                        layout.subtitle.wrapMode: Text.WordWrap
                        Rectangle {
                            SlotsLayout.position: SlotsLayout.Leading
                            width: units.gu(1.2)
                            height: width
                            radius: width / 2
                            color: peer.online ? theme.palette.normal.positive : theme.palette.normal.base
                        }
                        Label {
                            visible: peer.exitNodeOption
                            text: peer.exitNode ? i18n.tr("Exit node in use") : i18n.tr("Exit node")
                            textSize: Label.Small
                            color: peer.exitNode ? theme.palette.normal.positive : theme.palette.normal.backgroundSecondaryText
                        }
                        onClicked: page.openPeer(peer)
                    }
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.running && peerList.count === 0
                text: page.search !== "" ? i18n.tr("No devices named %1.").arg(page.search) : i18n.tr("No other devices in this tailnet.")
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            SettingsItemTitle {
                visible: page.loggedIn
                text: i18n.tr("Settings")
            }

            SettingsListItems.Standard {
                objectName: "tailscaleIncoming"
                visible: page.loggedIn
                text: i18n.tr("Allow incoming connections")
                layout.subtitle.text: i18n.tr("When off, other devices cannot connect to this one (shields up).")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: incomingSwitch
                    enabled: !tailscale.busy
                    checked: page.prefs.shieldsUp === false
                    onTriggered: tailscale.set("shields-up", !checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { incomingSwitch.checked = page.prefs.shieldsUp === false }
                    }
                }
            }

            SettingsListItems.Standard {
                objectName: "tailscaleSsh"
                visible: page.loggedIn
                text: i18n.tr("Tailscale SSH")
                layout.subtitle.text: i18n.tr("Run an SSH server for the tailnet, as its access rules allow.")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: sshSwitch
                    enabled: !tailscale.busy
                    checked: page.prefs.runSSH === true
                    onTriggered: tailscale.set("ssh", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { sshSwitch.checked = page.prefs.runSSH === true }
                    }
                }
            }

            SettingsListItems.Standard {
                objectName: "tailscaleWebClient"
                visible: page.loggedIn
                text: i18n.tr("Web interface")
                layout.subtitle.text: i18n.tr("Manage this device from the tailnet in a browser, on port 5252.")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: webSwitch
                    enabled: !tailscale.busy
                    checked: page.prefs.runWebClient === true
                    onTriggered: tailscale.set("webclient", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { webSwitch.checked = page.prefs.runWebClient === true }
                    }
                }
            }

            SettingsListItems.Standard {
                objectName: "tailscaleTaildrop"
                visible: page.loggedIn
                text: i18n.tr("Receive files with Taildrop")
                layout.subtitle.text: i18n.tr("Files other devices send are saved in Downloads, with a notification.")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: taildropSwitch
                    enabled: !tailscale.busy
                    checked: tailscale.taildropReceive
                    onTriggered: tailscale.setTaildropReceive(checked)
                    Connections {
                        target: tailscale
                        function onTaildropReceiveChanged() { taildropSwitch.checked = tailscale.taildropReceive }
                    }
                }
            }

            SettingsListItems.Standard {
                objectName: "tailscaleUpdates"
                visible: page.loggedIn
                text: i18n.tr("Updates")
                layout.subtitle.text: tailscale.snap ? i18n.tr("Tailscale is a snap: the Snap Store keeps it up to date.")
                                                     : i18n.tr("Update Tailscale automatically")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: updateSwitch
                    visible: !tailscale.snap
                    enabled: !tailscale.busy
                    checked: page.prefs.autoUpdateApply === true
                    onTriggered: tailscale.set("auto-update", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { updateSwitch.checked = page.prefs.autoUpdateApply === true }
                    }
                }
            }

            SettingsListItems.StandardProgression {
                objectName: "tailscaleAbout"
                text: i18n.tr("About and diagnostics")
                layout.subtitle.text: tailscale.info.version ? i18n.tr("Version %1").arg(tailscale.info.version) : ""
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleAboutPage.qml"),
                                                         { tailscale: tailscale })
            }
        }
    }

    Component {
        id: hostnameDialog
        Dialog {
            id: dialog
            title: i18n.tr("Device name")
            text: i18n.tr("The name other devices of the tailnet see. Leave it empty to use the system's.")
            TextField {
                id: nameField
                text: page.prefs.hostname || ""
                placeholderText: page.self.hostName || ""
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            Button {
                text: i18n.tr("Save")
                color: theme.palette.normal.positive
                onClicked: {
                    tailscale.set("hostname", nameField.text);
                    PopupUtils.close(dialog);
                }
            }
            Button {
                text: i18n.tr("Cancel")
                onClicked: PopupUtils.close(dialog)
            }
        }
    }
}
