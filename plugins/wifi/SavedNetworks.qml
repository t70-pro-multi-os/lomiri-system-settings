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

/* Every saved Wi-Fi network, in range or not, as Android's Saved networks;
 * each opens the network's settings. */
ItemPage {
    id: savedNetworks
    objectName: "savedNetworksPage"
    title: i18n.tr("Saved networks")
    flickable: networkList

    ConnectionsModel {
        id: saved
        type: "wifi"
    }

    Label {
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: units.gu(2) }
        visible: saved.count === 0
        text: i18n.tr("No saved networks.")
        wrapMode: Text.WordWrap
    }

    ListView {
        id: networkList
        anchors.fill: parent
        model: saved
        delegate: SettingsListItems.StandardProgression {
            objectName: "savedNetwork_" + index
            text: model.name
            layout.subtitle.text: model.active ? i18n.tr("Connected")
                                : model.available ? i18n.tr("In range")
                                : i18n.tr("Not in range")
            onClicked: pageStack.addPageToNextColumn(savedNetworks,
                Qt.resolvedUrl("NetworkPage.qml"), { uuid: model.uuid })
        }
    }
}
