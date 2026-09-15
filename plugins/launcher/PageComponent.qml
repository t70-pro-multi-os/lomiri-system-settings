/*
 * This file is part of system-settings
 *
 * Copyright (C) 2016 Canonical Ltd.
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

import GSettings 1.0
import QtQuick 2.12
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components 1.3
import Lomiri.Components.Popups 1.3
import Lomiri.Settings.Components 0.1 as LSC
import Lomiri.Settings.Menus 0.1 as Menus
import Lomiri.SystemSettings.Launcher 1.0

ItemPage {
    id: root
    objectName: "launcherPage"
    title: i18n.tr("Desktop & Launcher")
    flickable: flick

    /* Some settings are only displayed when a large display is available since desktop mode
    toggle isn't available on smaller screens like phones. */
    property bool largeScreenAvailable: {
        for (var i=0; i < LauncherPanelPlugin.screens; i++) {
            if (LauncherPanelPlugin.screenGeometry(i).width > units.gu(90)) {
                return true
            }
        }
        return false; // No large screens.
    }

    Loader {
        id: buttonActions
        asynchronous: false
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: parent.width
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: (contentHeight > root.height) ?
            Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            anchors {
                left: parent.left
                right: parent.right
            }
            spacing: units.gu(1)

            SettingsItemTitle {
                text: i18n.tr("On desktop mode:")
                objectName: "largeScreenLabel"
                visible: largeScreenAvailable
            }

            SettingsListItems.Standard {
                id: enableWorkspaces
                objectName: "enableWorkspaces"
                text: i18n.tr("Enable workspaces")
                layout.subtitle.text: i18n.tr("Support for multiple virtual workspaces")
                visible: largeScreenAvailable

                Switch {
                    id: enableWorkspacesSwitch
                    objectName: "enableWorkspacesSwitch"
                    checked: lomiriSettings.enableWorkspace
                    onTriggered: lomiriSettings.enableWorkspace = checked
                }
            }

            SettingsListItems.Standard {
                id: alwaysShowLauncher
                objectName: "alwaysShowLauncher"
                text: i18n.tr("Always show the launcher")
                layout.subtitle.text: i18n.tr("Videos and full-screen games may hide it temporarily.")
                visible: largeScreenAvailable

                Switch {
                    id: alwaysShowLauncherSwitch
                    objectName: "alwaysShowLauncherSwitch"
                    checked: !lomiriSettings.autohideLauncher
                    onTriggered: lomiriSettings.autohideLauncher = !checked
                }
            }

            Label {
                anchors {
                    left: parent.left
                    right: parent.right
                    margins: units.gu(2)
                }
                text: i18n.tr("Icon size:")
                height: units.gu(6)
                verticalAlignment: Text.AlignVCenter
            }

            ListItem {
                contentItem.clip: false

                Button {
                    id: widthResetButton
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: units.gu(2)
                    width: height
                    color: "transparent"

                    action: Action {
                        iconName: "reset"
                        onTriggered: {
                            lomiriSettings.schema.reset("launcherWidth")
                        }
                    }
                }

                Slider {
                    id: iconWidth
                    objectName: "iconWidth"
                    function formatValue(v) { return v.toFixed(2) }
                    minimumValue: 6
                    maximumValue: 12
                    value: lomiriSettings.launcherWidth
                    live: true

                    anchors {
                        verticalCenter: parent.verticalCenter
                        left: widthResetButton.right
                        right: parent.right
                        margins: units.gu(2)
                    }

                    property real serverValue: lomiriSettings.launcherWidth
                    LSC.ServerPropertySynchroniser {
                        userTarget: iconWidth
                        userProperty: "value"
                        serverTarget: iconWidth
                        serverProperty: "serverValue"
                        maximumWaitBufferInterval: 16

                        onSyncTriggered: (value) => lomiriSettings.launcherWidth = value
                    }
                }
            }

            Label {
                anchors {
                    left: parent.left
                    right: parent.right
                    margins: units.gu(2)
                }
                text: i18n.tr("Side stage width:")
                height: units.gu(6)
                verticalAlignment: Text.AlignVCenter
            }

            ListItem {

                Button {
                    id: sideStageWidthResetButton
                    objectName: "sideStageWidthResetButton"
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: units.gu(2)
                    width: height
                    color: "transparent"

                    action: Action {
                        iconName: "reset"
                        onTriggered: {
                            lomiriSettings.schema.reset("sideStageWidth")
                            sideStageWidth.value = lomiriSettings.sideStageWidth
                        }
                    }
                }

                Slider {
                    id: sideStageWidth
                    objectName: "sideStageWidth"
                    function formatValue(v) { return v.toFixed(2) }
                    minimumValue: 0.75
                    maximumValue: 2.25
                    value: lomiriSettings.sideStageWidth
                    live: true

                    anchors {
                        verticalCenter: parent.verticalCenter
                        left: sideStageWidthResetButton.right
                        right: parent.right
                        margins: units.gu(2)
                    }

                    property real serverValue: lomiriSettings.sideStageWidth
                    LSC.ServerPropertySynchroniser {
                        userTarget: sideStageWidth
                        userProperty: "value"
                        serverTarget: sideStageWidth
                        serverProperty: "serverValue"
                        maximumWaitBufferInterval: 16

                        onSyncTriggered: lomiriSettings.sideStageWidth = value
                    }
                }
            }

            Label {
                anchors {
                    left: parent.left
                    right: parent.right
                    margins: units.gu(2)
                }
                text: i18n.tr("Indicator menu width:")
                height: units.gu(6)
                verticalAlignment: Text.AlignVCenter
            }

            ListItem {

                Button {
                    id: indicatorMenuWidthResetButton
                    objectName: "indicatorMenuWidthResetButton"
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: units.gu(2)
                    width: height
                    color: "transparent"

                    action: Action {
                        iconName: "reset"
                        onTriggered: {
                            lomiriSettings.schema.reset("indicatorMenuWidth")
                            indicatorMenuWidth.value = lomiriSettings.indicatorMenuWidth
                        }
                    }
                }

                Slider {
                    id: indicatorMenuWidth
                    objectName: "indicatorMenuWidth"
                    function formatValue(v) { return v.toFixed(2) }
                    minimumValue: 0.75
                    maximumValue: 2.25
                    value: lomiriSettings.indicatorMenuWidth
                    live: true

                    anchors {
                        verticalCenter: parent.verticalCenter
                        left: indicatorMenuWidthResetButton.right
                        right: parent.right
                        margins: units.gu(2)
                    }

                    property real serverValue: lomiriSettings.indicatorMenuWidth
                    LSC.ServerPropertySynchroniser {
                        userTarget: indicatorMenuWidth
                        userProperty: "value"
                        serverTarget: indicatorMenuWidth
                        serverProperty: "serverValue"
                        maximumWaitBufferInterval: 16

                        onSyncTriggered: lomiriSettings.indicatorMenuWidth = value
                    }
                }
            }

            Button {
                id: resetLauncherHomeButton
                objectName: "resetLauncher"
                text: i18n.tr("Reset Launcher")
                color: theme.palette.normal.negative

                anchors {
                    left: parent.left
                    right: parent.right
                    margins: units.gu(2)
                }

                onClicked: {
                    buttonActions.source = "../reset/ResetLauncherHome.qml";
                    PopupUtils.open(buttonActions.item);
                }
            }
        }
    }

    GSettings {
        id: lomiriSettings
        objectName: "lomiriSettings"
        schema.id: "com.lomiri.Shell"
    }

    GSettings {
        id: unitySettings
        schema.id: "com.lomiri.Shell.Launcher"
    }
}
