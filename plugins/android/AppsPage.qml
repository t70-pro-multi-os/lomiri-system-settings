/*
 * Settings > Android > App data: clear one Android app's data.
 *
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 */

import QtQuick 2.12
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import Lomiri.Components.Popups 1.3

ItemPage {
    id: page
    objectName: "androidAppsPage"
    title: i18n.tr("App data")
    flickable: list

    property var backend

    Component.onCompleted: backend.loadApps()

    ListItem.Caption {
        id: hint
        anchors { left: parent.left; right: parent.right; top: parent.top }
        text: backend.running
              ? i18n.tr("Clearing an app's data signs it out and removes its files and settings, as on Android.")
              : i18n.tr("Start Android to see its apps.")
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: hint.bottom; bottom: parent.bottom }
        clip: true
        model: backend.apps
        delegate: SettingsListItems.Standard {
            text: modelData.name
            layout.subtitle.text: modelData.packageName
            Button {
                text: i18n.tr("Clear data")
                enabled: !backend.busy
                onClicked: PopupUtils.open(confirm, page, { appName: modelData.name, packageName: modelData.packageName })
            }
        }
    }

    Component {
        id: confirm
        Dialog {
            id: dlg
            property string appName
            property string packageName
            title: i18n.tr("Clear the data of %1?").arg(appName)
            text: i18n.tr("Its files, settings and accounts are removed. This cannot be undone.")
            Button {
                text: i18n.tr("Clear data")
                color: theme.palette.normal.negative
                onClicked: { PopupUtils.close(dlg); backend.clearAppData(dlg.packageName); }
            }
            Button {
                text: i18n.tr("Cancel")
                onClicked: PopupUtils.close(dlg)
            }
        }
    }
}
