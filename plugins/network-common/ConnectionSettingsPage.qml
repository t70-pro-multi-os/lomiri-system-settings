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

/* One network's page: its status and settings (ConnectionSettings). */
ItemPage {
    id: page
    objectName: "connectionSettingsPage"

    property alias uuid: settings.uuid

    title: settings.network.name !== "" ? settings.network.name : i18n.tr("Network details")
    flickable: flick

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: settings.height + units.gu(2)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        ConnectionSettings {
            id: settings
            width: flick.width
            visible: settings.network.valid
            onForgotten: pageStack.removePages(page)
        }

        Label {
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: units.gu(2) }
            visible: !settings.network.valid
            text: i18n.tr("This network is no longer saved.")
            wrapMode: Text.WordWrap
        }
    }
}
