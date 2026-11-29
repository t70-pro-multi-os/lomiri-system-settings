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

/* Subnet routing, as the apps: using the subnets other devices advertise,
 * which ones the tailnet has (and whether one is a network this device is
 * on already), and running this device as a subnet router: its advertised
 * routes, added, edited and deleted. */
ItemPage {
    id: page
    objectName: "tailscaleSubnetsPage"
    title: i18n.tr("Subnet routing")
    flickable: flick

    property Tailscale tailscale
    readonly property var routes: tailscale.prefs.advertiseRoutes || []

    // An IPv4 or IPv6 route in CIDR form: the address and a prefix that
    // fits its family.
    function validRoute(text) {
        var m = text.trim().match(/^([0-9a-fA-F:.]+)\/(\d{1,3})$/);
        if (!m)
            return false;
        var prefix = parseInt(m[2], 10);
        if (m[1].indexOf(":") >= 0)
            return prefix <= 128 && /^[0-9a-fA-F:]+$/.test(m[1]) && m[1].split("::").length <= 2;
        var parts = m[1].split(".");
        if (parts.length !== 4 || prefix > 32)
            return false;
        for (var i = 0; i < 4; i++) {
            if (!/^\d{1,3}$/.test(parts[i]) || parseInt(parts[i], 10) > 255)
                return false;
        }
        return true;
    }

    function setRoutes(list) {
        tailscale.set("advertise-routes", list);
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
                objectName: "subnetsAccept"
                text: i18n.tr("Use Tailscale subnets")
                layout.subtitle.text: i18n.tr("Route traffic according to your network's rules. Some networks require this to reach IP addresses that do not run Tailscale.")
                layout.subtitle.maximumLineCount: 4
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: acceptSwitch
                    enabled: !tailscale.busy
                    checked: tailscale.prefs.routeAll === true
                    onTriggered: tailscale.set("accept-routes", checked)
                    Connections {
                        target: tailscale
                        function onPrefsChanged() { acceptSwitch.checked = tailscale.prefs.routeAll === true }
                    }
                }
            }

            SettingsItemTitle {
                visible: offered.count > 0
                text: i18n.tr("Subnets in your tailnet")
            }

            Repeater {
                id: offered
                model: tailscale.info.offeredRoutes || []
                delegate: SettingsListItems.Standard {
                    objectName: "offeredRoute_" + index
                    text: modelData.route
                    layout.subtitle.text: modelData.local
                        ? i18n.tr("Through %1. This device is on this network already; its traffic there goes through Tailscale while subnets are used.").arg(modelData.via.join(", "))
                        : i18n.tr("Through %1").arg(modelData.via.join(", "))
                    layout.subtitle.maximumLineCount: 4
                    layout.subtitle.wrapMode: Text.WordWrap
                    Icon {
                        SlotsLayout.position: SlotsLayout.Trailing
                        visible: modelData.local
                        width: units.gu(2.5)
                        height: width
                        name: "dialog-warning-symbolic"
                        color: theme.palette.normal.activity
                    }
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Run as subnet router")
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                text: i18n.tr("Advertise routes to devices that do not run Tailscale, to make them available in your tailnet. The tailnet admin may need to approve them.")
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            Repeater {
                model: page.routes
                delegate: SettingsListItems.Standard {
                    objectName: "advertisedRoute_" + index
                    text: modelData
                    enabled: !tailscale.busy
                    onClicked: PopupUtils.open(routeDialog, page, { index: index, route: modelData })
                    Icon {
                        SlotsLayout.position: SlotsLayout.Trailing
                        width: units.gu(2)
                        height: width
                        name: "edit"
                    }
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.routes.length === 0
                text: i18n.tr("No advertised routes")
                color: theme.palette.normal.backgroundSecondaryText
                height: visible ? implicitHeight + units.gu(1) + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            ButtonRow {
                objectName: "addRoute"
                text: i18n.tr("Add Route…")
                enabled: !tailscale.busy
                onClicked: PopupUtils.open(routeDialog, page, { index: -1, route: "" })
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: tailscale.error === "operator" ? i18n.tr("Could not get permission to control Tailscale.") : tailscale.error
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
            }
        }
    }

    Component {
        id: routeDialog
        Dialog {
            id: dialog
            property int index: -1
            property string route: ""
            title: index < 0 ? i18n.tr("Add route") : i18n.tr("Edit route")
            text: i18n.tr("Enter an IPv4 or IPv6 route in CIDR format, such as 192.168.1.0/24.")
            TextField {
                id: routeField
                text: dialog.route
                placeholderText: "192.168.1.0/24"
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }
            Label {
                visible: routeField.text !== "" && !page.validRoute(routeField.text)
                text: i18n.tr("Invalid route")
                color: theme.palette.normal.negative
            }
            Button {
                text: i18n.tr("Save")
                color: theme.palette.normal.positive
                enabled: page.validRoute(routeField.text)
                onClicked: {
                    var list = page.routes.slice();
                    if (dialog.index < 0)
                        list.push(routeField.text.trim());
                    else
                        list[dialog.index] = routeField.text.trim();
                    page.setRoutes(list);
                    PopupUtils.close(dialog);
                }
            }
            Button {
                visible: dialog.index >= 0
                text: i18n.tr("Delete Route")
                color: theme.palette.normal.negative
                onClicked: {
                    var list = page.routes.slice();
                    list.splice(dialog.index, 1);
                    page.setRoutes(list);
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
