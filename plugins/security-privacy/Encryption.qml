/*
 * Copyright (C) 2013-2016 Canonical Ltd
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors:
 * Sebastien Bacher <sebastien.bacher@canonical.com>
 *
 */

import QtQuick 2.4
import QtQuick.Layouts 1.12
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components 1.3
import Lomiri.Connectivity 1.0
import Lomiri.Components.ListItems 1.3 as ListItems
import Lomiri.Components.Popups 1.3
import Lomiri.SystemSettings.SecurityPrivacy 1.0

ItemPage {
    id: locationPage
    title: i18n.tr("Encryption")
    flickable: scrollWidget

    LomiriSecurityPrivacyPanel {
        id: securityPrivacy
    }

    Component {
        id: pinDialog
        Dialog {
            id: dialogue
            title: i18n.tr("Encryption")
            text: working ? i18n.tr("Encrypting device, please don't close this window.") :
                            i18n.tr("Please enter your PIN or password to continue")

            property bool working : false

            Connections {
                target: securityPrivacy
                function onEncryptionErrorOccurred() {
                    dialogue.working = false;
                    encryptionSwitch.checked = false
                    PopupUtils.close(dialogue)
                }
            }

            TextField {
                id: password
                placeholderText: i18n.tr("Enter:")
                echoMode: TextInput.Password
                focus: true
                visible: !working
            }
            Button {
                text: "OK"
                enabled: !working
                color: theme.palette.normal.positive
                onClicked: {
                    if (!securityPrivacy.verifyUserPassword(password.text)) {
                        return;
                    }

                    working = true;
                    securityPrivacy.startEncryption(password.text);
                }
            }
            Button {
                text: "Cancel"
                enabled: !working
                onClicked: {
                    encryptionSwitch.checked = false
                    PopupUtils.close(dialogue)
                }
            }

            ActivityIndicator {
                id: activity
                visible: working
                running: working
            }
        }
    }

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: (contentHeight > locationPage.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        /* Set the direction to workaround https://bugreports.qt-project.org/browse/QTBUG-31905
           otherwise the UI might end up in a situation where scrolling doesn't work */
        flickableDirection: Flickable.VerticalFlick

        ColumnLayout {
            anchors.left: parent.left
            anchors.right: parent.right

            Icon {
                width: parent.width / 3
                height: width
                Layout.alignment: Qt.AlignCenter
                name: "preferences-system-privacy-symbolic"
            }

            SettingsItemTitle {
                text: i18n.tr("About encryption on your device:")
            }

            ListItems.Caption {
                text: i18n.tr(
                        "Encryption protects against access to phone data when the phone is connected to a PC or other device.")
                visible: securityPrivacy.supportsFileSystemEncryption()
                Layout.preferredWidth: parent.width
            }

            ListItems.Caption {
                text: i18n.tr(
                        "This device generation doesn't support encryption and container technologies with user data access at the same time. " +
                        "Beware that this will break technologies like Waydroid and Docker in certain ways.")
                visible: securityPrivacy.usesV1EncryptionPolicies()
                Layout.preferredWidth: parent.width
            }

            SettingsItemTitle {
                text: i18n.tr("Enable encryption:")
            }

            Switch {
                id: encryptionSwitch
                checked: securityPrivacy.encryptionIsSetUp()
                enabled: !securityPrivacy.encryptionIsSetUp()
                Layout.alignment: Qt.AlignCenter

                onTriggered: {
                    if (checked)
                        PopupUtils.open(pinDialog)
                }
            }
        }
    }
}
