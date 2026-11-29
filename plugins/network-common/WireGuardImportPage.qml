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

/* The WireGuard configuration files (wg-quick .conf) in Downloads, Documents
 * and the home folder; tapping one saves it as a VPN, as
 * `nmcli connection import type wireguard`. */
ItemPage {
    id: page
    objectName: "wireGuardImportPage"
    title: i18n.tr("Import WireGuard configuration")
    flickable: list

    property var files: editor.configFiles()

    WireGuardEditor {
        id: editor
        onImported: function(ok, error, uuid) {
            if (ok)
                pageStack.removePages(page);
        }
    }

    Column {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        spacing: units.gu(1)
        topPadding: units.gu(2)
        bottomPadding: units.gu(1)

        Label {
            anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
            text: page.files.length > 0
                  ? i18n.tr("Choose the configuration file your VPN provider or server gave you.")
                  : i18n.tr("No WireGuard configuration files (.conf) in Downloads or Documents. Download the file your VPN provider or server gave you, or add the VPN by hand.")
            wrapMode: Text.WordWrap
        }
        Label {
            anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
            visible: text !== ""
            text: editor.error === "" ? "" : editor.error === "file"
                  ? i18n.tr("Could not read the file.") : i18n.tr("Could not import: %1").arg(editor.error)
            color: theme.palette.normal.negative
            wrapMode: Text.WordWrap
        }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        model: page.files
        delegate: SettingsListItems.StandardProgression {
            objectName: "wgFile_" + index
            text: modelData.replace(/^.*\//, "")
            layout.subtitle.text: modelData.replace(/\/[^\/]*$/, "")
            enabled: !editor.busy
            onClicked: editor.importFile(modelData)
        }
    }
}
