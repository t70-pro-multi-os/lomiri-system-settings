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

/* The exit node, as the apps' picker: none, the best available, the
 * tailnet's exit nodes, Mullvad's by country and city; LAN access while
 * using one; and running this device as one. */
ItemPage {
    id: page
    objectName: "tailscaleExitNodePage"
    title: country === "" ? i18n.tr("Exit node") : country
    flickable: flick

    property Tailscale tailscale
    // Mullvad's nodes of one country, when set.
    property string country: ""

    readonly property var prefs: tailscale.prefs

    function inUse(peer) {
        return !prefs.autoExitNode && (peer.exitNode || (!!prefs.exitNodeID && peer.id === prefs.exitNodeID));
    }

    function anyInUse() {
        return !!prefs.autoExitNode || !!prefs.exitNodeID || !!prefs.exitNodeIP;
    }

    function nodes(mullvad) {
        var list = [];
        for (var i = 0; i < tailscale.peers.length; i++) {
            var p = tailscale.peers[i];
            if (p.exitNodeOption && p.mullvad === mullvad && (country === "" || p.location.country === country))
                list.push(p);
        }
        return list;
    }

    // Mullvad's countries: [{country, countryCode, cities, inUse}].
    function countries() {
        var by = {};
        var list = [];
        var all = nodes(true);
        for (var i = 0; i < all.length; i++) {
            var p = all[i];
            var c = by[p.location.country];
            if (!c) {
                c = by[p.location.country] = { country: p.location.country, countryCode: p.location.countryCode,
                                               cities: {}, count: 0, inUse: false };
                list.push(c);
            }
            c.cities[p.location.city] = true;
            c.inUse = c.inUse || page.inUse(p);
        }
        list.sort(function(a, b) { return a.country.localeCompare(b.country); });
        return list;
    }

    // In a country: the best node of each city (the lowest priority value
    // is preferred, as the apps pick).
    function cityNodes() {
        var best = {};
        var all = nodes(true);
        for (var i = 0; i < all.length; i++) {
            var p = all[i];
            var b = best[p.location.city];
            if (!b || (p.online && !b.online) || (p.online === b.online && p.location.priority > b.location.priority))
                best[p.location.city] = p;
        }
        var list = [];
        for (var city in best)
            list.push(best[city]);
        list.sort(function(a, b) { return a.location.city.localeCompare(b.location.city); });
        return list;
    }

    function use(node) {
        tailscale.setExitNode(node);
    }

    Component.onCompleted: tailscale.suggestExitNode()

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            width: flick.width

            SettingsListItems.Standard {
                objectName: "exitNodeNone"
                visible: page.country === ""
                text: i18n.tr("None")
                enabled: !tailscale.busy
                Icon {
                    SlotsLayout.position: SlotsLayout.Trailing
                    visible: !page.anyInUse()
                    width: units.gu(2.5)
                    height: width
                    name: "tick"
                    color: theme.palette.normal.positive
                }
                onClicked: page.use("")
            }

            SettingsListItems.Standard {
                objectName: "exitNodeAuto"
                visible: page.country === ""
                text: i18n.tr("Best available")
                layout.subtitle.text: tailscale.suggestedExitNode !== ""
                                      ? i18n.tr("Now: %1").arg(tailscale.suggestedExitNode)
                                      : i18n.tr("Picks the best exit node, and changes it as the network changes.")
                layout.subtitle.maximumLineCount: 2
                layout.subtitle.wrapMode: Text.WordWrap
                enabled: !tailscale.busy
                Icon {
                    SlotsLayout.position: SlotsLayout.Trailing
                    visible: !!page.prefs.autoExitNode
                    width: units.gu(2.5)
                    height: width
                    name: "tick"
                    color: theme.palette.normal.positive
                }
                onClicked: page.use("auto:any")
            }

            SettingsItemTitle {
                visible: page.country === "" && tailnetNodes.count > 0
                text: i18n.tr("Exit nodes")
            }

            Repeater {
                id: tailnetNodes
                model: page.country === "" ? page.nodes(false) : []
                delegate: SettingsListItems.Standard {
                    objectName: "exitNode_" + index
                    text: modelData.name
                    layout.subtitle.text: [modelData.mine ? "" : modelData.user, T.presence(modelData)]
                                          .filter(function(s) { return s; }).join(" · ")
                    enabled: !tailscale.busy && (modelData.online || page.inUse(modelData))
                    Icon {
                        SlotsLayout.position: SlotsLayout.Trailing
                        visible: page.inUse(modelData)
                        width: units.gu(2.5)
                        height: width
                        name: "tick"
                        color: theme.palette.normal.positive
                    }
                    onClicked: page.use(modelData.ipv4 || modelData.ipv6)
                }
            }

            SettingsItemTitle {
                visible: page.country === "" && mullvad.count > 0
                text: i18n.tr("Mullvad exit nodes")
            }

            Repeater {
                id: mullvad
                model: page.country === "" ? page.countries() : []
                delegate: SettingsListItems.StandardProgression {
                    objectName: "exitNodeCountry_" + index
                    text: modelData.country
                    layout.subtitle.text: i18n.tr("%1 city", "%1 cities", Object.keys(modelData.cities).length)
                                              .arg(Object.keys(modelData.cities).length)
                    Icon {
                        SlotsLayout.position: SlotsLayout.Trailing
                        visible: modelData.inUse
                        width: units.gu(2.5)
                        height: width
                        name: "tick"
                        color: theme.palette.normal.positive
                    }
                    onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleExitNodePage.qml"),
                                                             { tailscale: tailscale, country: modelData.country })
                }
            }

            Repeater {
                model: page.country !== "" ? page.cityNodes() : []
                delegate: SettingsListItems.Standard {
                    objectName: "exitNodeCity_" + index
                    text: modelData.location.city
                    layout.subtitle.text: modelData.online ? "" : i18n.tr("Offline")
                    enabled: !tailscale.busy && modelData.online
                    Icon {
                        SlotsLayout.position: SlotsLayout.Trailing
                        visible: page.inUse(modelData)
                        width: units.gu(2.5)
                        height: width
                        name: "tick"
                        color: theme.palette.normal.positive
                    }
                    onClicked: page.use(modelData.ipv4 || modelData.ipv6)
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.country === "" && tailnetNodes.count === 0 && mullvad.count === 0
                text: i18n.tr("No device of this tailnet offers to be an exit node. Devices become exit nodes when they run as one and the tailnet admin approves them.")
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            SettingsItemTitle {
                visible: page.country === ""
                text: i18n.tr("Options")
            }

            SettingsListItems.Standard {
                objectName: "exitNodeLan"
                visible: page.country === ""
                text: i18n.tr("Allow LAN access")
                layout.subtitle.text: i18n.tr("Reach the local network directly while using an exit node.")
                layout.subtitle.maximumLineCount: 2
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: lanSwitch
                    enabled: !tailscale.busy
                    checked: page.prefs.exitNodeAllowLANAccess === true
                    onTriggered: tailscale.set("exit-node-allow-lan-access", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { lanSwitch.checked = page.prefs.exitNodeAllowLANAccess === true }
                    }
                }
            }

            SettingsListItems.Standard {
                objectName: "exitNodeRun"
                visible: page.country === ""
                text: i18n.tr("Run as exit node")
                layout.subtitle.text: page.prefs.advertiseExitNode
                                      ? i18n.tr("Other devices of the tailnet can route their internet traffic through this device. The tailnet admin may need to approve it.")
                                      : i18n.tr("Let other devices of the tailnet route their internet traffic through this device.")
                layout.subtitle.maximumLineCount: 4
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: runSwitch
                    enabled: !tailscale.busy
                    checked: page.prefs.advertiseExitNode === true
                    onTriggered: {
                        if (checked) {
                            checked = false;
                            PopupUtils.open(runDialog);
                        } else {
                            tailscale.set("advertise-exit-node", false);
                        }
                    }
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { runSwitch.checked = page.prefs.advertiseExitNode === true }
                    }
                }
            }
        }
    }

    Component {
        id: runDialog
        Dialog {
            id: dialog
            title: i18n.tr("Run as exit node?")
            text: i18n.tr("Running an exit node uses much more battery. On a metered data plan, the traffic of other devices counts against it.")
            Button {
                text: i18n.tr("Run as Exit Node")
                color: theme.palette.normal.positive
                onClicked: {
                    tailscale.set("advertise-exit-node", true);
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
