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

/* Logging in to Tailscale, as the apps: a new account, on Tailscale's
 * server or an alternate one (a self-hosted Headscale), in the browser or
 * with an auth key; or the current account again (reauthenticate). The
 * login page opens in the browser, and is shown to copy. */
ItemPage {
    id: page
    objectName: "tailscaleLoginPage"
    title: reauthenticate ? i18n.tr("Reauthenticate") : i18n.tr("Add Account")
    flickable: flick

    property Tailscale tailscale
    property bool reauthenticate: false
    property bool started: false
    property string openedUrl: ""

    Connections {
        target: tailscale
        function onLoginUrlChanged() {
            // Open the page once, as the apps do; it stays here to copy.
            if (tailscale.loginUrl !== "" && tailscale.loginUrl !== page.openedUrl) {
                page.openedUrl = tailscale.loginUrl;
                Qt.openUrlExternally(tailscale.loginUrl);
            }
        }
        function onDone(what, ok) {
            if (what === "login" && page.started) {
                page.started = false;
                if (ok)
                    pageStack.removePages(page);
            }
        }
    }

    Component.onCompleted: {
        if (reauthenticate) {
            started = true;
            tailscale.reauthenticate();
        }
    }

    Component.onDestruction: {
        if (started)
            tailscale.cancelLogin();
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            width: flick.width

            Column {
                visible: !page.reauthenticate
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                spacing: units.gu(1)
                topPadding: units.gu(2)
                bottomPadding: units.gu(1)

                Label {
                    width: parent.width
                    text: i18n.tr("Log in to join your tailnet and connect your devices.")
                    wrapMode: Text.WordWrap
                }

                Label { text: i18n.tr("Server") }
                TextField {
                    id: serverField
                    objectName: "tailscaleServer"
                    width: parent.width
                    placeholderText: "https://controlplane.tailscale.com"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhUrlCharactersOnly
                }
                Label {
                    width: parent.width
                    text: i18n.tr("Leave it empty for Tailscale's own server, or enter the URL of an alternate server, such as a self-hosted Headscale server.")
                    textSize: Label.Small
                    wrapMode: Text.WordWrap
                }

                Label { text: i18n.tr("Auth key (optional)") }
                TextField {
                    id: authKeyField
                    objectName: "tailscaleAuthKey"
                    width: parent.width
                    echoMode: TextInput.Password
                    placeholderText: "tskey-auth-…"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                }
                Label {
                    width: parent.width
                    text: i18n.tr("With an auth key from the admin console, this device joins without logging in in the browser.")
                    textSize: Label.Small
                    wrapMode: Text.WordWrap
                }

                Label { text: i18n.tr("Nickname (optional)") }
                TextField {
                    id: nicknameField
                    objectName: "tailscaleNickname"
                    width: parent.width
                    placeholderText: i18n.tr("Work")
                }
            }

            SettingsListItems.Standard {
                visible: !page.reauthenticate
                text: i18n.tr("Use Tailscale subnets")
                layout.subtitle.text: i18n.tr("Reach the subnets other devices of the tailnet advertise.")
                layout.subtitle.maximumLineCount: 2
                layout.subtitle.wrapMode: Text.WordWrap
                Switch {
                    id: acceptRoutes
                    objectName: "tailscaleLoginAcceptRoutes"
                    checked: true
                }
            }

            ButtonRow {
                visible: !page.reauthenticate && !page.started
                objectName: "tailscaleLoginButton"
                text: i18n.tr("Log In")
                color: theme.palette.normal.positive
                enabled: !tailscale.busy
                onClicked: {
                    page.started = true;
                    tailscale.login(serverField.text, authKeyField.text, nicknameField.text, acceptRoutes.checked);
                }
            }

            Column {
                visible: page.started
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                spacing: units.gu(1)
                topPadding: units.gu(2)

                Row {
                    spacing: units.gu(1)
                    ActivityIndicator {
                        running: page.started
                    }
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: tailscale.loginUrl !== "" ? i18n.tr("Waiting for the login in the browser…")
                                                        : i18n.tr("Logging in…")
                    }
                }
            }

            ButtonRow {
                visible: page.started && tailscale.loginUrl !== ""
                objectName: "tailscaleOpenLogin"
                text: i18n.tr("Open the Login Page")
                onClicked: Qt.openUrlExternally(tailscale.loginUrl)
            }

            CopyRow {
                objectName: "tailscaleLoginUrl"
                text: i18n.tr("Login page")
                value: page.started ? tailscale.loginUrl : ""
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.started && tailscale.loginUrl !== ""
                text: i18n.tr("You can also open this address on another device, such as a computer, to log in.")
                textSize: Label.Small
                wrapMode: Text.WordWrap
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== "" && !page.started
                text: tailscale.error === "operator" ? i18n.tr("Could not get permission to control Tailscale.")
                      : tailscale.error === "daemon" ? i18n.tr("The Tailscale service is not running.")
                      : tailscale.error
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            ButtonRow {
                visible: page.started
                objectName: "tailscaleCancelLogin"
                text: i18n.tr("Cancel")
                onClicked: {
                    page.started = false;
                    tailscale.cancelLogin();
                    if (page.reauthenticate)
                        pageStack.removePages(page);
                }
            }
        }
    }
}
