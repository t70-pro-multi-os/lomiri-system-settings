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

/* Tailscale's accounts (profiles), as the apps' account switcher: switch to
 * one, add another (also on a custom coordination server such as Headscale,
 * or with an auth key), rename, reauthenticate, log out, remove. */
ItemPage {
    id: page
    objectName: "tailscaleAccountsPage"
    title: i18n.tr("Accounts")
    flickable: flick

    property Tailscale tailscale

    function profileName(p) {
        return p.nickname || p.account || p.tailnet || p.id;
    }

    Connections {
        target: tailscale
        function onDone(what, ok) {
            if (ok && (what === "logout" || what === "remove" || what === "switch"))
                tailscale.refresh();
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

            Repeater {
                model: tailscale.profiles
                delegate: SettingsListItems.Standard {
                    objectName: "tailscaleProfile_" + index
                    text: page.profileName(modelData)
                    layout.subtitle.text: modelData.selected && tailscale.prefs.controlURL
                                          ? i18n.tr("%1 · server %2").arg(modelData.tailnet).arg(tailscale.prefs.controlURL)
                                          : modelData.tailnet
                    layout.subtitle.maximumLineCount: 2
                    layout.subtitle.wrapMode: Text.WordWrap
                    Icon {
                        SlotsLayout.position: SlotsLayout.Trailing
                        visible: modelData.selected
                        width: units.gu(2.5)
                        height: width
                        name: "tick"
                        color: theme.palette.normal.positive
                    }
                    onClicked: PopupUtils.open(profileDialog, page, { profile: modelData })
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: tailscale.profiles.length === 0
                text: i18n.tr("No accounts on this device.")
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(2) + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            ActivityIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: tailscale.busy
                visible: running
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: tailscale.error === "operator" ? i18n.tr("Could not get permission to control Tailscale.")
                      : tailscale.error === "daemon" ? i18n.tr("The Tailscale service is not running.")
                      : tailscale.error
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
            }

            ButtonRow {
                objectName: "tailscaleAddAccount"
                text: i18n.tr("Add Another Account…")
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleLoginPage.qml"),
                                                         { tailscale: tailscale })
            }

            ButtonRow {
                visible: tailscale.state === "Running" || tailscale.state === "Stopped" || tailscale.state === "NeedsLogin"
                objectName: "tailscaleReauthenticate"
                text: i18n.tr("Reauthenticate")
                enabled: !tailscale.busy
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("TailscaleLoginPage.qml"),
                                                         { tailscale: tailscale, reauthenticate: true })
            }

            ButtonRow {
                visible: tailscale.state === "Running" || tailscale.state === "Stopped"
                objectName: "tailscaleLogOut"
                text: i18n.tr("Log Out")
                color: theme.palette.normal.negative
                enabled: !tailscale.busy
                onClicked: PopupUtils.open(logoutDialog)
            }
        }
    }

    Component {
        id: profileDialog
        Dialog {
            id: dialog
            property var profile
            title: page.profileName(profile)
            text: profile.selected ? i18n.tr("The account in use.") : profile.tailnet

            Button {
                visible: !dialog.profile.selected
                text: i18n.tr("Switch to This Account")
                color: theme.palette.normal.positive
                onClicked: {
                    tailscale.switchProfile(dialog.profile.id);
                    PopupUtils.close(dialog);
                }
            }
            Label {
                visible: dialog.profile.selected
                text: i18n.tr("Nickname")
            }
            TextField {
                id: nickField
                visible: dialog.profile.selected
                text: dialog.profile.nickname
                placeholderText: dialog.profile.account
            }
            Button {
                visible: dialog.profile.selected
                text: i18n.tr("Rename")
                onClicked: {
                    tailscale.set("nickname", nickField.text);
                    PopupUtils.close(dialog);
                }
            }
            Button {
                visible: !dialog.profile.selected
                text: i18n.tr("Remove from This Device")
                color: theme.palette.normal.negative
                onClicked: {
                    tailscale.removeProfile(dialog.profile.id);
                    PopupUtils.close(dialog);
                }
            }
            Button {
                text: i18n.tr("Cancel")
                onClicked: PopupUtils.close(dialog)
            }
        }
    }

    Component {
        id: logoutDialog
        Dialog {
            id: dialog
            title: i18n.tr("Log out of Tailscale?")
            text: i18n.tr("This device disconnects, and its key expires. Logging in again makes it a new device of the tailnet.")
            Button {
                text: i18n.tr("Log Out")
                color: theme.palette.normal.negative
                onClicked: {
                    tailscale.logout();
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
