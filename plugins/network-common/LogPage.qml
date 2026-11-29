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

/* A log to read, copy and save, as the WireGuard apps' log viewer: the
 * journal of a unit since boot, the lines naming one of matches. */
ItemPage {
    id: page
    objectName: "logPage"
    title: i18n.tr("Log")
    flickable: flick

    property alias unit: reader.unit
    property alias matches: reader.matches
    // The saved file's name, before its date.
    property string fileName: "log"
    property string savedPath: ""

    LogReader {
        id: reader
    }

    Component.onCompleted: reader.read()

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            width: flick.width

            Item {
                width: column.width
                height: units.gu(6)
                Row {
                    x: units.gu(2)
                    width: parent.width - units.gu(4)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: units.gu(1)
                    Button {
                        width: (parent.width - 2 * parent.spacing) / 3
                        text: i18n.tr("Refresh")
                        enabled: !reader.busy
                        onClicked: reader.read()
                    }
                    Button {
                        width: (parent.width - 2 * parent.spacing) / 3
                        text: i18n.tr("Copy")
                        enabled: reader.text !== ""
                        onClicked: Clipboard.push(reader.text)
                    }
                    Button {
                        width: (parent.width - 2 * parent.spacing) / 3
                        text: i18n.tr("Save")
                        enabled: reader.text !== ""
                        onClicked: page.savedPath = reader.save(page.fileName)
                    }
                }
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.savedPath !== ""
                text: i18n.tr("Saved to “%1”").arg(page.savedPath)
                wrapMode: Text.WrapAnywhere
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            ActivityIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: reader.busy
                visible: running
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                text: reader.text !== "" ? reader.text : (reader.busy ? "" : i18n.tr("Nothing in the log since the device started."))
                font.family: "Ubuntu Mono"
                textSize: Label.Small
                wrapMode: Text.WrapAnywhere
            }
        }
    }
}
