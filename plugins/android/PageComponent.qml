/*
 * Settings > Android: Waydroid's state, display mode and system bars,
 * hardware it may use, apps, image updates and troubleshooting.
 *
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 */

import QtQuick 2.12
import QtQml 2.12
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import Lomiri.Components.Popups 1.3
import Lomiri.SystemSettings.Android 1.0
import GSettings 1.0

ItemPage {
    id: root
    objectName: "androidPage"
    title: i18n.tr("Android")
    flickable: scrollWidget

    WaydroidManager {
        id: backend
    }

    // Lomiri's own setting (com.lomiri.Shell.Android), only when the shell
    // that has it is installed.
    Instantiator {
        id: navBarSettings
        active: backend.navigationBarAvailable
        model: 1
        delegate: GSettings { schema.id: "com.lomiri.Shell.Android" }
    }

    function stateText() {
        if (backend.busy) {
            switch (backend.busyText) {
            case "starting": return i18n.tr("Starting…");
            case "stopping": return i18n.tr("Stopping…");
            case "switching": return i18n.tr("Switching display mode…");
            case "updating": return i18n.tr("Updating the Android system…");
            case "resetting": return i18n.tr("Resetting…");
            case "exporting": return i18n.tr("Saving the logs…");
            case "clearing": return i18n.tr("Clearing app data…");
            case "loading": return i18n.tr("Loading…");
            default: return i18n.tr("Applying…");
            }
        }
        if (backend.running)
            return i18n.tr("Running");
        return i18n.tr("Stopped");
    }

    function sizeText(bytes) {
        if (bytes <= 0)
            return "";
        return i18n.tr("%1 MB").arg(Math.round(bytes / 1048576));
    }

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentHeight: column.height + units.gu(2)
        boundsBehavior: (contentHeight > root.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            anchors { left: parent.left; right: parent.right }

            ListItem.Standard {
                visible: !backend.installed
                text: i18n.tr("Android (Waydroid) is not set up on this device.")
            }

            /* ---------- state ---------- */
            SettingsItemTitle { text: i18n.tr("Android") ; visible: backend.installed }

            SettingsListItems.SingleValue {
                objectName: "androidState"
                visible: backend.installed
                text: i18n.tr("State")
                value: stateText()
                ActivityIndicator { running: backend.busy; visible: running }
            }

            Item {
                visible: backend.installed
                anchors { left: parent.left; right: parent.right }
                height: buttons.height + units.gu(2)
                Row {
                    id: buttons
                    anchors.centerIn: parent
                    spacing: units.gu(1)
                    Button {
                        objectName: "androidStart"
                        text: i18n.tr("Start")
                        enabled: !backend.busy && !backend.running
                        onClicked: backend.startAndroid()
                    }
                    Button {
                        objectName: "androidStop"
                        text: i18n.tr("Stop")
                        enabled: !backend.busy && backend.running
                        onClicked: backend.stopAndroid()
                    }
                    Button {
                        objectName: "androidRestart"
                        text: i18n.tr("Restart")
                        color: backend.restartPending ? theme.palette.normal.positive : theme.palette.normal.base
                        enabled: !backend.busy
                        onClicked: backend.restartAndroid()
                    }
                }
            }

            ListItem.Caption {
                visible: backend.installed && backend.restartPending
                text: i18n.tr("Some changes take effect when Android restarts.")
            }

            Label {
                objectName: "androidError"
                visible: backend.lastError !== ""
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                wrapMode: Text.WordWrap
                text: i18n.tr("Could not complete: %1").arg(backend.lastError === "not authorized"
                                                            ? i18n.tr("not authorized") : backend.lastError)
                color: theme.palette.normal.negative
            }

            ListItem.Caption {
                visible: backend.lastMessage !== ""
                text: {
                    var m = backend.lastMessage;
                    if (m.indexOf("logs:") === 0)
                        return i18n.tr("Logs saved to %1").arg(m.substring(5));
                    if (m.indexOf("cleared:") === 0)
                        return i18n.tr("Cleared the data of %1").arg(m.substring(8));
                    if (m === "reset")
                        return i18n.tr("Android was reset. It sets itself up again on the next start.");
                    return m;
                }
            }

            /* ---------- display ---------- */
            SettingsItemTitle { text: i18n.tr("Display"); visible: backend.installed }

            ListItem.ItemSelector {
                objectName: "androidDisplayMode"
                visible: backend.installed
                text: i18n.tr("Show Android apps")
                expanded: true
                enabled: !backend.busy
                model: [i18n.tr("Each app in its own window"),
                        i18n.tr("Whole Android screen in one window")]
                selectedIndex: backend.multiWindow ? 0 : 1
                onDelegateClicked: {
                    var wantMulti = (index === 0);
                    if (wantMulti !== backend.multiWindow)
                        backend.setMultiWindow(wantMulti);
                }
            }

            ListItem.Caption {
                visible: backend.installed
                text: backend.multiWindow
                      ? i18n.tr("Each app gets a window of its own. Back, Home and Recents are in the bar under it; Android's notifications appear with Ubuntu's.")
                      : i18n.tr("Android's own status bar, notification shade and navigation bar, as on an Android tablet.")
            }

            SettingsListItems.Standard {
                objectName: "androidNavBar"
                visible: backend.installed && backend.multiWindow && backend.navigationBarAvailable
                text: i18n.tr("Navigation bar under app windows")
                Switch {
                    id: navBarSwitch
                    checked: navBarSettings.object ? navBarSettings.object.navigationBar : true
                    onClicked: if (navBarSettings.object) navBarSettings.object.navigationBar = checked
                }
            }

            ListItem.ItemSelector {
                objectName: "androidNavigationMode"
                visible: backend.installed && !backend.multiWindow
                text: i18n.tr("Navigation")
                enabled: !backend.busy
                model: [i18n.tr("3-button navigation"), i18n.tr("Gesture navigation")]
                selectedIndex: backend.navigationMode === "gestural" ? 1 : 0
                onDelegateClicked: backend.setNavigationMode(index === 1 ? "gestural" : "threebutton")
            }

            ListItem.ItemSelector {
                objectName: "androidDensity"
                visible: backend.installed
                text: i18n.tr("Display size")
                enabled: !backend.busy
                property var values: [0, 200, 240, 280, 320]
                model: [i18n.tr("Default"), i18n.tr("Smallest"), i18n.tr("Small"),
                        i18n.tr("Large"), i18n.tr("Largest")]
                selectedIndex: Math.max(0, values.indexOf(backend.density))
                onDelegateClicked: backend.setDensity(values[index])
            }

            /* ---------- hardware ---------- */
            SettingsItemTitle { text: i18n.tr("Hardware Android may use"); visible: backend.installed }

            SettingsListItems.Standard {
                objectName: "androidBluetooth"
                visible: backend.installed
                text: i18n.tr("Bluetooth")
                layout.subtitle.text: i18n.tr("Turning Bluetooth on in Android pauses Ubuntu's Bluetooth until it is turned off there.")
                Switch {
                    checked: backend.bluetoothAllowed
                    enabled: !backend.busy
                    onClicked: backend.setBluetoothAllowed(checked)
                }
            }

            SettingsListItems.Standard {
                objectName: "androidUsb"
                visible: backend.installed
                text: i18n.tr("USB devices")
                layout.subtitle.text: i18n.tr("Android apps may ask to use plugged-in USB devices.")
                Switch {
                    checked: backend.usbHost
                    enabled: !backend.busy
                    onClicked: backend.setUsbHost(checked)
                }
            }

            SettingsListItems.Standard {
                objectName: "androidLocation"
                visible: backend.installed
                text: i18n.tr("Location")
                layout.subtitle.text: i18n.tr("Android gets Ubuntu's location when an app asks for it.")
                Switch {
                    checked: backend.location
                    enabled: !backend.busy
                    onClicked: backend.setLocation(checked)
                }
            }

            SettingsListItems.Standard {
                objectName: "androidSharedFolders"
                visible: backend.installed
                text: i18n.tr("Shared folders")
                layout.subtitle.text: i18n.tr("Downloads, Documents, Pictures, Music, Videos and USB drives in Android's storage.")
                Switch {
                    checked: backend.sharedFolders
                    enabled: !backend.busy
                    onClicked: backend.setSharedFolders(checked)
                }
            }

            /* ---------- apps ---------- */
            SettingsItemTitle { text: i18n.tr("Apps"); visible: backend.installed }

            SettingsListItems.Standard {
                objectName: "androidLaunchers"
                visible: backend.installed
                text: i18n.tr("Android apps in the app drawer")
                Switch {
                    checked: backend.appLaunchers
                    enabled: !backend.busy
                    onClicked: backend.setAppLaunchers(checked)
                }
            }

            SettingsListItems.StandardProgression {
                objectName: "androidApps"
                visible: backend.installed
                text: i18n.tr("App data")
                onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("AppsPage.qml"),
                                                         { backend: backend })
            }

            SettingsListItems.StandardProgression {
                visible: backend.installed
                text: i18n.tr("Notifications")
                onClicked: Qt.openUrlExternally("settings:///system/notifications")
            }

            /* ---------- system image ---------- */
            SettingsItemTitle { text: i18n.tr("Android system"); visible: backend.installed }

            SettingsListItems.SingleValue {
                visible: backend.installed
                text: i18n.tr("System image")
                value: backend.systemVersion
            }

            SettingsListItems.SingleValue {
                visible: backend.installed
                text: i18n.tr("Vendor image")
                value: backend.vendorVersion
            }

            SettingsListItems.SingleValue {
                objectName: "androidUpdate"
                visible: backend.installed
                text: i18n.tr("Updates")
                value: {
                    switch (backend.updateState) {
                    case "checking": return i18n.tr("Checking…");
                    case "latest": return i18n.tr("Up to date");
                    case "available": return i18n.tr("Update available") + " " + sizeText(backend.updateSize);
                    case "failed": return i18n.tr("Could not check");
                    case "none": return i18n.tr("No update channel");
                    default: return "";
                    }
                }
            }

            Item {
                visible: backend.installed
                anchors { left: parent.left; right: parent.right }
                height: updateRow.height + units.gu(2)
                Row {
                    id: updateRow
                    anchors.centerIn: parent
                    spacing: units.gu(1)
                    Button {
                        text: i18n.tr("Check for updates")
                        enabled: !backend.busy && backend.updateState !== "checking"
                        onClicked: backend.checkUpdate()
                    }
                    Button {
                        objectName: "androidUpgrade"
                        text: i18n.tr("Update")
                        visible: backend.updateState === "available"
                        color: theme.palette.normal.positive
                        enabled: !backend.busy
                        onClicked: PopupUtils.open(upgradeDialog)
                    }
                }
            }

            /* ---------- troubleshooting ---------- */
            SettingsItemTitle { text: i18n.tr("Troubleshooting"); visible: backend.installed }

            SettingsListItems.Standard {
                visible: backend.installed
                text: i18n.tr("Save logs for a bug report")
                Button {
                    text: i18n.tr("Save")
                    enabled: !backend.busy
                    onClicked: backend.exportLogs()
                }
            }

            SettingsListItems.Standard {
                objectName: "androidReset"
                visible: backend.installed
                text: i18n.tr("Reset Android")
                Button {
                    text: i18n.tr("Reset…")
                    color: theme.palette.normal.negative
                    enabled: !backend.busy
                    onClicked: PopupUtils.open(resetDialog)
                }
            }
        }
    }

    Component {
        id: upgradeDialog
        Dialog {
            id: dlg
            title: i18n.tr("Update the Android system?")
            text: i18n.tr("Android stops, the new images (%1) are installed and Android starts again. Apps and their data stay.").arg(sizeText(backend.updateSize))
            Button {
                text: i18n.tr("Update")
                color: theme.palette.normal.positive
                onClicked: { PopupUtils.close(dlg); backend.upgrade(); }
            }
            Button {
                text: i18n.tr("Cancel")
                onClicked: PopupUtils.close(dlg)
            }
        }
    }

    Component {
        id: resetDialog
        Dialog {
            id: dlg
            title: i18n.tr("Reset Android?")
            text: i18n.tr("All Android apps, their data and accounts are erased, and Android starts as new. Your Ubuntu files, including the shared folders, are not touched. This cannot be undone.")
            Button {
                text: i18n.tr("Erase everything")
                color: theme.palette.normal.negative
                onClicked: { PopupUtils.close(dlg); backend.resetAndroid(); }
            }
            Button {
                text: i18n.tr("Cancel")
                onClicked: PopupUtils.close(dlg)
            }
        }
    }
}
