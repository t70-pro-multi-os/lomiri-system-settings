/*
 * This file is part of system-settings
 *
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

// Settings > Developer options, as on Android: in the list once the build
// number in System information is tapped seven times. Developer Mode (USB
// debugging, what System information's Developer mode page had), the
// recovery entry of the power dialog, and whether the system log keeps the
// kernel's messages.
import QtQuick 2.12
import GSettings 1.0
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components 1.3
import Lomiri.SystemSettings.Developer 1.0
import Lomiri.SystemSettings.SecurityPrivacy 1.0
import Lomiri.SystemSettings.StorageAbout 1.0
import Lomiri.SystemSettings.Usb 1.0

ItemPage {
    id: root
    objectName: "developerPage"
    title: i18n.tr("Developer options")
    flickable: scrollWidget

    DeveloperOptions {
        id: developer
        onChangeFailed: root.failure = i18n.tr("The setting could not be changed.")
    }

    LomiriSecurityPrivacyPanel {
        id: securityPrivacy
    }

    GSettings {
        id: lomiriSettings
        schema.id: "com.lomiri.Shell"
    }

    GSettings {
        id: settingsSettings
        schema.id: "com.lomiri.lomiri-system-settings"
    }

    property string failure: ""

    onActiveChanged: {
        if (active) {
            usbDebugging.checked = UsbConfig.adbEnabled;
            developer.refresh();
        }
    }

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: (contentHeight > root.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            anchors.left: parent.left
            anchors.right: parent.right

            SettingsListItems.Standard {
                objectName: "useDeveloperOptions"
                text: i18n.tr("Use developer options")
                Switch {
                    id: useSwitch
                    checked: true
                    onTriggered: {
                        if (checked)
                            return;
                        // As Android: off takes USB debugging away too, and
                        // the page out of the list until the build number is
                        // tapped again.
                        if (UsbConfig.adbEnabled)
                            UsbConfig.adbEnabled = false;
                        settingsSettings.developerOptionsEnabled = false;
                        pageStack.removePages(root);
                    }
                }
            }

            ListItem {
                objectName: "developerWarning"
                height: warningColumn.childrenRect.height + units.gu(2)

                Column {
                    id: warningColumn
                    anchors.fill: parent
                    anchors.topMargin: units.gu(1)
                    spacing: units.gu(1)
                    Icon {
                        width: parent.width / 6
                        height: width
                        name: "security-alert"
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    Label {
                        width: parent.width - units.gu(4)
                        anchors.horizontalCenter: parent.horizontalCenter
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: i18n.tr("These settings are for development. In Developer Mode, anyone can access, change or delete anything on this device by connecting it to another device.")
                    }
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Debugging:")
            }

            SettingsListItems.Standard {
                objectName: "usbDebugging"
                visible: UsbConfig.developerModeCapable
                enabled: securityPrivacy.securityType !== LomiriSecurityPrivacyPanel.Swipe
                text: i18n.tr("Developer Mode")
                layout.subtitle.text: i18n.tr("USB debugging (adb)")
                Switch {
                    id: usbDebugging
                    checked: UsbConfig.adbEnabled
                    onClicked: UsbConfig.adbEnabled = checked
                }
            }

            SettingsListItems.Standard {
                visible: UsbConfig.developerModeCapable
                         && securityPrivacy.securityType == LomiriSecurityPrivacyPanel.Swipe
                text: i18n.tr("You need a passcode or passphrase set to use Developer Mode.")
                layout.title.maximumLineCount: 3
                layout.title.wrapMode: Text.WordWrap
                highlightWhenPressed: false
            }

            SettingsListItems.SingleValueProgression {
                visible: UsbConfig.developerModeCapable
                         && securityPrivacy.securityType == LomiriSecurityPrivacyPanel.Swipe
                objectName: "lockSecurityItem"
                text: i18n.tr("Lock security")
                onClicked: pageStack.addPageToNextColumn(
                    root,
                    Qt.resolvedUrl("../security-privacy/LockSecurity.qml"),
                    {securityPrivacy: securityPrivacy}
                )
            }

            SettingsListItems.Standard {
                objectName: "rebootToRecovery"
                visible: SystemInfo.supportsRebootToRecovery
                text: i18n.tr("Show Restart to Recovery in the power dialog")
                layout.title.maximumLineCount: 2
                layout.title.wrapMode: Text.WordWrap
                Switch {
                    checked: lomiriSettings.enableRebootToRecovery === true
                    onClicked: lomiriSettings.enableRebootToRecovery = checked
                }
            }

            SettingsItemTitle {
                text: i18n.tr("System log:")
            }

            SettingsListItems.Standard {
                objectName: "kernelMessages"
                text: i18n.tr("Kernel messages in the system log")
                layout.subtitle.text: i18n.tr("The kernel's messages (dmesg) are kept with the others, for journalctl. The log grows faster.")
                layout.subtitle.maximumLineCount: 3
                layout.subtitle.wrapMode: Text.WordWrap
                ActivityIndicator {
                    running: developer.busy
                    visible: running
                }
                Switch {
                    id: kernelSwitch
                    enabled: !developer.busy
                    checked: developer.kernelMessagesInLog
                    onTriggered: {
                        root.failure = "";
                        developer.setKernelMessagesInLog(checked);
                    }
                    Connections {
                        target: developer
                        function onKernelMessagesInLogChanged() { kernelSwitch.checked = developer.kernelMessagesInLog }
                    }
                }
            }

            SettingsListItems.Standard {
                visible: root.failure !== ""
                text: root.failure
                layout.title.color: theme.palette.normal.negative
                highlightWhenPressed: false
            }
        }
    }
}
