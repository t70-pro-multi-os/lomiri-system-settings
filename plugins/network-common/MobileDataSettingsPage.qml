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
import Lomiri.SystemSettings.Network 1.0

/* The mobile data connections' settings (status, metered, DNS servers), for
 * the Cellular page. NetworkManager has one connection for each internet
 * access point oFono has for a SIM; it keeps the settings once changed. */
ItemPage {
    id: page
    objectName: "mobileDataSettingsPage"

    title: i18n.tr("Mobile data")
    flickable: flick

    ConnectionsModel {
        id: mobile
        type: "gsm"
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(2)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            width: flick.width

            Item {
                width: parent.width
                height: units.gu(2)
                visible: mobile.count === 0
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: mobile.count === 0
                text: i18n.tr("No mobile data connection. Insert a SIM card.")
                wrapMode: Text.WordWrap
            }

            Repeater {
                model: mobile
                delegate: Column {
                    width: column.width

                    SettingsItemTitle {
                        visible: mobile.count > 1
                        text: model.name
                    }
                    ConnectionSettings {
                        width: column.width
                        uuid: model.uuid
                    }
                }
            }
        }
    }
}
